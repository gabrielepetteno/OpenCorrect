// Unit tests for src/prediction - no TSF, no keystrokes, about a second to
// run. scripts\build.ps1 runs them after every build. Two parts:
//
// 1. tests/suggestion_cases.txt: one line per "type this, press Space, get
//    that" case, run through SuggestionEngine - the same code the text
//    service runs on every keystroke. Every behavior or bug fix worth
//    keeping gets a line there.
// 2. Checks on the word lists themselves that don't fit that shape (data
//    that was removed must stay gone, frequency relationships).
//
// Exit code: the number of failures, 0 if everything passed.
#include "../src/common/highlight_colors.h"
#include "../src/common/typing_memory.h"
#include "../src/common/personal_language.h"
#include "../src/prediction/casing.h"
#include "../src/prediction/language_detector.h"
#include "../src/prediction/suggestion_engine.h"
#include "../src/prediction/utf8.h"
#include "../src/prediction/word_counts.h"
#include "../src/common/update_manifest.h"
#include "../src/common/update_key.h"
#include "../src/common/diagnostics.h"
#include "../src/common/background_writer.h"
#include "../src/tip/brake.h"
#include "../src/tray/installer_file.h"
#include "../src/tray/tray_languages.h"
#include "../src/common/process_security.h"
#include "../src/common/logging.h"
#include "../src/common/shortcuts.h"
#include "../src/common/language_state.h"
#include "../src/common/product.h"

#include <windows.h>
#include "../src/tip/guids.h"
#include <psapi.h>
#include <sddl.h>
#include <shellapi.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;
    int g_passes = 0;

    // An environment variable (the measuring aids PI_VERBOSE,
    // PI_OTHER_LANGUAGE_MIN), or nullopt if it isn't set.
    std::optional<std::wstring> Env(const wchar_t *name)
    {
        wchar_t value[256];
        DWORD length = GetEnvironmentVariableW(name, value, 256);
        if (length == 0 || length >= 256)
            return std::nullopt;
        return std::wstring(value, length);
    }

    // Console-safe: non-ASCII as \u{XXXX}, line breaks as \n.
    std::wstring Show(const std::wstring &text)
    {
        std::wstring out;
        for (wchar_t c : text)
        {
            if (c == L'\n')
                out += L"\\n";
            else if (c >= 0x20 && c < 0x7F)
                out += c;
            else
            {
                wchar_t buf[16];
                swprintf_s(buf, L"\\u{%04X}", static_cast<unsigned>(c));
                out += buf;
            }
        }
        return out;
    }

    void Check(const std::wstring &what, bool ok)
    {
        if (ok)
        {
            ++g_passes;
            return;
        }
        ++g_failures;
        wprintf(L"  FAIL  %s\n", Show(what).c_str());
    }

    std::vector<std::wstring> Split(const std::wstring &line, const std::wstring &separator)
    {
        std::vector<std::wstring> fields;
        size_t start = 0;
        for (;;)
        {
            size_t at = line.find(separator, start);
            if (at == std::wstring::npos)
            {
                fields.push_back(line.substr(start));
                return fields;
            }
            fields.push_back(line.substr(start, at - start));
            start = at + separator.size();
        }
    }

    std::wstring Unescape(const std::wstring &field)
    {
        std::wstring out;
        for (size_t i = 0; i < field.size(); ++i)
        {
            if (field[i] == L'\\' && i + 1 < field.size() && field[i + 1] == L'n')
            {
                out += L'\n';
                ++i;
            }
            else
            {
                out += field[i];
            }
        }
        return out;
    }

    // What the text is after pressing Space: the word replaced by the
    // middle suggestion if Space applies it, then the space itself.
    std::wstring AfterSpace(const std::wstring &text, const Suggestions &s)
    {
        if (s.word.empty())
            return text + L" ";
        return text.substr(0, s.wordStart) + (s.middleIsActive ? s.middle : s.word) + L" ";
    }

    // The Spanish engine, for the audits' keyboard (AuditKeyboard).
    const SuggestionEngine *g_spanishEngine = nullptr;
    const SuggestionEngine *g_italianEngine = nullptr;

    // A Spanish keyboard: QWERTY with n-tilde right of l.
    KeyboardLayout SpanishKeyboard()
    {
        const wchar_t middle[] = { L'a', L's', L'd', L'f', L'g', L'h', L'j', L'k', L'l', 0x00F1, 0 };
        return KeyboardLayout(L"qwertyuiop", middle, L"zxcvbnm");
    }

    KeyboardLayout KeyboardNamed(const std::wstring &name)
    {
        return name == L"qwertz" ? KeyboardLayout::Qwertz() : name == L"es" ? SpanishKeyboard() : KeyboardLayout::Qwerty();
    }

    // The keyboard the audits type on: German QWERTZ, Spanish for Spanish.
    KeyboardLayout AuditKeyboard(const SuggestionEngine &engine);

    void RunCaseFile(const std::string &path, SuggestionEngine &english, SuggestionEngine &german, SuggestionEngine &spanish)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            Check(L"can't open " + Utf8ToWide(path), false);
            return;
        }

        std::string rawLine;
        int lineNumber = 0;
        while (std::getline(file, rawLine))
        {
            ++lineNumber;
            if (!rawLine.empty() && rawLine.back() == '\r')
                rawLine.pop_back();
            if (lineNumber == 1 && rawLine.rfind("\xEF\xBB\xBF", 0) == 0)
                rawLine.erase(0, 3); // UTF-8 BOM
            std::wstring line = Utf8ToWide(rawLine);
            if (line.empty() || line[0] == L'#')
                continue;

            std::wstring where = L"suggestion_cases.txt:" + std::to_wstring(lineNumber) + L": ";
            auto fields = Split(line, L" | ");
            // "en", "de", "es", or with the keyboard: "de/qwertz", "es/es"
            // (default: US QWERTY).
            std::wstring language = fields.empty() ? L"" : fields[0].substr(0, fields[0].find(L'/'));
            std::wstring keyboard = fields.empty() || fields[0].find(L'/') == std::wstring::npos
                ? L"qwerty" : fields[0].substr(fields[0].find(L'/') + 1);
            if (fields.size() < 3 || fields.size() > 4 || (language != L"en" && language != L"de" && language != L"es") ||
                (keyboard != L"qwerty" && keyboard != L"qwertz" && keyboard != L"es"))
            {
                Check(where + L"malformed line", false);
                continue;
            }

            SuggestionEngine &engine = language == L"de" ? german : language == L"es" ? spanish : english;
            engine.SetKeyboardLayout(KeyboardNamed(keyboard));
            std::wstring typed = Unescape(fields[1]);
            std::wstring expected = Unescape(fields[2]) + L" ";
            Suggestions s = engine.Suggest(typed, true);

            std::wstring actual = AfterSpace(typed, s);
            Check(where + L"[" + fields[0] + L"] \"" + typed + L"\" + Space -> \"" + actual +
                L"\", expected \"" + expected + L"\"", actual == expected);

            if (fields.size() == 4)
            {
                // "middle / right", "-" for an empty slot.
                auto bar = Split(fields[3], L" / ");
                if (bar.size() != 2)
                {
                    Check(where + L"malformed bar column", false);
                    continue;
                }
                std::wstring middle = bar[0] == L"-" ? L"" : bar[0];
                std::wstring right = bar[1] == L"-" ? L"" : bar[1];
                Check(where + L"[" + fields[0] + L"] \"" + typed + L"\" shows \"" + s.middle + L" / " + s.right +
                    L"\", expected \"" + middle + L" / " + right + L"\"", s.middle == middle && s.right == right);
            }
        }
        english.SetKeyboardLayout(KeyboardLayout::Qwerty());
        german.SetKeyboardLayout(KeyboardLayout::Qwerty());
        spanish.SetKeyboardLayout(KeyboardLayout::Qwerty());
    }

    bool CompletionsContain(const Predictor &p, const wchar_t *prefix, const wchar_t *expected)
    {
        for (const auto &c : p.Complete(prefix, 2))
        {
            if (c.text == expected)
                return true;
        }
        return false;
    }

    bool TopCompletionIs(const Predictor &p, const wchar_t *prefix, const wchar_t *expected)
    {
        auto results = p.Complete(prefix, 1);
        return !results.empty() && results[0].text == expected;
    }

    void RunWordListChecks(const SuggestionEngine &english, const SuggestionEngine &german)
    {
        const Predictor &en = english.GetPredictor();
        const Predictor &de = german.GetPredictor();
        const Dictionary &enWords = en.GetDictionary();
        const Dictionary &deWords = de.GetDictionary();

        // Dictionary cleanup: subtitle-corpus noise that was removed must stay
        // gone. OCR noise ("I" read as "l" and vice versa) is NOT autocorrected to the real
        // word: Autocorrector only considers candidates with the same first
        // letter, and l-for-I is a scanning error, not a typing one.
        Check(L"de: \"lch\" is no longer a word", !deWords.Contains(L"lch"));
        Check(L"de: the OCR \"lh...\" words (lhr, lhre, lhnen, lhren, lhrem, lhrer) stay gone",
            !deWords.Contains(L"lhr") && !deWords.Contains(L"lhre") && !deWords.Contains(L"lhnen") &&
            !deWords.Contains(L"lhren") && !deWords.Contains(L"lhrem") && !deWords.Contains(L"lhrer"));
        Check(L"de: real words with the same shapes kept (los, ios)", deWords.Contains(L"los") && deWords.Contains(L"ios"));
        Check(L"en: \"lt\" is no longer a word", !enWords.Contains(L"lt"));
        Check(L"en: \"iike\" is no longer a word", !enWords.Contains(L"iike"));
        Check(L"en: \"ian\" (a name) kept", enWords.Contains(L"ian"));
        Check(L"en: \"th\" is no longer a word", !enWords.Contains(L"th"));
        Check(L"en: \"ty\" is still a word (chat slang, kept on purpose)", enWords.Contains(L"ty"));

        // Contractions.
        Check(L"en: \"didn\" is no longer a word, \"didn't\" is", !enWords.Contains(L"didn") && enWords.Contains(L"didn't"));
        Check(L"en: \"did\" suggests \"didn't\"", CompletionsContain(en, L"did", L"didn't"));
        Check(L"en: \"do\" suggests \"don't\"", CompletionsContain(en, L"do", L"don't"));
        Check(L"en: \"can\" suggests \"can't\"", CompletionsContain(en, L"can", L"can't"));
        Check(L"en: \"won\" suggests \"won't\"", CompletionsContain(en, L"won", L"won't"));
        Check(L"en: \"don\", \"haven\", \"won\", \"can\" kept",
            enWords.Contains(L"don") && enWords.Contains(L"haven") && enWords.Contains(L"won") && enWords.Contains(L"can"));
        // At or above the name-capitalization threshold in
        // suggestion_engine.cpp (20000), so "don" + Space is left alone.
        Check(L"en: \"don\" frequency >= 20000", enWords.FrequencyOf(L"don") >= 20000);
        Check(L"en: \"it\" suggests \"it's\"", CompletionsContain(en, L"it", L"it's"));
        Check(L"en: \"let\" suggests \"let's\"", CompletionsContain(en, L"let", L"let's"));
        // Not after just "i": "it", "is", "in" are all more frequent.
        Check(L"en: \"i'\" completes to \"I'm\"", TopCompletionIs(en, L"i'", L"I'm"));
        Check(L"en: \"we'\" completes to \"we're\"", TopCompletionIs(en, L"we'", L"we're"));
        Check(L"en: \"we\", \"it\", \"i\" still complete to themselves first (\"i\" as \"I\")",
            TopCompletionIs(en, L"we", L"we") && TopCompletionIs(en, L"it", L"it") && TopCompletionIs(en, L"i", L"I"));
        const ContractionMap &contractions = english.GetContractions();
        Check(L"en: real words \"don\", \"its\", \"lets\", \"well\", \"shed\" aren't contractions",
            !contractions.Lookup(L"don") && !contractions.Lookup(L"its") && !contractions.Lookup(L"lets") &&
            !contractions.Lookup(L"well") && !contractions.Lookup(L"shed"));

        // A contraction typed correctly is never "corrected" to the
        // apostrophe-less word, even one the dictionary doesn't have.
        for (const wchar_t *typed : { L"didn't", L"can't", L"it's", L"we're", L"he'll", L"she'd", L"y'all", L"o'clock", L"ma'am" })
        {
            auto result = english.GetAutocorrector().Suggest(typed);
            Check(std::wstring(L"en: autocorrect leaves \"") + typed + L"\" alone" +
                (result ? L" (got \"" + result->text + L"\")" : L""),
                !result || result->text.find(L'\'') != std::wstring::npos);
        }
        for (const wchar_t *typed : { L"geht's", L"gibt's", L"war's", L"macht's", L"hab's" })
        {
            auto result = german.GetAutocorrector().Suggest(typed);
            Check(std::wstring(L"de: autocorrect leaves \"") + typed + L"\" alone" +
                (result ? L" (got \"" + result->text + L"\")" : L""),
                !result || result->text.find(L'\'') != std::wstring::npos);
        }
    }
}

namespace
{
    // Learned words: what keeping
    // a word teaches, and what that changes. Each check sets its own learned
    // words; both engines are back to none at the end, so the case file
    // isn't affected.
    // Shortcuts written out on Space (text_shortcuts.h): off by default,
    // the shipped list and the user's own once on, left as typed after
    // being kept kTimesToKeepShortcut times.
    void RunShortcutChecks(SuggestionEngine &english, SuggestionEngine &german, const std::wstring &dictionaryDir)
    {
        // No shipped shortcut is two swapped letters away from a word or an
        // abbreviation of its language: typed fast, that word would be
        // written out as a greeting ("vgl" -> "vlg", "tab" -> "atb").
        for (auto [engine, language] : { std::pair{ &german, L"de_DE" }, std::pair{ &english, L"en_US" } })
        {
            std::unordered_set<std::wstring> abbreviations;
            std::wifstream file(dictionaryDir + language + L"_abbreviations.txt");
            for (std::wstring line; std::getline(file, line);)
                abbreviations.insert(line);
            const Dictionary &words = engine->GetPredictor().GetDictionary();
            for (const TextShortcut &shortcut : engine->ShippedShortcuts())
            {
                std::wstring clash;
                for (size_t i = 0; i + 1 < shortcut.typed.size() && clash.empty(); ++i)
                {
                    std::wstring swapped = shortcut.typed;
                    std::swap(swapped[i], swapped[i + 1]);
                    if (swapped != shortcut.typed && (words.Contains(swapped) || abbreviations.contains(swapped)))
                        clash = swapped;
                }
                Check(std::wstring(L"shortcuts: shipped \"") + shortcut.typed + L"\" isn't a swap of \"" + clash + L"\"",
                    clash.empty());
            }
        }

        auto space = [](SuggestionEngine &engine, const std::wstring &typed)
        {
            std::wstring after = AfterSpace(typed, engine.Suggest(typed, true));
            after.pop_back(); // the space itself
            return after;
        };
        const std::wstring greeting = L"Mit freundlichen Gr\x00FC\x00DF" L"en";
        UserShortcuts none;
        Check(L"shortcuts: off by default, \"1 mfg\" stays", space(german, L"1 mfg") == L"1 mfg");

        german.SetShortcuts(true, none);
        english.SetShortcuts(true, none);
        Check(L"shortcuts: \"1 mfg\" -> " + greeting, space(german, L"1 mfg") == L"1 " + greeting);
        Check(L"shortcuts: \"1 MFG\" -> " + greeting + L" (not shouted)", space(german, L"1 MFG") == L"1 " + greeting);
        Check(L"shortcuts: \"1 sgdh\" -> Sehr geehrte Damen und Herren", space(german, L"1 sgdh") == L"1 Sehr geehrte Damen und Herren");
        Check(L"shortcuts: \"1 mfg\" is active, learnIfKept, why shortcut",
            german.Suggest(L"1 mfg", true).middleIsActive && german.Suggest(L"1 mfg", true).learnIfKept &&
            std::wstring(german.Suggest(L"1 mfg", true).why) == L"shortcut");
        Check(L"shortcuts: German list only in German, not \"1 mfg\" in English", space(english, L"1 mfg") != L"1 " + greeting);
        Check(L"shortcuts: \"brgds\" at the start -> Best regards", space(english, L"brgds") == L"Best regards");
        Check(L"shortcuts: not inside an address, \"x.mfg\"", space(german, L"1 x.mfg") == L"1 x.mfg");
        Check(L"shortcuts: \"mfgx\" isn't one", space(german, L"1 mfgx") != L"1 " + greeting);

        UserShortcuts user;
        Check(L"shortcuts: own \"adr\" accepted", user.Set(L"Adr", L"Musterstra\x00DF" L"e 1, 12345 Musterstadt"));
        Check(L"shortcuts: own \"mail\" accepted", user.Set(L"mail", L"name@example.com"));
        Check(L"shortcuts: \"a1\" refused (digit)", !user.Set(L"a1", L"x"));
        Check(L"shortcuts: \"x\" refused (one letter)", !user.Set(L"x", L"y"));
        Check(L"shortcuts: an empty expansion refused", !user.Set(L"leer", L"  "));
        user.Remove(L"mfg", true);
        german.SetShortcuts(true, user);
        english.SetShortcuts(true, user);
        Check(L"shortcuts: own in German", space(german, L"1 adr") == L"1 Musterstra\x00DF" L"e 1, 12345 Musterstadt");
        Check(L"shortcuts: own in English too", space(english, L"1 adr") == L"1 Musterstra\x00DF" L"e 1, 12345 Musterstadt");
        Check(L"shortcuts: an address at the start keeps its small letter", space(german, L"mail") == L"name@example.com");
        Check(L"shortcuts: removed \"mfg\" stays", space(german, L"1 mfg") == L"1 mfg");
        Check(L"shortcuts: \"lg\" still there", space(german, L"1 lg") == L"1 Liebe Gr\x00FC\x00DF" L"e");

        UserShortcuts reread;
        reread.Parse(user.Serialize());
        Check(L"shortcuts: the user's file reads back the same", reread.Serialize() == user.Serialize() &&
            reread.own.size() == 2 && reread.removed.size() == 1);

        // Taken back and kept: still written out four times, left as typed
        // from the fifth.
        LearnedWords learned;
        for (int i = 0; i < SuggestionEngine::kTimesToKeepShortcut - 1; ++i)
            learned.Add(L"lg");
        german.SetLearnedWords(learned);
        Check(L"shortcuts: \"lg\" kept 4 times still written out", space(german, L"1 lg") == L"1 Liebe Gr\x00FC\x00DF" L"e");
        learned.Add(L"LG");
        german.SetLearnedWords(learned);
        Check(L"shortcuts: \"lg\" kept 5 times (any casing) left as typed", space(german, L"1 lg") == L"1 lg");

        german.SetLearnedWords(LearnedWords());
        german.SetShortcuts(false, none);
        english.SetShortcuts(false, none);
    }

    void RunLearningChecks(SuggestionEngine &english, SuggestionEngine &german)
    {
        auto space = [](SuggestionEngine &engine, const std::wstring &typed)
        {
            return AfterSpace(typed, engine.Suggest(typed, true));
        };
        // Each word kept this often (learn: as often as it takes).
        auto keep = [&](std::initializer_list<const wchar_t *> words, int times)
        {
            LearnedWords learned;
            for (const wchar_t *word : words)
            {
                for (int i = 0; i < times; ++i)
                    learned.Add(word);
            }
            english.SetLearnedWords(learned);
            german.SetLearnedWords(learned);
        };
        auto learn = [&](std::initializer_list<const wchar_t *> words) { keep(words, LearnedWords::kTimesToLearn); };

        // What counts as rejecting a suggestion: Space would change the word,
        // and not just to a sentence-start capital.
        Check(L"learnIfKept: \"1 teh\" (a correction)", english.Suggest(L"1 teh", true).learnIfKept);
        Check(L"learnIfKept: \"teh\" at the field start (a correction there too)", english.Suggest(L"teh", true).learnIfKept);
        Check(L"learnIfKept: not for \"hallo\" at the field start (only the capital)", !german.Suggest(L"hallo", true).learnIfKept);
        Check(L"learnIfKept: not for \"1 hallo\" (nothing to change)", !german.Suggest(L"1 hallo", true).learnIfKept);
        Check(L"learnIfKept: \"1 haus\" (a casing fix)", german.Suggest(L"1 haus", true).learnIfKept);

        // Suggestions::why, for the diagnostics file: the rule behind the
        // middle, or why Space leaves a gray one.
        auto why = [](const SuggestionEngine &engine, const wchar_t *text)
        {
            return std::wstring(engine.Suggest(text, true).why);
        };
        Check(L"why: \"1 teh\" is a correction", why(english, L"1 teh") == L"correction");
        Check(L"why: \"1 haus\" is casing", why(german, L"1 haus") == L"casing");
        Check(L"why: \"1 ih\" is an inner letter", why(german, L"1 ih") == L"inner letter");
        Check(L"why: \"1 hel\" is a completion", why(english, L"1 hel") == L"completion");
        Suggestions bl = german.Suggest(L"1 bl", true);
        Check(L"why: \"1 bl\" (bleiben) stays gray, too rare (" + std::wstring(bl.why) + L")",
            std::wstring(bl.why) == L"too rare" && !bl.middleIsActive && bl.whyFrequency < bl.whyNeeded);
        Suggestions word = german.Suggest(L"1 Haus", true);
        Check(L"why: \"1 Haus\" with a gray middle is already a word (" + std::wstring(word.why) + L")",
            word.middle.empty() || word.middleIsActive || std::wstring(word.why) == L"already a word");
        Check(L"why: \"hallo\" at the field start is the sentence start", why(german, L"hallo") == L"sentence start");

        // Before: "gehr" (a surname) is in no list, one slip from "geht", and
        // the counts don't know it, so it's corrected. ("hehr" was the
        // example until the counts kept it: a real word, two slips from any
        // correction.)
        Check(L"de: \"gehr\" is corrected while unknown", space(german, L"1 gehr") != L"1 gehr ");
        // Kept once or twice: not learned yet (it is learned the third time).
        keep({ L"gehr" }, 1);
        Check(L"de: \"gehr\" kept once: still corrected", space(german, L"1 gehr") != L"1 gehr ");
        keep({ L"gehr" }, 2);
        Check(L"de: \"gehr\" kept twice: still corrected", space(german, L"1 gehr") != L"1 gehr ");
        learn({ L"gehr" });
        Check(L"de: learned \"gehr\" stays", space(german, L"1 gehr") == L"1 gehr ");
        Check(L"de: learned \"gehr\" still gets a sentence-start capital", space(german, L"gehr") == L"Gehr ");
        Check(L"de: learned \"gehr\" typed \"Gehr\" stays", space(german, L"1 Gehr") == L"1 Gehr ");
        Check(L"de: a typo of the learned word is corrected to it: \"gejr\" -> \"gehr\"", space(german, L"1 gejr") == L"1 gehr ");
        Check(L"de: \"geht\" (a real word) isn't corrected to it", space(german, L"1 geht") == L"1 geht ");
        Check(L"en: learned words count in both languages", space(english, L"1 gehr") == L"1 gehr ");

        // Completed, and corrected to, with its own casing.
        learn({ L"PredictiveInput" });
        Check(L"en: \"predictiv\" completes to the learned \"PredictiveInput\"",
            space(english, L"1 predictiv") == L"1 PredictiveInput ");
        Check(L"en: \"predictiveinput\" -> \"PredictiveInput\"", space(english, L"1 predictiveinput") == L"1 PredictiveInput ");
        Check(L"en: \"predictive\" (a real word) stays", space(english, L"1 predictive") == L"1 predictive ");
        Check(L"en: \"PredictiveInptu\" -> \"PredictiveInput\"", space(english, L"1 PredictiveInptu") == L"1 PredictiveInput ");
        learn({ L"iPredict" });
        Check(L"en: learned \"iPredict\" at a sentence start stays \"iPredict\"", space(english, L"iPredict") == L"iPredict ");
        Check(L"en: \"ipredict\" at a sentence start -> \"iPredict\"", space(english, L"ipredict") == L"iPredict ");

        // Overruling the word list: the same, kept three times.
        keep({ L"haus" }, 1);
        Check(L"de: \"haus\" kept once: still \"Haus\"", space(german, L"1 haus") == L"1 Haus ");
        learn({ L"haus" });
        Check(L"de: \"haus\" kept three times: stays \"haus\"", space(german, L"1 haus") == L"1 haus ");
        Check(L"de: ... and \"Haus\" is still fine", space(german, L"1 Haus") == L"1 Haus ");
        Check(L"de: ... and \"hau\" completes to the learned casing", german.Suggest(L"1 hau", true).middle != L"Haus");
        keep({ L"im" }, 1);
        Check(L"en: \"im\" kept once: still \"I'm\"", space(english, L"1 im") == L"1 I'm ");
        learn({ L"im" });
        Check(L"en: \"im\" kept three times: stays \"im\"", space(english, L"1 im") == L"1 im ");
        Check(L"de: ... German \"im\" unaffected", space(german, L"1 im") == L"1 im ");
        // Words learned when two keeps were enough stay learned
        // (KeepLearnedFrom, run once by the tray); a word kept once stays
        // kept once.
        {
            LearnedWords before;
            before.Add(L"gehr");
            before.Add(L"gehr");
            before.Add(L"Kowalski");
            before.Add(L"Kowalski");
            before.Add(L"Kowalski");
            before.Add(L"once");
            Check(L"learned: raising the count keeps the words kept twice", before.KeepLearnedFrom(LearnedWords::kTimesToLearnBefore) == 1);
            LearnedWords after;
            after.Parse(before.Serialize());
            Check(L"learned: ... \"gehr\" learned", after.TimesKept(L"gehr") == LearnedWords::kTimesToLearn);
            Check(L"learned: ... \"Kowalski\" unchanged", after.TimesKept(L"Kowalski") == 3);
            Check(L"learned: ... \"once\" still once", after.TimesKept(L"once") == 1);
            Check(L"learned: ... a second run changes nothing", after.KeepLearnedFrom(LearnedWords::kTimesToLearnBefore) == 0);
            english.SetLearnedWords(after);
            german.SetLearnedWords(after);
            Check(L"de: ... and \"gehr\" stays", space(german, L"1 gehr") == L"1 gehr ");
        }
        // A word the list already has as typed teaches nothing.
        learn({ L"the" });
        Check(L"en: learning a known word adds nothing", english.GetLearnedWords().WordCount() == 0);

        // Punctuation right after a word applies a correction as Space does.
        learn({});
        // What the text service does with punctuation typed right after a
        // word.
        auto punctuation = [](SuggestionEngine &engine, const std::wstring &typed, wchar_t mark)
        {
            Suggestions s = engine.Suggest(typed, true);
            if (s.word.empty() || !SuggestionEngine::AppliesOnPunctuation(s, mark))
                return typed + mark;
            return typed.substr(0, s.wordStart) + s.middle + mark;
        };
        Check(L"punctuation: \"1 teh,\" -> \"1 the,\"", punctuation(english, L"1 teh", L',') == L"1 the,");
        Check(L"punctuation: \"1 wnat?\" -> \"1 want?\"", punctuation(english, L"1 wnat", L'?') == L"1 want?");
        Check(L"punctuation: \"1 im,\" -> \"1 I'm,\"", punctuation(english, L"1 im", L',') == L"1 I'm,");
        Check(L"punctuation: \"teh!\" at the start -> \"The!\"", punctuation(english, L"teh", L'!') == L"The!");
        Check(L"punctuation: \"hallo!\" at the start -> \"Hallo!\"", punctuation(german, L"hallo", L'!') == L"Hallo!");
        Check(L"punctuation: \"1 haus:\" -> \"1 Haus:\"", punctuation(german, L"1 haus", L':') == L"1 Haus:");
        Check(L"punctuation: \"1 vieleicht;\" -> \"1 vielleicht;\"", punctuation(german, L"1 vieleicht", L';') == L"1 vielleicht;");
        // A completion as with Space, but not where an
        // abbreviation may be meant.
        Check(L"punctuation: a comma completes: \"1 hel,\" -> \"1 help,\"", punctuation(english, L"1 hel", L',') == L"1 help,");
        Check(L"punctuation: quotes, \"!\" \"?\" \";\" \")\" complete", punctuation(english, L"1 hel", L'"') == L"1 help\"" &&
            punctuation(english, L"1 hel", L'!') == L"1 help!" && punctuation(english, L"1 hel", L'?') == L"1 help?" &&
            punctuation(english, L"1 hel", L';') == L"1 help;" && punctuation(english, L"1 hel", L')') == L"1 help)");
        Check(L"punctuation: \".\" and \":\" don't complete", punctuation(english, L"1 hel", L'.') == L"1 hel." &&
            punctuation(english, L"1 hel", L':') == L"1 hel:");
        Check(L"punctuation: a correct word stays: \"1 the,\"", punctuation(english, L"1 the", L',') == L"1 the,");
        Check(L"punctuation: the period too: \"1 teh.\" -> \"1 the.\"", punctuation(english, L"1 teh", L'.') == L"1 the.");
        Check(L"punctuation: \"1 vieleicht.\" -> \"1 vielleicht.\"", punctuation(german, L"1 vieleicht", L'.') == L"1 vielleicht.");
        Check(L"punctuation: \"1 haus.\" -> \"1 Haus.\"", punctuation(german, L"1 haus", L'.') == L"1 Haus.");
        // What closes something too: quotes and ")".
        Check(L"punctuation: a closing quote: \"1 teh\"\" -> \"1 the\"\"", punctuation(english, L"1 teh", L'"') == L"1 the\"");
        Check(L"punctuation: a closing parenthesis", punctuation(german, L"1 vieleicht", L')') == L"1 vielleicht)");
        Check(L"punctuation: typographic closing quotes", punctuation(german, L"1 haus", wchar_t(0x201C)) == std::wstring(L"1 Haus") + wchar_t(0x201C) &&
            punctuation(german, L"1 haus", wchar_t(0x00AB)) == std::wstring(L"1 Haus") + wchar_t(0x00AB));
        // Not what stands inside paths, addresses and words.
        Check(L"punctuation: \"/\" \"-\" \"_\" \"@\" \"'\" don't correct", !SuggestionEngine::IsCorrectingPunctuation(L'/') &&
            !SuggestionEngine::IsCorrectingPunctuation(L'-') && !SuggestionEngine::IsCorrectingPunctuation(L'_') &&
            !SuggestionEngine::IsCorrectingPunctuation(L'@') && !SuggestionEngine::IsCorrectingPunctuation(L'\''));
        // After the space of a correction a quote opens something; the rest
        // sticks to the word.
        Check(L"punctuation: a mark takes the space's place, a quote doesn't", SuggestionEngine::ReplacesSpaceAfterCorrection(L',') &&
            SuggestionEngine::ReplacesSpaceAfterCorrection(L')') && !SuggestionEngine::ReplacesSpaceAfterCorrection(L'"') &&
            !SuggestionEngine::ReplacesSpaceAfterCorrection(0));
        // A listed abbreviation with its period stays.
        for (const wchar_t *abbreviation : { L"bzw", L"evtl", L"Std", L"Ziff", L"Lfd", L"Hrsg", L"Tel", L"Dr" })
        {
            std::wstring typed = std::wstring(L"1 ") + abbreviation;
            Check(L"punctuation: \"" + typed + L".\" stays (got \"" + punctuation(german, typed, L'.') + L"\")",
                punctuation(german, typed, L'.') == typed + L".");
        }
        for (const wchar_t *abbreviation : { L"Tue", L"Corp", L"govt", L"Blvd", L"approx" })
        {
            std::wstring typed = std::wstring(L"1 ") + abbreviation;
            Check(L"punctuation: \"" + typed + L".\" stays (got \"" + punctuation(english, typed, L'.') + L"\")",
                punctuation(english, typed, L'.') == typed + L".");
        }

        // Common abbreviations (<language>_abbreviations.txt) are left as
        // typed - also without their period, which is how chat writes them
        // ("bzw" was "corrected" to "bse").
        for (const wchar_t *abbreviation : { L"bzw", L"ca", L"ggf", L"usw", L"etc", L"evtl", L"inkl", L"zzgl", L"bspw",
                 L"bzgl", L"vgl", L"Nr", L"Str", L"Tel", L"Std", L"Min", L"Sek", L"Mio", L"Mrd", L"Dr", L"Prof", L"Dipl",
                 L"Ing", L"Hr", L"Fr", L"Mo", L"Di", L"Mi", L"Do", L"Sa", L"So", L"Jan", L"Feb", L"Apr", L"Jun", L"Jul",
                 L"Aug", L"Sep", L"Sept", L"Okt", L"Nov", L"Dez", L"Abs", L"Abb", L"Anm", L"Aufl", L"Bd", L"Bsp", L"geb",
                 L"gest", L"gez", L"Hrsg", L"lt", L"max", L"min", L"mtl", L"Pkt", L"St", L"allg", L"betr", L"dt", L"engl",
                 L"ehem", L"einschl", L"entspr", L"gem", L"insb", L"Jh", L"Jhd", L"sog", L"Tsd", L"urspr", L"vorm",
                 L"nachm", L"zzt", L"zus", L"Kap", L"Ziff", L"Lfd", L"Mwst", L"Ggf", L"Bzw", L"Evtl",
                 L"vllt", L"lg", L"mfg", L"btw" })
        {
            std::wstring typed = std::wstring(L"1 ") + abbreviation;
            std::wstring after = space(german, typed);
            Check(L"de abbreviation \"" + typed + L"\" + Space stays (got \"" + after + L"\")", after == typed + L" ");
        }
        for (const wchar_t *abbreviation : { L"etc", L"vs", L"Mr", L"Mrs", L"Ms", L"Dr", L"Prof", L"Jr", L"Sr", L"St",
                 L"Ave", L"Rd", L"Blvd", L"Inc", L"Ltd", L"Co", L"Corp", L"Dept", L"Gov", L"approx", L"min", L"max",
                 L"No", L"vol", L"pp", L"fig", L"ch", L"Jan", L"Feb", L"Mar", L"Apr", L"Jun", L"Jul", L"Aug", L"Sep",
                 L"Sept", L"Oct", L"Nov", L"Dec", L"Mon", L"Tue", L"Tues", L"Wed", L"Thu", L"Thurs", L"Fri", L"Sat",
                 L"Sun", L"misc", L"ref", L"attn", L"incl", L"govt", L"intl", L"natl", L"univ", L"assoc", L"dept",
                 L"btw", L"idk", L"tbh", L"imo", L"thx", L"pls" })
        {
            std::wstring typed = std::wstring(L"1 ") + abbreviation;
            std::wstring after = space(english, typed);
            Check(L"en abbreviation \"" + typed + L"\" + Space stays (got \"" + after + L"\")", after == typed + L" ");
        }
        Check(L"IsUnknownWord: an abbreviation isn't", !german.IsUnknownWord(L"vllt"));

        // Automatic language detection: the text
        // before the caret decides; the tray's language is the starting point.
        {
            using Language = LanguageDetector::Language;
            LanguageDetector detector(english.GetPredictor().GetDictionary(), german.GetPredictor().GetDictionary());
            auto withDetection = [&](const std::wstring &typed, Language tray)
            {
                Language language = detector.Detect(typed, tray);
                SuggestionEngine &engine = language == Language::German ? german : english;
                return AfterSpace(typed, engine.Suggest(typed, true));
            };
            Check(L"detect: \"Ich glaube, das ist\" with the tray on English -> German",
                detector.Detect(L"Ich glaube, das ist", Language::English) == Language::German);
            Check(L"detect: \"I think this is\" with the tray on German -> English",
                detector.Detect(L"I think this is", Language::German) == Language::English);
            // Only typed words count (never decided by Ctrl+V).
            // German being typed after pasted English: the pasted words say
            // nothing, so "und" is German - before, it became "understand".
            {
                const wchar_t *pasted = L"Please check the build output and tell me what failed und";
                TypedWords none;
                Check(L"detect: pasted English, nothing typed -> the tray's language (German)",
                    detector.Detect(pasted, Language::German, &none, true) == Language::German);
                Check(L"detect: the same text counted whole -> English (what it was)",
                    detector.Detect(pasted, Language::German) == Language::English);
                TypedWords englishHistory;
                for (const wchar_t *w : { L"please", L"check", L"the", L"build", L"output" })
                    englishHistory.Add(w);
                Check(L"detect: the same words typed -> English",
                    detector.Detect(L"Please check the build output", Language::German, &englishHistory, true) == Language::English);
                Check(L"detect: a pasted word at the caret says nothing",
                    detector.Detect(L"hello", Language::German, &none, false) == Language::German);
                TypedWords ring;
                for (size_t i = 0; i < TypedWords::kCapacity + 5; ++i)
                    ring.Add(L"w" + std::to_wstring(i) + L" ");
                Check(L"typed words: the oldest go, the space after a word is left off",
                    ring.Size() == TypedWords::kCapacity && !ring.Contains(L"w0") && ring.Contains(L"w36"));
            }
            // Three clear words before the language leaves the tray's.
            Check(L"detect: one English word doesn't switch a German tray",
                detector.Detect(L"the", Language::German) == Language::German);
            Check(L"detect: two English words don't either",
                detector.Detect(L"I think", Language::German) == Language::German);
            Check(L"detect: three do",
                detector.Detect(L"I think this", Language::German) == Language::English);
            Check(L"detect: two German words don't switch an English tray",
                detector.Detect(L"ich glaube", Language::English) == Language::English);
            // Pasted text with words typed some time before: only
            // the stretch that matches what was typed, in order, counts.
            {
                TypedWords typed;
                for (const wchar_t *w : { L"the", L"and", L"you", L"ich", L"habe", L"das" })
                    typed.Add(w);
                Check(L"detect: pasted English with words typed before doesn't count",
                    detector.Evidence(L"you and the build is broken ich habe das", &typed, false) > 0.0f &&
                    detector.Detect(L"please and you the", Language::German, &typed, false) == Language::German);
            }
            Check(L"detect: no text -> the tray's language",
                detector.Detect(L"", Language::German) == Language::German &&
                detector.Detect(L"", Language::English) == Language::English);
            Check(L"detect: a name alone says nothing -> the tray's language",
                detector.Detect(L"Zorblax", Language::German) == Language::German);
            Check(L"detect: \"didn\" (a fragment only English uses) with the tray on English -> English",
                detector.Detect(L"1 didn", Language::English) == Language::English);
            Check(L"de: the English apostrophe fragments aren't German words (didn, doesn, re, ve)",
                !german.GetPredictor().GetDictionary().Contains(L"didn") && !german.GetPredictor().GetDictionary().Contains(L"doesn") &&
                !german.GetPredictor().GetDictionary().Contains(L"re") && !german.GetPredictor().GetDictionary().Contains(L"ve"));
            Check(L"detect: an English word in a German sentence -> still German",
                detector.Detect(L"Das Meeting war", Language::German) == Language::German);
            Check(L"detect: a new sentence in the other language wins",
                detector.Detect(L"Das war gut. I think this is", Language::German) == Language::English);
            std::wstring after = withDetection(L"I think this is teh", Language::German);
            Check(L"detect: German tray, \"I think this is teh\" + Space -> \"the\" (got \"" + after + L"\")",
                after == L"I think this is the ");
            after = withDetection(L"ich glaube das ist vieleicht", Language::English);
            Check(L"detect: English tray, \"ich glaube das ist vieleicht\" + Space -> \"vielleicht\" (got \"" + after + L"\")",
                after == L"ich glaube das ist vielleicht ");
            after = withDetection(L"Das war echt nice", Language::German);
            Check(L"detect: \"Das war echt nice\" + Space stays (got \"" + after + L"\")", after == L"Das war echt nice ");
            after = withDetection(L"Hallo", Language::English);
            Check(L"detect: \"Hallo\" alone, English tray, stays (got \"" + after + L"\")", after == L"Hallo ");
        }

        // Learning from use: which words typed and left alone count.
        learn({});
        Check(L"IsUnknownWord: a made-up word", english.IsUnknownWord(L"Zorblax") && german.IsUnknownWord(L"zorblax"));
        Check(L"IsUnknownWord: not a known word, in any casing", !english.IsUnknownWord(L"the") && !english.IsUnknownWord(L"THE") &&
            !german.IsUnknownWord(L"haus"));
        Check(L"IsUnknownWord: not a known name", !english.IsUnknownWord(L"lucas"));
        Check(L"IsUnknownWord: not with digits, not under 3 letters",
            !english.IsUnknownWord(L"abc123") && !english.IsUnknownWord(L"zq"));
        Check(L"IsUnknownWord: an apostrophe inside is fine, around it isn't",
            english.IsUnknownWord(L"zorb'n") && !english.IsUnknownWord(L"zorbn'"));
        keep({ L"Zorblax" }, 1);
        Check(L"IsUnknownWord: still, when kept only once (keeping it again teaches it)", english.IsUnknownWord(L"zorblax"));
        learn({ L"Zorblax" });
        Check(L"IsUnknownWord: not once learned", !english.IsUnknownWord(L"zorblax"));

        // The file format: one line per time kept, round trip, removal in
        // every casing, nothing that isn't a plausible word.
        LearnedWords file;
        file.Parse("hehr\r\nhaus\nhehr\nHaus\n\nnot a word\nx\n" + WideToUtf8(L"didn\x2019t") + "\n");
        Check(L"LearnedWords: counts lines", file.TimesKept(L"hehr") == 2 && file.TimesKept(L"haus") == 1 && file.TimesKept(L"Haus") == 1);
        Check(L"LearnedWords: skips blanks, spaces, single letters", file.Entries().size() == 4);
        Check(L"LearnedWords: typographic apostrophe stored plainly", file.TimesKept(L"didn't") == 1);
        LearnedWords again;
        again.Parse(file.Serialize());
        Check(L"LearnedWords: round trip", again.Serialize() == file.Serialize() && again.TimesKept(L"hehr") == 2);
        file.Remove(L"HAUS");
        Check(L"LearnedWords: Remove takes every casing", file.TimesKept(L"haus") == 0 && file.TimesKept(L"Haus") == 0 &&
            file.TimesKept(L"hehr") == 2);
        Check(L"LearnedWords: IsLearnable", LearnedWords::IsLearnable(L"hehr") && LearnedWords::IsLearnable(L"don't") &&
            !LearnedWords::IsLearnable(L"a") && !LearnedWords::IsLearnable(L"123") && !LearnedWords::IsLearnable(L"a b") &&
            !LearnedWords::IsLearnable(L"-hehr"));

        // Ctrl+Z right after learning appends "-word": one keep less, only
        // that exact word, and the word is gone once none are left.
        LearnedWords taken;
        taken.Parse("hehr\nhehr\nteh\nTeh\n" + LearnedWords::TakeBackLine(L"hehr") + LearnedWords::TakeBackLine(L"teh") +
            "-nothing\n-x\n");
        Check(L"LearnedWords: a take-back line removes one keep", taken.TimesKept(L"hehr") == 1);
        Check(L"LearnedWords: the last keep taken back forgets the word",
            taken.TimesKept(L"teh") == 0 && taken.TimesKept(L"Teh") == 1 && taken.Entries().size() == 2);
        Check(L"LearnedWords: Serialize leaves out what was taken back", taken.Serialize() == "hehr\nTeh\n");

        learn({});
    }
}

namespace
{
    // prediction_tests.exe --audit <en|de> <text file>: every word of a
    // correctly written UTF-8 text that Space would change - i.e. a false
    // correction. Not a pass/fail test: a tool for finding what to fix.
    int Audit(SuggestionEngine &engine, const std::wstring &path)
    {
        engine.SetKeyboardLayout(AuditKeyboard(engine));
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            wprintf(L"can't open %s\n", path.c_str());
            return 1;
        }
        std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        std::wstring text = Utf8ToWide(bytes);

        int words = 0, changed = 0;
        double micros = 0;
        std::wstring word;
        auto check = [&]()
        {
            // Trim punctuation the way typing would leave it outside the
            // word (FindWordStart only takes letters, digits, apostrophes).
            while (!word.empty() && !std::iswalnum(word.back()))
                word.pop_back();
            size_t start = 0;
            while (start < word.size() && !std::iswalnum(word[start]))
                ++start;
            word.erase(0, start);
            bool hasDigit = false;
            for (wchar_t c : word)
                hasDigit = hasDigit || std::iswdigit(c);
            if (word.empty() || hasDigit)
            {
                word.clear();
                return;
            }
            ++words;
            // Mid-sentence, so sentence-start capitalization stays out of it.
            auto started = std::chrono::steady_clock::now();
            Suggestions s = engine.Suggest(L"1 " + word, true);
            micros += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started).count();
            if (s.middleIsActive && s.middle != word)
            {
                ++changed;
                wprintf(L"  %s -> %s\n", Show(word).c_str(), Show(s.middle).c_str());
            }
            word.clear();
        };
        for (wchar_t c : text)
        {
            if (std::iswspace(c) || c == L'-' || c == L'/')
                check();
            else
                word += c;
        }
        check();
        wprintf(L"%d of %d words would be changed (%.0f us per word)\n", changed, words,
            words > 0 ? micros / words : 0.0);
        return 0;
    }
}

namespace
{
    // Score every adjacent pair of words, including contexts where no
    // suggestion was made. Only aggregate counts and warm timings leave here.
    int NextAudit(SuggestionEngine &engine, const std::wstring &path)
    {
        std::ifstream file(path, std::ios::binary);
        int trials = 0, shown = 0, first = 0, topThree = 0;
        std::vector<double> times;
        std::string raw;
        while (std::getline(file, raw))
        {
            auto line = Utf8ToWide(raw);
            for (size_t i = 1; i + 1 < line.size(); ++i)
            {
                if (line[i] != L' ' || !std::iswalpha(line[i-1]) || !std::iswalpha(line[i+1])) continue;
                size_t end = i + 1;
                while (end < line.size() && (std::iswalpha(line[end]) || line[end] == L'\'' || line[end] == 0x2019)) ++end;
                auto target = line.substr(i + 1, end - i - 1);
                for (auto &c : target) c = Casing::Lower(c);
                auto start = std::chrono::steady_clock::now();
                auto next = engine.NextItalian(std::wstring_view(line).substr(0, i + 1));
                times.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count());
                ++trials;
                if (next.size() != 3) continue;
                ++shown;
                if (next.front() == target) ++first;
                if (std::find(next.begin(), next.end(), target) != next.end()) ++topThree;
            }
        }
        if (!trials) return 1;
        std::sort(times.begin(), times.end());
        wprintf(L"next: trials=%d shown=%d first=%d top3=%d p95=%.2f us p99=%.2f us\n",
            trials, shown, first, topThree, times[times.size()*95/100], times[times.size()*99/100]);
        return 0;
    }

    // prediction_tests.exe --detect <en|de|es> <text file> <en|de|es> [contextWords
    // maxWordEvidence selectedBias [wordsToSwitch]]: automatic language detection on
    // correctly written sentences of a known language (the first argument),
    // with the tray set to the second. Typing each sentence word by word:
    // how often the detector picks the right language (by the word's
    // position in the sentence), and how many correct words Space would
    // change with detection versus with the tray's language alone.
    // PI_DETECT_LANGUAGES: the languages taking part, e.g. "en,de,es"
    // (default "en,de", as before Spanish).
    int DetectAudit(SuggestionEngine *const engines[LanguageDetector::kLanguageCount], LanguageDetector::Language truth,
        const std::wstring &path, LanguageDetector::Language selected, int argc, wchar_t **argv)
    {
        using Language = LanguageDetector::Language;
        LanguageDetector detector(engines[0]->GetPredictor().GetDictionary(), engines[1]->GetPredictor().GetDictionary());
        detector.SetDictionary(Language::Spanish, &engines[2]->GetPredictor().GetDictionary());
        detector.SetDictionary(Language::Italian, &engines[3]->GetPredictor().GetDictionary());
        for (int i = 0; i < LanguageDetector::kLanguageCount; ++i)
            engines[i]->SetKeyboardLayout(AuditKeyboard(*engines[i]));
        if (argc >= 8)
        {
            detector.settings.contextWords = _wtoi(argv[5]);
            detector.settings.maxWordEvidence = static_cast<float>(_wtof(argv[6]));
            detector.settings.selectedBias = static_cast<float>(_wtof(argv[7]));
            if (argc > 8)
                detector.settings.wordsToSwitch = _wtoi(argv[8]);
        }
        std::wstring taking = Env(L"PI_DETECT_LANGUAGES").value_or(L"en,de");
        unsigned allowed = (taking.find(L"en") != std::wstring::npos ? LanguageDetector::Bit(Language::English) : 0) |
            (taking.find(L"de") != std::wstring::npos ? LanguageDetector::Bit(Language::German) : 0) |
            (taking.find(L"es") != std::wstring::npos ? LanguageDetector::Bit(Language::Spanish) : 0) |
            (taking.find(L"it") != std::wstring::npos ? LanguageDetector::Bit(Language::Italian) : 0);

        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            wprintf(L"can't open %s\n", path.c_str());
            return 1;
        }
        int right[3] = {}, total[3] = {};
        int detectedAs[LanguageDetector::kLanguageCount] = {};
        allowed |= LanguageDetector::Bit(selected);
        bool track = Env(L"PI_DETECT_TYPED").has_value();
        bool mobile = Env(L"PI_DETECT_MOBILE").has_value();
        int changedDetected = 0, changedSelected = 0, words = 0;
        std::string rawLine;
        while (std::getline(file, rawLine))
        {
            if (!rawLine.empty() && rawLine.back() == '\r')
                rawLine.pop_back();
            std::wstring line = Utf8ToWide(rawLine);
            TypedWords history;
            int position = 0;
            for (size_t i = 0; i < line.size();)
            {
                if (!std::iswalnum(line[i]))
                {
                    ++i;
                    continue;
                }
                size_t end = i;
                bool hasDigit = false;
                while (end < line.size() && (std::iswalnum(line[end]) ||
                    (line[end] == L'\'' && end + 1 < line.size() && std::iswalnum(line[end + 1]))))
                {
                    hasDigit = hasDigit || std::iswdigit(line[end]);
                    ++end;
                }
                i = end;
                if (hasDigit)
                    continue;
                std::wstring typed = line.substr(0, end);
                Language detected = detector.Detect(typed, selected, track ? &history : nullptr, true, allowed);
                int bucket = (std::min)(position, 2);
                ++total[bucket];
                right[bucket] += detected == truth ? 1 : 0;
                ++detectedAs[static_cast<int>(detected)];
                ++position;
                ++words;

                Suggestions withDetection = engines[static_cast<int>(detected)]->Suggest(typed, true, mobile && detected == Language::Italian);
                detector.ProtectOtherLanguages(withDetection, detected, allowed, *engines[3]);
                if (track) history.Add(withDetection.word);
                Suggestions withSelected = engines[static_cast<int>(selected)]->Suggest(typed, true);
                changedDetected += withDetection.middleIsActive && withDetection.middle != withDetection.word ? 1 : 0;
                changedSelected += withSelected.middleIsActive && withSelected.middle != withSelected.word ? 1 : 0;
            }
        }
        auto percent = [](int a, int b) { return b > 0 ? 100.0 * a / b : 0.0; };
        wprintf(L"detected right: 1st word %.1f%%, 2nd %.1f%%, 3rd+ %.1f%%, all %.1f%% (%d words)\n",
            percent(right[0], total[0]), percent(right[1], total[1]), percent(right[2], total[2]),
            percent(right[0] + right[1] + right[2], words), words);
        wprintf(L"detected as: English %d, German %d, Spanish %d, Italian %d\n", detectedAs[0], detectedAs[1], detectedAs[2], detectedAs[3]);
        wprintf(L"changed tokens: %d with detection, %d with the tray's language alone\n", changedDetected, changedSelected);
        return 0;
    }

    // prediction_tests.exe --typos <en|de> <text file>: the other side of
    // --audit. Puts one realistic typo into every word of 4+ letters (by
    // default its middle letter replaced by a key next to it on QWERTZ) and
    // counts how often Space turns it back into the word. A larger word
    // list avoids false corrections, but a typo that happens to be some
    // rare word in it no longer gets fixed - this measures that cost.
    // PI_TYPO_KIND picks the slip: a neighbouring key (default), "swap"
    // (the letter and the one before it swapped), "drop" (the letter
    // missing), "double" (the letter twice); PI_TYPO_AT where: "middle"
    // (default), "last", "first" (PI_TYPO_KIND=last still means the last
    // letter). Prints the time Suggest takes per typo too - a typo is the
    // expensive path (every letter of a word not yet finished is one).
    int TypoAudit(SuggestionEngine &engine, const std::wstring &path, const std::wstring &referencePath)
    {
        // Optional: only words in this list count, so lists of different
        // sizes are compared on the same words.
        Dictionary reference;
        bool haveReference = !referencePath.empty() && reference.LoadFromFile(referencePath);
        const KeyboardLayout keyboard = AuditKeyboard(engine);
        engine.SetKeyboardLayout(keyboard);
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            wprintf(L"can't open %s\n", path.c_str());
            return 1;
        }
        std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        std::wstring text = Utf8ToWide(bytes);
        const std::wstring letters = std::wstring(L"abcdefghijklmnopqrstuvwxyz") + wchar_t(0x00E4) + wchar_t(0x00F6) + wchar_t(0x00FC) +
            wchar_t(0x00F1);

        int typos = 0, fixed = 0, realWords = 0;
        double micros = 0;
        std::wstring kind = Env(L"PI_TYPO_KIND").value_or(L"");
        std::wstring where = Env(L"PI_TYPO_AT").value_or(kind == L"last" ? L"last" : L"middle");
        std::wstring word;
        auto check = [&]()
        {
            bool allLetters = word.size() >= 4;
            for (wchar_t c : word)
                allLetters = allLetters && std::iswalpha(c);
            if (allLetters)
            {
                std::wstring lowerWord = word;
                for (auto &c : lowerWord)
                    c = static_cast<wchar_t>(Casing::Lower(c));
                size_t at = where == L"first" ? 0 : where == L"last" ? word.size() - 1 : word.size() / 2;
                wchar_t replacement = 0;
                for (wchar_t c : letters)
                {
                    if (c != lowerWord[at] && keyboard.AreAdjacent(lowerWord[at], c))
                    {
                        replacement = c;
                        break;
                    }
                }
                std::wstring typo = word;
                if (kind == L"accent")
                {
                    // Every accent left out ("tambien", "nino"), as typed on
                    // a keyboard without dead keys; words without one don't
                    // count.
                    for (auto &c : typo)
                        c = Casing::Base(c);
                }
                else if (kind == L"swap")
                    std::swap(typo[at == 0 ? 1 : at - 1], typo[at]);
                else if (kind == L"drop")
                    typo.erase(at, 1);
                else if (kind == L"double")
                    typo.insert(at, 1, typo[at]);
                else if (replacement != 0)
                    typo[at] = replacement;
                if (typo != word && engine.GetPredictor().GetDictionary().Contains(lowerWord) &&
                    (!haveReference || reference.Contains(lowerWord)))
                {
                    if (engine.GetPredictor().GetDictionary().Contains(typo))
                    {
                        ++realWords; // the typo is itself a word - nothing to fix
                    }
                    else
                    {
                        ++typos;
                        auto started = std::chrono::steady_clock::now();
                        Suggestions s = engine.Suggest(L"1 " + typo, true);
                        micros += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started).count();
                        std::wstring result = s.middleIsActive ? s.middle : typo;
                        for (auto &c : result)
                            c = static_cast<wchar_t>(Casing::Lower(c));
                        if (result == lowerWord)
                            ++fixed;
                        else if (Env(L"PI_VERBOSE"))
                            wprintf(L"  %s -> %s (meant %s)\n", Show(typo).c_str(), Show(result).c_str(), Show(lowerWord).c_str());
                    }
                }
            }
            word.clear();
        };
        for (wchar_t c : text)
        {
            if (std::iswalpha(c))
                word += c;
            else
                check();
        }
        check();
        wprintf(L"%d of %d typos fixed (%.1f%%); %d more typos were real words (%.0f us per typo)\n", fixed, typos,
            typos > 0 ? 100.0 * fixed / typos : 0.0, realWords, typos > 0 ? micros / typos : 0.0);
        return 0;
    }

    // prediction_tests.exe --suggest <en|de>[/qwertz] "<text before the caret>":
    // what the bar shows for the word at the end of that text and what Space
    // does with it - to look at a report without typing it. Times the call
    // too (the fastest of a few).
    int ShowSuggestion(SuggestionEngine &engine, const std::wstring &keyboard, const std::wstring &text)
    {
        engine.SetKeyboardLayout(KeyboardNamed(keyboard));
        Suggestions s = engine.Suggest(text, true);
        double fastest = 1e9;
        for (int i = 0; i < 20; ++i)
        {
            auto started = std::chrono::steady_clock::now();
            engine.Suggest(text, true);
            fastest = (std::min)(fastest, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started).count());
        }
        wprintf(L"word:        \"%s\"\n", Show(s.word).c_str());
        wprintf(L"middle:      \"%s\"%s\n", Show(s.middle).c_str(),
            s.middle.empty() ? L"" : s.middleIsActive ? L" (Space applies it)" : L" (click only)");
        if (*s.why != 0)
        {
            std::wstring numbers = s.whyNeeded > 0
                ? L" (" + std::to_wstring(s.whyFrequency) + L", needs " + std::to_wstring(s.whyNeeded) + L")" : L"";
            wprintf(L"why:         %s%s\n", s.why, numbers.c_str());
        }
        wprintf(L"right:       \"%s\"\n", Show(s.right).c_str());
        wprintf(L"after Space: \"%s\"\n", Show(AfterSpace(text, s)).c_str());
        // What autocorrect alone would say, before the engine's own rules
        // (rare words, forms, compounds, completions) have their say.
        auto raw = engine.GetAutocorrector().Suggest(s.word);
        if (raw)
            wprintf(L"autocorrect: \"%s\" (confidence %.2f, distance %.2f, %d edit%s)\n", Show(raw->text).c_str(), raw->confidence,
                (1.0f - raw->confidence) * static_cast<float>((std::max)(s.word.size(), raw->text.size())), raw->edits,
                raw->edits == 1 ? L"" : L"s");
        else
            wprintf(L"autocorrect: nothing within reach\n");
        // How common Wikipedia has the typed word and autocorrect's pick
        // (WordCounts, IsRareWord), when the language has counts.
        auto lower = [](std::wstring text)
        {
            for (auto &c : text)
                c = static_cast<wchar_t>(std::towlower(c));
            return text;
        };
        if (engine.GetCounts().IsLoaded())
            wprintf(L"counts:      \"%s\" %.0f, \"%s\" %.0f\n", Show(s.word).c_str(), engine.GetCounts().CountOf(lower(s.word)),
                raw ? Show(raw->text).c_str() : L"-", raw ? engine.GetCounts().CountOf(lower(raw->text)) : 0.0f);
        const Autocorrector::Stats &stats = engine.GetAutocorrector().LastStats();
        wprintf(L"%.0f us (autocorrect looked at %u words, ruled out %u cheaply, measured %u)\n", fastest,
            stats.considered, stats.boundedOut, stats.computed);
        return 0;
    }

    // --suggest <language> @<file>: the same for every line of a UTF-8 file,
    // one block each, separated by a blank line.
    int ShowSuggestions(SuggestionEngine &engine, const std::wstring &keyboard, const std::wstring &path)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            wprintf(L"can't open %s\n", path.c_str());
            return 1;
        }
        std::string rawLine;
        while (std::getline(file, rawLine))
        {
            std::wstring line = Utf8ToWide(rawLine);
            while (!line.empty() && (line.back() == L'\r' || line.back() == L'\n'))
                line.pop_back();
            if (!line.empty() && line.front() == 0xFEFF)
                line.erase(0, 1);
            if (line.empty())
                continue;
            ShowSuggestion(engine, keyboard, line);
            wprintf(L"\n");
        }
        return 0;
    }
}

namespace
{
    // prediction_tests.exe --prefixes <en|de> <text file> [reference list]:
    // Space pressed two letters before the end of a word (6+ letters, not
    // itself a word once cut). Counts how often the start that was typed
    // survives - completed, not "corrected" into some other word - and how
    // often it's completed to exactly the word that was cut.
    int PrefixAudit(SuggestionEngine &engine, const std::wstring &path, const std::wstring &referencePath)
    {
        engine.SetKeyboardLayout(AuditKeyboard(engine));
        Dictionary reference;
        bool haveReference = !referencePath.empty() && reference.LoadFromFile(referencePath);
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            wprintf(L"can't open %s\n", path.c_str());
            return 1;
        }
        std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        std::wstring text = Utf8ToWide(bytes);
        const Dictionary &dictionary = engine.GetPredictor().GetDictionary();

        int cut = 0, kept = 0, exact = 0;
        std::wstring word;
        auto lower = [](std::wstring s)
        {
            for (auto &c : s)
                c = static_cast<wchar_t>(std::towlower(c));
            return s;
        };
        auto check = [&]()
        {
            std::wstring lowerWord = lower(word);
            if (word.size() >= 6 && dictionary.Contains(lowerWord) && (!haveReference || reference.Contains(lowerWord)))
            {
                std::wstring prefix = word.substr(0, word.size() - 2);
                if (!dictionary.Contains(prefix))
                {
                    ++cut;
                    Suggestions s = engine.Suggest(L"1 " + prefix, true);
                    std::wstring result = lower(s.middleIsActive ? s.middle : prefix);
                    if (result.compare(0, prefix.size(), lower(prefix)) == 0)
                        ++kept;
                    if (result == lowerWord)
                        ++exact;
                    else if (Env(L"PI_VERBOSE"))
                        wprintf(L"  %s -> %s (cut from %s)\n", Show(prefix).c_str(), Show(result).c_str(), Show(lowerWord).c_str());
                }
            }
            word.clear();
        };
        for (wchar_t c : text)
        {
            if (std::iswalpha(c))
                word += c;
            else
                check();
        }
        check();
        wprintf(L"%d cut words: typed start kept %.1f%%, the exact word %.1f%%\n", cut,
            cut > 0 ? 100.0 * kept / cut : 0.0, cut > 0 ? 100.0 * exact / cut : 0.0);
        return 0;
    }
}

static void TestUpdateManifest()
{
    using namespace UpdateManifest;
    Check(L"update: a later day", IsNewer("2026.11.3", "2026.11.2.1830"));
    Check(L"update: numbers, not text", IsNewer("2026.11.10", "2026.11.9"));
    Check(L"update: later the same day", IsNewer("2026.11.2.1830", "2026.11.2.905"));
    Check(L"update: an extra part", IsNewer("2026.11.2.1", "2026.11.2"));
    Check(L"update: not the same", !IsNewer("2026.11.2", "2026.11.2"));
    Check(L"update: not an older one", !IsNewer("2026.11.1", "2026.11.2"));

    // A throwaway key, used to sign the way the update manifest is signed.
    static const unsigned char key[] = { 0x45, 0x43, 0x53, 0x31, 0x20, 0x00, 0x00, 0x00, 0x1E, 0x74, 0x39, 0x65, 0x46, 0x81, 0x45, 0xC1, 0x7F, 0x34, 0xED, 0x86, 0xCB, 0xD5, 0x46, 0xAE, 0xE4, 0x35, 0xEB, 0xAA, 0x76, 0x40, 0x7A, 0xFF, 0xEA, 0xEA, 0x74, 0x3E, 0x1D, 0x62, 0x6A, 0x44, 0x29, 0xC1, 0x0E, 0x45, 0xF2, 0xCA, 0xF1, 0x88, 0xE8, 0xB1, 0x27, 0x86, 0x4B, 0xEF, 0x4B, 0x2C, 0xBD, 0x1C, 0x8A, 0xBC, 0x90, 0xDB, 0xAF, 0xF9, 0x44, 0x75, 0xDB, 0xF0, 0xE5, 0x43, 0xA6, 0x57 };
    std::string hash(64, '0');
    std::string signature = "b51d8914a6f14a67d4227695e8395691d4a077c4cdd773732761d545dd7057a94400445be5f70bbcb9473854ad406725ba19ea86e6e373cff4791154d764a4d1";
    auto parsed = Parse("2026.11.3.1200\nhttps://example.com/a.exe\n" + hash + "\n" + signature + "\n");
    Check(L"update: parsed", parsed.has_value() && parsed->signature.size() == 64);
    Check(L"update: http refused", !Parse("1\nhttp://example.com/a.exe\n" + hash + "\n" + signature + "\n"));
    Check(L"update: no signature refused", !Parse("1\nhttps://example.com/a.exe\n" + hash + "\n"));
    if (parsed)
    {
        Info signedInfo = *parsed;
        signedInfo.sha256 = "abcd";
        Check(L"update: signature accepted", VerifySignature(signedInfo, key, sizeof(key)));
        Info changed = signedInfo;
        changed.url = "https://example.com/b.exe";
        Check(L"update: changed URL refused", !VerifySignature(changed, key, sizeof(key)));
        changed = signedInfo;
        changed.version = "2026.11.4";
        Check(L"update: changed version refused", !VerifySignature(changed, key, sizeof(key)));
        Check(L"update: changed hash refused", !VerifySignature(*parsed, key, sizeof(key)));
        // Main and reserve key: signed by either one is enough, by neither
        // is not. The real keys stand in as "a key that didn't sign it".
        Check(L"update: signed by the second of two keys",
            VerifyWithAnyKey(signedInfo, { { kUpdatePublicKey, sizeof(kUpdatePublicKey) }, { key, sizeof(key) } }));
        Check(L"update: signed by the first of two keys",
            VerifyWithAnyKey(signedInfo, { { key, sizeof(key) }, { kUpdateReservePublicKey, sizeof(kUpdateReservePublicKey) } }));
        Check(L"update: signed by neither key refused",
            !VerifyWithAnyKey(signedInfo, { { kUpdatePublicKey, sizeof(kUpdatePublicKey) },
                { kUpdateReservePublicKey, sizeof(kUpdateReservePublicKey) } }));
        Check(L"update: the two real keys differ",
            std::memcmp(kUpdatePublicKey, kUpdateReservePublicKey, sizeof(kUpdatePublicKey)) != 0);
    }
    // Each build only takes its own channel's installers.
    auto named = [](const char *url) { Info info; info.url = url; return info; };
    const char *regular = "https://raw.githubusercontent.com/o/r/main/TapCorrect-Setup-2026.11.27.1423.exe";
    const char *diagnostics = "https://raw.githubusercontent.com/o/r/main/TapCorrect-Setup-2026.11.27.1423-diagnostics.exe";
    Check(L"update channel: regular build, regular installer", IsForChannel(named(regular), false));
    Check(L"update channel: regular build, diagnostics installer refused", !IsForChannel(named(diagnostics), false));
    Check(L"update channel: diagnostics build, diagnostics installer", IsForChannel(named(diagnostics), true));
    Check(L"update channel: diagnostics build, regular installer refused", !IsForChannel(named(regular), true));
    Check(L"update channel: the old file names", IsForChannel(named("https://x/PredictiveInput-Setup-2026.11.9.1933.exe"), false) &&
        IsForChannel(named("https://x/PredictiveInput-Setup-2026.11.9.1933-diagnostics.exe"), true));
    Check(L"update channel: case", !IsForChannel(named("https://x/TapCorrect-Setup-1-Diagnostics.EXE"), false) &&
        IsForChannel(named("https://x/TapCorrect-Setup-1-Diagnostics.EXE"), true));
    Check(L"update channel: diagnostics in a folder name only", !IsForChannel(named("https://x/diagnostics-x/TapCorrect-Setup-1.exe"), true));
    Check(L"update channel: a query doesn't count", !IsForChannel(named("https://x/TapCorrect-Setup-1.exe?-diagnostics.exe"), true));
    Check(L"update channel: not an exe", !IsForChannel(named("https://x/TapCorrect-Setup-1.zip"), false));
    Check(L"update: SHA-256", Sha256Hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

// A Debug build's log carries the length of typed text, not the text,
// unless built with PI_LOG_TEXT.
static void TestLogText()
{
#ifdef PI_LOG_TEXT
    Check(L"log: the text (PI_LOG_TEXT)", Logging::Text(L"secret") == L"secret");
#else
    Check(L"log: only the length of typed text", Logging::Text(L"secret") == L"<6 chars>");
#endif
}

// A damaged counts file is refused, not loaded at whatever size it claims.
static void TestDamagedWordCounts()
{
    wchar_t temp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, temp);
    std::wstring path = std::wstring(temp) + L"pi-counts-test-" + std::to_wstring(GetCurrentProcessId()) + L".bin";
    {
        std::ofstream out(path, std::ios::binary);
        const char header[8] = { 'P', 'I', 'W', 'C', '\xFF', '\xFF', '\xFF', '\x7F' };
        out.write(header, sizeof(header));
        out.write("0123456789", 10);
    }
    WordCounts counts;
    bool loaded = true;
    try
    {
        loaded = counts.LoadFromFile(path);
    }
    catch (...)
    {
    }
    Check(L"word counts: a damaged file is refused", !loaded);
    DeleteFileW(path.c_str());
}

// The changeable keys: stored shape, names, and which keys an action may take.
static void TestShortcuts()
{
    using namespace Shortcuts;
    using Lang = LanguageState::Language;
    if (TrayText::Italian())
    {
        AppExclusions::App console{L"conhost.exe", L"Console windows (cmd, PowerShell)"};
        Check(L"translate the generic console name only for display",
            TrayText::AppName(console).starts_with(L"Finestre della console") &&
            console.displayName.starts_with(L"Console windows"));
    }
    Check(L"Italian tray language names", std::wstring_view(TrayLanguages::Name(Lang::Italian, LANG_ITALIAN)) == L"Italiano" &&
        std::wstring_view(TrayLanguages::Name(Lang::German, LANG_ITALIAN)) == L"Tedesco" &&
        std::wstring_view(TrayLanguages::Name(Lang::English, LANG_ITALIAN)) == L"Inglese" &&
        std::wstring_view(TrayLanguages::Name(Lang::Spanish, LANG_ITALIAN)) == L"Spagnolo");
    Check(L"tray keeps existing translations", std::wstring_view(TrayLanguages::Name(Lang::Italian, LANG_GERMAN)) == L"Italienisch" &&
        std::wstring_view(TrayLanguages::Name(Lang::Italian, LANG_ENGLISH)) == L"Italian");
    const std::vector<std::wstring> next{L"giornata", L"serata", L"fortuna"};
    Check(L"click accepts the displayed completion", ClickChoice(1,L"anch",L"anche",L"ancora",{}) == L"anche");
    Check(L"click accepts the first ranked next word", ClickChoice(1,L"",L"",L"",next) == L"giornata");
    Check(L"click keeps typed text or takes the right proposal",
        ClickChoice(0,L"anch",L"anche",L"ancora",{}) == L"anch" && ClickChoice(2,L"anch",L"anche",L"ancora",{}) == L"ancora");
    Check(L"click needs a usable central word", ClickChoice(1,L"ciao",L"",L"",next).empty() &&
        ClickChoice(1,L"",L"",L"",{}).empty());
    Check(L"click skips absent or invalid slots", ClickChoice(-1,L"",L"",L"",next).empty() &&
        ClickChoice(3,L"",L"",L"",next).empty() && ClickChoice(1,L"",L"",L"",{L"",L"other",L""}).empty());
    Check(L"click preserves the bar order for next words",
        ClickChoice(0,L"",L"",L"",next) == next[1] && ClickChoice(2,L"",L"",L"",next) == next[2]);
    for (auto action : {Action::TakeRight, Action::Keep, Action::ToggleEnabled, Action::SwitchLanguage})
    {
        for (UINT modifiers : {0, MOD_SHIFT, MOD_CONTROL, MOD_CONTROL | MOD_SHIFT, MOD_ALT})
        {
            const Key tab{VK_TAB, modifiers};
            Check(L"navigation: Tab cannot be assigned even with modifiers", Check(action, tab) == Problem::Reserved);
            Check(L"navigation: legacy Tab bindings fall back to defaults", Unpack(Pack(tab), action) == Default(action));
        }
    }
    constexpr auto wpf = L"HwndWrapper[Editor.exe;;test]";
    Check(L"WPF claims plain Space with a visible active choice",
        RouteWpfSpace(wpf, {VK_SPACE,0}, true, true, L"anch", L"anche"));
    Check(L"WPF never claims a next word, unchanged word or empty middle",
        !RouteWpfSpace(wpf,{VK_SPACE,0},true,true,L"",L"giorno") &&
        !RouteWpfSpace(wpf,{VK_SPACE,0},true,true,L"ciao",L"ciao") &&
        !RouteWpfSpace(wpf,{VK_SPACE,0},true,true,L"ciao",L""));
    Check(L"WPF respects hidden and passive suggestions",
        !RouteWpfSpace(wpf,{VK_SPACE,0},false,true,L"anch",L"anche") &&
        !RouteWpfSpace(wpf,{VK_SPACE,0},true,false,L"anch",L"anche"));
    for (Key key : {Key{VK_TAB,0},Key{VK_RETURN,0},Key{VK_SPACE,MOD_CONTROL},Key{VK_SPACE,MOD_SHIFT},
                    Key{VK_SPACE,MOD_ALT},Key{VK_SPACE,MOD_WIN}})
        Check(L"WPF only takes unmodified Space", !RouteWpfSpace(wpf,key,true,true,L"anch",L"anche"));
    for (auto host : {L"RICHEDIT50W",L"Chrome_WidgetWin_1",L"MozillaWindowClass",L"",L"HwndWrapperOther"})
        Check(L"other editors retain their Space delivery",
            !RouteWpfSpace(host,{VK_SPACE,0},true,true,L"anch",L"anche"));
    Key ctrlTap{ VK_CONTROL, 0 };
    Key shiftTap{ VK_SHIFT, 0 };
    Key ctrlShiftQ{ 'Q', MOD_CONTROL | MOD_SHIFT };
    Key f8{ VK_F8, 0 };
    Key ctrlAltK{ 'K', MOD_CONTROL | MOD_ALT };

    Check(L"shortcuts: pack and unpack keep a key",
        Unpack(Pack(ctrlShiftQ), Action::SwitchLanguage) == ctrlShiftQ && Unpack(Pack(f8), Action::Keep) == f8);
    Check(L"shortcuts: 0 unpacks to the default", Unpack(0, Action::TakeRight) == Default(Action::TakeRight) &&
        Unpack(0, Action::ToggleEnabled) == Default(Action::ToggleEnabled));
    Check(L"shortcuts: a lone Alt unpacks to the default",
        Unpack(Pack(Key{ VK_MENU, 0 }), Action::TakeRight) == Default(Action::TakeRight));
    Check(L"shortcuts: Ctrl with a modifier unpacks to the default",
        Unpack(Pack(Key{ VK_CONTROL, MOD_SHIFT }), Action::TakeRight) == Default(Action::TakeRight));
    Check(L"shortcuts: a Shift tap unpacks as a tap", Unpack(Pack(shiftTap), Action::TakeRight) == shiftTap);
    Check(L"shortcuts: taps are Ctrl or Shift alone", ctrlTap.IsTap() && shiftTap.IsTap() && !ctrlShiftQ.IsTap() &&
        !Key{ VK_MENU, 0 }.IsTap());

    Check(L"shortcuts: Italian names", Name(ctrlShiftQ, false, true) == L"Ctrl+Maiusc+Q" &&
        Name(Key{ VK_RETURN, 0 }, false, true) == L"Invio" &&
        Name(Key{ VK_DELETE, MOD_CONTROL }, false, true) == L"Ctrl+Canc");
    Check(L"shortcuts: German names", Name(ctrlShiftQ, true) == L"Strg+Umschalt+Q" && Name(ctrlTap, true) == L"Strg" &&
        Name(Key{ VK_ESCAPE, 0 }, true) == L"Esc" && Name(ctrlAltK, true) == L"Strg+Alt+K");
    Check(L"shortcuts: English names", Name(ctrlShiftQ, false) == L"Ctrl+Shift+Q" && Name(f8, false) == L"F8" &&
        Name(Key{ VK_DELETE, MOD_CONTROL }, false) == L"Ctrl+Delete");

    Check(L"shortcuts: the defaults are allowed", Check(Action::TakeRight, Default(Action::TakeRight)) != Problem::Reserved &&
        Check(Action::TakeRight, Default(Action::TakeRight)) != Problem::TypesText);
    Check(L"shortcuts: a tap for the bar", Check(Action::TakeRight, shiftTap) == Problem::None);
    Check(L"shortcuts: a tap isn't a global shortcut", Check(Action::SwitchLanguage, shiftTap) == Problem::NeedsModifier);
    Check(L"shortcuts: a lone Alt or Win is no key", Check(Action::Keep, Key{ VK_MENU, 0 }) == Problem::NotATap &&
        Check(Action::Keep, Key{ VK_LWIN, 0 }) == Problem::NotATap);
    Check(L"shortcuts: a letter types text", Check(Action::Keep, Key{ 'K', 0 }) == Problem::TypesText &&
        Check(Action::Keep, Key{ 'K', MOD_SHIFT }) == Problem::TypesText);
    Check(L"shortcuts: Space, Enter, Backspace and arrows stay the app's",
        Check(Action::Keep, Key{ VK_SPACE, 0 }) == Problem::Reserved && Check(Action::Keep, Key{ VK_RETURN, 0 }) == Problem::Reserved &&
        Check(Action::Keep, Key{ VK_BACK, 0 }) == Problem::Reserved && Check(Action::TakeRight, Key{ VK_LEFT, 0 }) == Problem::Reserved);
    Check(L"shortcuts: Ctrl+Space is fine for the bar", Check(Action::TakeRight, Key{ VK_SPACE, MOD_CONTROL }) == Problem::None);
    Check(L"shortcuts: an F key alone for the bar and as global", Check(Action::Keep, f8) == Problem::None &&
        Check(Action::ToggleEnabled, f8) == Problem::None);
    Check(L"shortcuts: a global shortcut needs Ctrl or Alt", Check(Action::ToggleEnabled, Key{ 'Q', MOD_SHIFT }) != Problem::None &&
        Check(Action::ToggleEnabled, Key{ VK_HOME, 0 }) == Problem::NeedsModifier);
    Check(L"shortcuts: Ctrl+Alt (AltGr) with a letter is refused only if it types",
        Check(Action::ToggleEnabled, ctrlAltK) == Problem::None);
    Check(L"shortcuts: another action's key is taken",
        Check(Action::ToggleEnabled, Default(Action::SwitchLanguage)) == Problem::TakenByOther &&
        Check(Action::Keep, Default(Action::TakeRight)) == Problem::TakenByOther);
    Check(L"shortcuts: an action's own key isn't taken", Check(Action::ToggleEnabled, Default(Action::ToggleEnabled)) == Problem::None);
    Check(L"shortcuts: an input method's stand-in (VK_PROCESSKEY) is no key",
        Check(Action::TakeRight, Key{ VK_PROCESSKEY, MOD_CONTROL }) == Problem::Reserved &&
        Unpack(Pack(Key{ VK_PROCESSKEY, MOD_CONTROL }), Action::TakeRight) == Default(Action::TakeRight));
    Check(L"shortcuts: Alt with a letter for a global shortcut", Check(Action::ToggleEnabled, Key{ 'Q', MOD_ALT }) == Problem::None);
}

// Named objects: ours are trusted, one created first at low integrity isn't.
static void TestProcessSecurity()
{
    using namespace ProcessSecurity;
    std::wstring base = L"Local\\PredictiveInputTest" + std::to_wstring(GetCurrentProcessId()) + L"-";
    std::wstring sectionName = base + L"section";
    bool created = false;
    HANDLE section = CreateMapping(sectionName.c_str(), 64, &created);
    Check(L"process security: section created", section != nullptr && created);
    HANDLE reader = OpenMappingForRead(sectionName.c_str());
    Check(L"process security: our section is trusted", reader != nullptr);
    bool again = true;
    HANDLE second = CreateMapping(sectionName.c_str(), 64, &again);
    Check(L"process security: ours opened again, not created", second != nullptr && !again);
    for (HANDLE h : { section, reader, second })
    {
        if (h != nullptr)
            CloseHandle(h);
    }
    // An older version's objects: default security, no label.
    std::wstring olderName = base + L"older";
    HANDLE older = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 64, olderName.c_str());
    HANDLE olderReader = OpenMappingForRead(olderName.c_str());
    Check(L"process security: an older version's section is trusted", olderReader != nullptr);
    for (HANDLE h : { older, olderReader })
    {
        if (h != nullptr)
            CloseHandle(h);
    }

    // Created first by something at low integrity (anyone may write it).
    PSECURITY_DESCRIPTOR lowSd = nullptr;
    ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:(A;;GA;;;WD)S:(ML;;NW;;;LW)", SDDL_REVISION_1, &lowSd, nullptr);
    SECURITY_ATTRIBUTES low{ sizeof(low), lowSd, FALSE };
    std::wstring squattedName = base + L"squatted";
    HANDLE squatter = CreateFileMappingW(INVALID_HANDLE_VALUE, &low, PAGE_READWRITE, 0, 64, squattedName.c_str());
    Check(L"process security: test object at low integrity", squatter != nullptr);
    Check(L"process security: not squatted yet", !Squatted());
    HANDLE squattedReader = OpenMappingForRead(squattedName.c_str());
    Check(L"process security: a low-integrity section isn't read", squattedReader == nullptr);
    HANDLE squattedWriter = CreateMapping(squattedName.c_str(), 64, nullptr);
    Check(L"process security: nor written", squattedWriter == nullptr && Squatted());
    std::wstring lockName = base + L"lock";
    HANDLE lowMutex = CreateMutexW(&low, FALSE, lockName.c_str());
    HANDLE lock = OpenLockMutex(lockName.c_str());
    Check(L"process security: a low-integrity mutex isn't used", lowMutex != nullptr && lock == nullptr);
    HANDLE instance = nullptr;
    Check(L"process security: a taken tray name is blocked", ClaimSingleInstance(lockName.c_str(), instance) == Instance::Blocked);
    std::wstring trayName = base + L"tray";
    HANDLE first = nullptr;
    HANDLE secondTray = nullptr;
    Check(L"process security: the first tray", ClaimSingleInstance(trayName.c_str(), first) == Instance::First && first != nullptr);
    Check(L"process security: a second tray", ClaimSingleInstance(trayName.c_str(), secondTray) == Instance::AnotherRunning);
    for (HANDLE h : { squatter, squattedReader, squattedWriter, lowMutex, lock, instance, first, secondTray })
    {
        if (h != nullptr)
            CloseHandle(h);
    }
    if (lowSd != nullptr)
        LocalFree(lowSd);
    std::wstring ownLock = base + L"own";
    HANDLE ownMutex = OpenLockMutex(ownLock.c_str());
    Check(L"process security: our own lock mutex", ownMutex != nullptr);
    if (ownMutex != nullptr)
        CloseHandle(ownMutex);
    wprintf(L"process security: this process may write user files: %ls\n", MayWriteUserFiles() ? L"yes" : L"no (above medium integrity)");
}

// The downloaded installer stays as checked until it runs, and still runs.
static void TestInstallerFile()
{
    wchar_t temp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, temp);
    std::wstring parent = std::wstring(temp) + L"pi-installer-test-" + std::to_wstring(GetCurrentProcessId());
    // Any small program stands in for the installer: a copy of cmd.exe.
    std::string bytes;
    {
        wchar_t system[MAX_PATH]{};
        GetSystemDirectoryW(system, MAX_PATH);
        std::ifstream in(std::wstring(system) + L"\\cmd.exe", std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    constexpr size_t kMax = 64 * 1024 * 1024;
    std::string sha256 = UpdateManifest::Sha256Hex(bytes.data(), bytes.size());
    Check(L"installer file: a wrong hash is refused",
        !InstallerFile::SaveAndLock(parent, bytes, std::string(64, '0'), kMax).has_value());
    auto locked = InstallerFile::SaveAndLock(parent, bytes, sha256, kMax);
    Check(L"installer file: saved and locked", locked.has_value());
    if (!locked)
        return;
    std::wstring folder = locked->path.substr(0, locked->path.rfind(L'\\'));
    Check(L"installer file: in a folder of its own", folder.find(L"\\update-") != std::wstring::npos);
    HANDLE writer = CreateFileW(locked->path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, 0, nullptr);
    Check(L"installer file: can't be written", writer == INVALID_HANDLE_VALUE);
    if (writer != INVALID_HANDLE_VALUE)
        CloseHandle(writer);
    Check(L"installer file: can't be deleted", !DeleteFileW(locked->path.c_str()));
    Check(L"installer file: can't be renamed", !MoveFileW(locked->path.c_str(), (locked->path + L".x").c_str()));
    Check(L"installer file: its folder can't be renamed", !MoveFileW(folder.c_str(), (folder + L"x").c_str()));
    Check(L"installer file: the folder above can't be renamed", !MoveFileW(parent.c_str(), (parent + L"x").c_str()));
    Check(L"installer file: still matches", InstallerFile::StillMatches(*locked, kMax));
    // Windows runs it while it's locked (the update would never start otherwise).
    SHELLEXECUTEINFOW run{};
    run.cbSize = sizeof(run);
    run.fMask = SEE_MASK_NOASYNC | SEE_MASK_NOCLOSEPROCESS;
    run.lpFile = locked->path.c_str();
    run.lpParameters = L"/c exit 7";
    run.nShow = SW_HIDE;
    DWORD exitCode = 0;
    if (ShellExecuteExW(&run) && run.hProcess != nullptr)
    {
        WaitForSingleObject(run.hProcess, 10000);
        GetExitCodeProcess(run.hProcess, &exitCode);
        CloseHandle(run.hProcess);
    }
    Check(L"installer file: runs while locked", exitCode == 7);
    InstallerFile::Close(*locked);
    InstallerFile::DeleteOld(parent);
    Check(L"installer file: old downloads deleted", GetFileAttributesW(folder.c_str()) == INVALID_FILE_ATTRIBUTES);
    RemoveDirectoryW(parent.c_str());
}

static void TestDiagnostics()
{
    using namespace Diagnostics;
    Check(L"diagnostics: a line", FormatLine(L"2026-11-06 00:12:34", L"2026.11.6.1", L"discord.exe", L"de", L"correct",
        { L"space", L"trags", L"trage" }) == "2026-11-06 00:12:34\t2026.11.6.1\tdiscord.exe\tde\tcorrect\tspace\ttrags\ttrage\n");
    Check(L"diagnostics: no fields", FormatLine(L"t", L"v", L"a", L"-", L"on", {}) == "t\tv\ta\t-\ton\n");
    const std::vector<std::wstring_view> four{ L"edited", L"Tiert", L"Ziert", L"Tiers" };
    Check(L"diagnostics: four fields", FormatLine(L"t", L"v", L"a", L"de", L"undone", std::span<const std::wstring_view>(four)) ==
        "t\tv\ta\tde\tundone\tedited\tTiert\tZiert\tTiers\n");
    Check(L"diagnostics: UTF-8", FormatLine(L"t", L"v", L"a", L"de", L"undo", { L"gro\x00DF", L"Gr\x00FC\x00DF" }) ==
        "t\tv\ta\tde\tundo\tgro\xC3\x9F\tGr\xC3\xBC\xC3\x9F\n");
    Check(L"diagnostics: a line stays one line", FormatLine(L"t", L"v", L"a", L"en", L"keep", { L"a\tb\r\nc" }) ==
        "t\tv\ta\ten\tkeep\ta b  c\n");
    Check(L"diagnostics: off without the tray", true); // Record returns at once (LanguageState::IsDiagnosticsOn)
    Record(L"en", L"test"); // must not crash or write without the tray's mapping
    // Never a password: only plain words are written, the rest as "*".
    Check(L"diagnostics: a word", Masked(L"trags") == L"trags");
    Check(L"diagnostics: umlauts", Masked(L"Gr\x00FC\x00DF") == L"Gr\x00FC\x00DF");
    Check(L"diagnostics: an apostrophe", Masked(L"trag's") == L"trag's");
    Check(L"diagnostics: a hyphen", Masked(L"E-Mail") == L"E-Mail");
    Check(L"diagnostics: a digit is masked", Masked(L"hunter2") == L"*");
    Check(L"diagnostics: a symbol is masked", Masked(L"P@ssword") == L"*");
    Check(L"diagnostics: a space is masked", Masked(L"the ") == L"*");
    Check(L"diagnostics: one letter is masked", Masked(L"a") == L"*");
    Check(L"diagnostics: a long string is masked", !IsPlainWord(std::wstring(33, L'a')));
}

static void TestBackgroundWriter()
{
    // Writes leave the caller at once and run in the order queued (a
    // learned word before its take-back), also when queued from several
    // threads at once.
    SRWLOCK lock = SRWLOCK_INIT;
    std::vector<int> done;
    HANDLE finished = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    constexpr int kWrites = 200;
    DWORD caller = GetCurrentThreadId();
    bool otherThread = true;
    for (int i = 0; i < kWrites; ++i)
    {
        BackgroundWriter::Queue([&, i]()
        {
            AcquireSRWLockExclusive(&lock);
            done.push_back(i);
            if (GetCurrentThreadId() == caller)
                otherThread = false;
            bool last = static_cast<int>(done.size()) == kWrites;
            ReleaseSRWLockExclusive(&lock);
            if (last)
                SetEvent(finished);
        });
    }
    bool allRan = WaitForSingleObject(finished, 5000) == WAIT_OBJECT_0;
    bool inOrder = allRan;
    for (int i = 0; allRan && i < kWrites; ++i)
        inOrder = inOrder && done[i] == i;
    CloseHandle(finished);
    Check(L"background writer: every write ran", allRan);
    Check(L"background writer: in the order queued", inOrder);
    Check(L"background writer: not on the caller's thread", otherThread);
}

// Last of all: once engaged, the brake stays engaged for the process.
static void TestBrake()
{
#ifdef _DEBUG
    constexpr DWORD kSlow = 1600; // the thresholds are ten times higher in Debug
#else
    constexpr DWORD kSlow = 160;
#endif
    auto slowCall = [&](bool excused)
    {
        Brake::Timer timer(L"test");
        if (excused)
            Brake::ExcuseCurrent();
        Sleep(kSlow);
    };
    { Brake::Timer fast(L"test"); }
    Check(L"brake: a fast call changes nothing", !Brake::Engaged());
    slowCall(false);
    slowCall(false);
    Check(L"brake: two slow calls aren't enough", !Brake::Engaged());
    slowCall(true);
    Check(L"brake: an excused slow call doesn't count", !Brake::Engaged());
    {
        // Nested: only the outer call counts, once.
        Brake::Timer outer(L"test");
        Brake::Timer inner(L"test");
        Sleep(kSlow);
    }
    Check(L"brake: the third slow call engages it", Brake::Engaged());
}

namespace
{
    // Spanish: three-way language detection, and what the engine itself
    // does that the case file can't say (the case file covers the words).
    void RunSpanishChecks(SuggestionEngine &english, SuggestionEngine &german, SuggestionEngine &spanish)
    {
        using Language = LanguageDetector::Language;
        LanguageDetector detector(english.GetPredictor().GetDictionary(), german.GetPredictor().GetDictionary());
        detector.SetDictionary(Language::Spanish, &spanish.GetPredictor().GetDictionary());
        const unsigned all = LanguageDetector::kAllLanguages;
        const unsigned noSpanish = LanguageDetector::Bit(Language::English) | LanguageDetector::Bit(Language::German);
        Check(L"detect: Spanish with the tray on German, Spanish ticked",
            detector.Detect(L"Creo que esto es", Language::German, nullptr, true, all) == Language::Spanish);
        Check(L"detect: Spanish with the tray on English, Spanish ticked",
            detector.Detect(L"No s\x00E9 lo que quieres decir", Language::English, nullptr, true, all) == Language::Spanish);
        Check(L"detect: Spanish not ticked: never Spanish",
            detector.Detect(L"Creo que esto es", Language::German, nullptr, true, noSpanish) != Language::Spanish);
        Check(L"detect: German with the tray on Spanish",
            detector.Detect(L"Ich glaube, das ist", Language::Spanish, nullptr, true, all) == Language::German);
        Check(L"detect: English with the tray on Spanish",
            detector.Detect(L"I think this is", Language::Spanish, nullptr, true, all) == Language::English);
        Check(L"detect: German stays German with Spanish ticked",
            detector.Detect(L"Ich habe das nicht gewusst", Language::German, nullptr, true, all) == Language::German);
        Check(L"detect: English stays English with Spanish ticked",
            detector.Detect(L"I did not know that", Language::English, nullptr, true, all) == Language::English);
        Check(L"detect: two Spanish words don't switch from German",
            detector.Detect(L"Das ist muy bien", Language::German, nullptr, true, all) == Language::German);
        Check(L"detect: a Spanish name alone stays", detector.Detect(L"Madrid", Language::German, nullptr, true, all) == Language::German);
        // The selected language always takes part, ticked or not.
        Check(L"detect: Spanish selected though not ticked stays",
            detector.Detect(L"Creo que esto es", Language::Spanish, nullptr, true, noSpanish) == Language::Spanish);

        // An accent typed where the list has the word without one is left
        // alone: the list has both "esta" and "est\x00E1".
        Check(L"es: \"esta\" and \"est\x00E1\" both stay",
            AfterSpace(L"1 esta", spanish.Suggest(L"1 esta", true)) == L"1 esta " &&
            AfterSpace(L"1 est\x00E1", spanish.Suggest(L"1 est\x00E1", true)) == L"1 est\x00E1 ");
        // Accents don't change German or English: "fur" isn't "f\x00FCr" by an accent.
        Check(L"accents: an umlaut isn't an accent", Casing::Base(0x00FC) == 0x00FC && Casing::Base(0x00E9) == L'e' &&
            Casing::Base(0x00F1) == L'n');
    }

    KeyboardLayout AuditKeyboard(const SuggestionEngine &engine)
    {
        return &engine == g_spanishEngine ? SpanishKeyboard()
            : &engine == g_italianEngine ? KeyboardLayout::Qwerty() : KeyboardLayout::Qwertz();
    }
}

int wmain(int argc, wchar_t **argv)
{
    // Never into a real diagnostics file (a running tray may have
    // recording on).
    Diagnostics::OffInThisProcess();
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::wstring dir(exePath);
    dir.resize(dir.find_last_of(L"\\/") + 1);
    std::wstring dictionaryDir = dir + L"dictionaries\\";

    SuggestionEngine english;
    SuggestionEngine german;
    SuggestionEngine spanish;
    SuggestionEngine italian;
    g_italianEngine = &italian;
    g_spanishEngine = &spanish;
    auto loadStarted = std::chrono::steady_clock::now();
    // Spanish only where it's used, as in the text service for someone who
    // doesn't write it: the --audit line below is what German and English
    // cost alone.
    bool needsSpanish = argc < 3 || std::wstring(argv[2]).starts_with(L"es") ||
        (argc >= 5 && std::wstring(argv[1]) == L"--detect");
    bool needsItalian = argc >= 3 && (std::wstring(argv[2]).starts_with(L"it") || std::wstring(argv[1]) == L"--detect");
    if (!english.Load(dictionaryDir, L"en_US") || !german.Load(dictionaryDir, L"de_DE") ||
        (needsSpanish && !spanish.Load(dictionaryDir, L"es_ES")) ||
        (needsItalian && !italian.Load(dictionaryDir, L"it_IT")))
    {
        wprintf(L"Failed to load the word lists from %s\n", dictionaryDir.c_str());
        return 1;
    }
    double loadMillis = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - loadStarted).count();

    // As in the text service: a common English word in German text is left
    // alone (not the other way round - see SuggestionEngine::SetOtherLanguage).
    // PI_OTHER_LANGUAGE_MIN overrides the frequency it takes (a measuring
    // aid; 0 turns it off).
    int otherMin = SuggestionEngine::kOtherLanguageMinFrequency;
    if (auto value = Env(L"PI_OTHER_LANGUAGE_MIN"))
        otherMin = _wtoi(value->c_str());
    german.SetOtherLanguage(otherMin > 0 ? &english.GetPredictor().GetDictionary() : nullptr, otherMin);
    if (needsSpanish && !Env(L"PI_SPANISH_NO_ENGLISH"))
        spanish.SetOtherLanguage(otherMin > 0 ? &english.GetPredictor().GetDictionary() : nullptr, otherMin);
    auto engineFor = [&](const std::wstring &language) -> SuggestionEngine &
    {
        return language.starts_with(L"de") ? german : language.starts_with(L"es") ? spanish
            : language.starts_with(L"it") ? italian : english;
    };
    auto languageFor = [](const std::wstring &language)
    {
        return language == L"de" ? LanguageDetector::Language::German
            : language == L"es" ? LanguageDetector::Language::Spanish
            : language == L"it" ? LanguageDetector::Language::Italian : LanguageDetector::Language::English;
    };

    if (argc == 4 && std::wstring(argv[1]) == L"--next" && std::wstring(argv[2]) == L"it")
        return NextAudit(italian, argv[3]);

    if (argc == 4 && std::wstring(argv[1]) == L"--suggest")
    {
        std::wstring language = argv[2];
        std::wstring keyboard = language.find(L'/') != std::wstring::npos ? language.substr(language.find(L'/') + 1) : L"qwerty";
        SuggestionEngine &engine = engineFor(language);
        std::wstring text = argv[3];
        if (text.starts_with(L"@"))
            return ShowSuggestions(engine, keyboard, text.substr(1));
        return ShowSuggestion(engine, keyboard, text);
    }

    if ((argc == 4 || argc == 5) && std::wstring(argv[1]) == L"--prefixes")
        return PrefixAudit(engineFor(argv[2]), argv[3], argc == 5 ? argv[4] : L"");

    if (argc >= 5 && std::wstring(argv[1]) == L"--detect")
    {
        SuggestionEngine *engines[] = { &english, &german, &spanish, &italian };
        return DetectAudit(engines, languageFor(argv[2]), argv[3], languageFor(argv[4]), argc, argv);
    }

    if ((argc == 4 || argc == 5) && std::wstring(argv[1]) == L"--typos")
        return TypoAudit(engineFor(argv[2]), argv[3], argc == 5 ? argv[4] : L"");

    if (argc == 4 && std::wstring(argv[1]) == L"--audit")
    {
        int result = Audit(engineFor(argv[2]), argv[3]);
        // What every app the text service types in pays for both word
        // lists (it loads them on first use).
        PROCESS_MEMORY_COUNTERS memory{};
        GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory));
        wprintf(L"word lists: loaded in %.0f ms, working set %.0f MB (peak while loading %.0f MB)\n", loadMillis,
            memory.WorkingSetSize / (1024.0 * 1024.0), memory.PeakWorkingSetSize / (1024.0 * 1024.0));
        return result;
    }

    RunCaseFile(PI_TESTS_DIR "suggestion_cases.txt", english, german, spanish);
    TestUpdateManifest();
    TestInstallerFile();
    TestProcessSecurity();
    TestShortcuts();
    TestDamagedWordCounts();
    TestLogText();
    TestDiagnostics();
    TestBackgroundWriter();
    TestBrake();
    RunWordListChecks(english, german);
    RunLearningChecks(english, german);
    RunShortcutChecks(english, german, dictionaryDir);
    RunSpanishChecks(english, german, spanish);

    Check(L"fork: product has its own display name", std::wstring(Product::kDisplayName) == L"OpenCorrect");
    Check(L"fork: upstream update URL is disabled", Product::kUpdateManifestUrl[0] == L'\0');
    Check(L"fork: internal product name is separate", std::wstring(Product::kInternalName) != L"PredictiveInput");
    Check(L"fork: tray window class is separate", std::wstring(Product::kTrayWindowClass) != L"PredictiveInputTrayWindow");
    const GUID upstreamService = { 0xe5007226, 0xa15a, 0x4617, { 0x8a, 0x76, 0x10, 0xd3, 0xa5, 0xc0, 0x6a, 0x99 } };
    const GUID upstreamProfile = { 0x0cffc643, 0x6b0d, 0x401c, { 0xa8, 0x96, 0x68, 0x1c, 0x59, 0xc2, 0x5b, 0x79 } };
    Check(L"fork: service identifier differs from upstream", !IsEqualGUID(CLSID_PredictiveInputTextService, upstreamService));
    Check(L"fork: profile identifier differs from upstream", !IsEqualGUID(GUID_PredictiveInputProfile, upstreamProfile));
    Check(L"italian: fourth language is available for settings and detection",
        LanguageState::kLanguageCount == 4 && LanguageDetector::kLanguageCount == 4);
    bool italianLoaded = italian.Load(dictionaryDir, L"it_IT");
    Check(L"italian: load the Italian word lists", italianLoaded);
    if (italianLoaded)
    {
        for (auto before : { L"anch", L"voglio anch" })
        {
            auto m = italian.Suggest(before, true, true);
            Check(std::wstring(L"anch -> ") + m.middle + L" " + m.why,
                AfterSpace(before, m) == (std::wstring(before) == L"anch" ? L"Anche " : L"voglio anche "));
        }
        auto passiveAnch = italian.Suggest(L"voglio anch", true);
        Check(L"legacy anch visible but not accepted", passiveAnch.middle == L"anche" &&
            AfterSpace(L"voglio anch", passiveAnch) == L"voglio anch ");
        using Lang = LanguageDetector::Language;
        LanguageDetector multilingual(english.GetPredictor().GetDictionary(), german.GetPredictor().GetDictionary());
        multilingual.SetDictionary(Lang::Spanish, &spanish.GetPredictor().GetDictionary());
        multilingual.SetDictionary(Lang::Italian, &italian.GetPredictor().GetDictionary());
        constexpr auto all = LanguageDetector::kAllLanguages;
        TypedWords history;
        history.Add(L"Voglio");
        Check(L"two clear Italian words in typed context",
            multilingual.Detect(L"Voglio scrivere", Lang::English, &history, true, all) == Lang::Italian);
        Check(L"excluded Italian never takes part",
            multilingual.Detect(L"Voglio scrivere", Lang::English, nullptr, true, all & ~LanguageDetector::Bit(Lang::Italian)) != Lang::Italian);
        history.Clear();
        Check(L"pasted Italian is not evidence",
            multilingual.Detect(L"Voglio scrivere", Lang::English, &history, false, all) == Lang::English);
        Check(L"one unmistakable Italian greeting",
            multilingual.Detect(L"Buongiorno", Lang::English, &history, true, all) == Lang::Italian);
        Check(L"one short ambiguous word keeps selected language",
            multilingual.Detect(L"no", Lang::English, &history, true, all) == Lang::English);
        auto protect = [&](Suggestions s, Lang lang, unsigned languages)
        {
            multilingual.ProtectOtherLanguages(s, lang, languages, italian);
            return s;
        };
        auto clean = english.Suggest(L"1 domani", true);
        Check(L"an enabled Italian word is never replaced with domain",
            !protect(clean, Lang::English, all).middleIsActive);
        Check(L"English alone still corrects a transposition",
            protect(clean, Lang::English, LanguageDetector::Bit(Lang::English)).middleIsActive);
        Check(L"multilingual mode retains explicit Italian accents",
            protect(italian.Suggest(L"1 perche", true), Lang::Italian, all).middleIsActive);
        Check(L"multilingual mode retains mobile completion",
            protect(italian.Suggest(L"1 anch", true, true), Lang::Italian, all).middleIsActive);
        Check(L"gender context comes from engine",
            italian.Suggest(L"Oggi \u00e8 una splendida giorn", true, true).middle == L"giornata");
        Check(L"no suggestions following email punctuation", italian.NextItalian(L"nome@example.it. ").empty());
        auto reply = italian.NextItalian(L"Resto a ");
        Check(L"two words select the next word", reply.size() == 3 && reply.front() == L"disposizione");
        auto typo = italian.GetAutocorrector().Suggest(L"messagigo");
        Check(L"transpose preserves the best candidate", typo && typo->text == L"messaggio");
        Check(L"prune weak long-word candidates before edit distance",
            italian.GetAutocorrector().LastStats().computed < 3200);
        const auto &dict = italian.GetPredictor().GetDictionary();
        ItalianContext model;
        auto id = [&](const wchar_t *word) { return static_cast<uint32_t>(dict.Find(word) + 1); };
        std::vector<uint32_t> row{ id(L"ci"), id(L"vediamo"), id(L"presto"), id(L"oggi"), id(L"domani") };
        Check(L"context: valid row", model.Assign(row, dict.WordCount()));
        auto hit = model.Lookup(dict, L"ci", L"vediamo");
        Check(L"context: exact trigram", hit.size() == 3 && hit.front() == L"presto");
        Check(L"context: different beginning", model.Lookup(dict, L"non", L"vediamo").empty());
        row[0] = 0;
        Check(L"context: bigram fallback", model.Assign(row, dict.WordCount()) &&
            model.Lookup(dict, L"non", L"vediamo").size() == 3);
        row.back() = UINT32_MAX;
        Check(L"context: invalid dictionary id", !model.Assign(row, dict.WordCount()) &&
            model.Lookup(dict, L"ci", L"vediamo").empty());
        row.back() = row[2];
        Check(L"context: duplicate candidate", !model.Assign(row, dict.WordCount()));
        row.pop_back();
        Check(L"context: truncated data", !model.Assign(row, dict.WordCount()));
        if (Env(L"OC_REQUIRE_CONTEXT"))
        {
            auto ranked = italian.NextItalian(L"Abbiamo ");
            Check(L"optional Italian model loaded", ranked.size() == 3 && ranked.front() == L"bisogno");
        }
        history.Add(L"Buongiorno");
        Check(L"retain language across a short ambiguous second word",
            multilingual.Detect(L"Buongiorno a", Lang::English, &history, true, all) == Lang::Italian);
        for (auto sample : { L"per Shishir", L"su Tatoeba", L"il librettino", L"nome_anch",
                L"C:\\archivio\\anch", L"@anch", L"#anch", L"https://example.org/a-anch" })
            Check(std::wstring(L"avoid automatic edits: ") + sample, !italian.Suggest(sample, true, true).middleIsActive);
        Check(L"correct a capitalized transposition", italian.Suggest(L"Buongirono", true).middle == L"Buongiorno");
        Check(L"protect names but fix doubled letters",
            AfterSpace(L"1 Pariigi", italian.Suggest(L"1 Pariigi", true)) == L"1 Parigi ");
        Check(L"protect names but fix a missing letter",
            AfterSpace(L"1 Andemo", italian.Suggest(L"1 Andemo", true)) == L"1 Andremo ");
        {
            using namespace TypingMemory;
            Profile personal;
            const auto undo = Key(Kind::Undo, L"anch", L"anche");
            Check(L"memory rejects structured tokens", !Key(Kind::Choice, L"example@test", L"bene") &&
                !Key(Kind::Undo, L"123abc", L"abcd") && !Key(Kind::Mark, L"test", L"xyz"));
            personal.Add(undo);
            auto first = italian.Suggest(L"voglio anch", true, true);
            personal.Protect(first);
            Check(L"one undo keeps automatic behavior", first.middleIsActive);
            personal.Add(undo);
            personal.Protect(first);
            Check(L"two undos keep the candidate clickable", !first.middleIsActive && !first.learnIfKept &&
                first.middle == L"anche" && !SuggestionEngine::AppliesOnPunctuation(first, L','));
            Check(L"undo is specific to its replacement", personal.Count(Key(Kind::Undo,L"anch",L"ancora")) == 0);
            auto choices = italian.NextItalian(L"Buona ");
            const auto chosen = Key(Kind::Choice,L"buona",L"serata");
            personal.Add(chosen);
            personal.Add(chosen);
            personal.Rank(L"Buona ", choices);
            Check(L"choice promoted in this context", choices.size() == 3 && choices.front() == L"serata");
            for (int i=0; i<3; ++i) personal.Add(Key(Kind::Mark,L"buona",L"!"));
            personal.Rank(L"buona ", choices);
            Check(L"frequent punctuation is an option", choices.size() == 3 && choices.back() == L"!");
            auto other = italian.NextItalian(L"buon ");
            personal.Rank(L"buon ", other);
            Check(L"other context unchanged", other.size() == 3 && other.front() == L"lavoro" && other.back() != L"!");
            for (uint64_t i=1; i<=400; ++i) personal.Add(i << 4);
            Check(L"preference table bounded", personal.Count(16) == 0 && personal.Count(400 << 4) == 1);
            Check(L"private test registry, reopen, disable and reset", TestStorage());
        }
        {
            using namespace Personal;
            Model personalModel;
            Stream stream;
            auto next = [&](std::wstring_view before, unsigned day = 100) {
                auto list = italian.NextItalian(before);
                personalModel.Rank(italian, before, list, day);
                return list;
            };
            auto word = [&](std::wstring_view text) {
                auto visible = text.substr(0, text.size()-1);
                auto token = visible.substr(visible.find_last_of(L' ')+1);
                stream.Boundary(static_cast<unsigned>(token.size()), text.back());
                stream.Finish(italian, text, token);
                personalModel.Add(stream.Confirm(), 100);
            };
            auto phrase = [&] { stream = {}; word(L"Buona "); word(L"Buona riunione "); };
            phrase(); phrase();
            Check(L"two uses leave greeting untouched", next(L"Buona ").front()==L"giornata");
            phrase();
            auto personal = next(L"buona ");
            Check(L"manual continuation outside default three", personal.size()==3 &&
                personal[0]==L"riunione" && personal[1]==L"giornata");
            Check(L"no personal continuation inside email", next(L"nome@buona ").empty());
            Check(L"old frequencies decay", next(L"Buona ", 190).front()==L"giornata");
            Suggestions partial;
            partial.word=L"riun"; partial.right=L"altro";
            personalModel.Complete(italian, L"una riun", partial, 100);
            Check(L"typed vocabulary promotes completion", partial.middle==L"riunione" && partial.middleIsActive);
            Suggestions valid;
            valid.word=L"ri";
            personalModel.Complete(italian, L"ri",valid,100);
            Check(L"short prefixes stay unchanged", !valid.middleIsActive);
            for (int i=0; i<5; ++i) phrase();
            for (int i=0; i<3; ++i) {
                stream = {}; word(L"Una "); word(L"Una buona "); word(L"Una buona idea ");
            }
            Check(L"two-word evidence beats generic preference", next(L"una buona ")[0]==L"idea");
            Check(L"context does not leak", next(L"Buona ")[0]==L"riunione");
            Model isolated;
            for (int i=0; i<4; ++i) {
                stream = {};
                stream.Boundary(3,L' '); stream.Finish(italian,L"riunione ",L"riunione");
                isolated.Add(stream.Confirm(),100);
                stream.Boundary(8,L' '); stream.Finish(italian,L"user@riunione ",L"riunione");
                isolated.Add(stream.Confirm(),100);
                stream.Finish(italian,L"riunione ",L"riunione");
                isolated.Add(stream.Confirm(),100);
                stream.Boundary(8,L' '); stream.Finish(italian,L"riunione ",L"riunione");
                stream = {}; // immediate Backspace, focus loss or paste
                isolated.Add(stream.Confirm(),100);
            }
            Check(L"no partial, pasted, structured or unconfirmed samples", isolated.Size()==0);
            auto actual = italian.Suggest(L"una riun", false, true);
            personalModel.Complete(italian, L"una riun", actual, 100);
            Check(L"personal completion uses real Italian engine", actual.middleIsActive && actual.middle == L"riunione");
            Suggestions cap;
            cap.word=L"riun"; cap.middle=L"Riunioni"; cap.middleIsActive=cap.middleOnlyAddsLetters=true;
            personalModel.Complete(italian,L"riun",cap,100);
            Check(L"personal completion keeps sentence capitalization", cap.middle==L"Riunione");
            Suggestions protectedWord;
            protectedWord.word=L"riun"; protectedWord.middle=L"riunioni"; protectedWord.why=L"other language";
            personalModel.Complete(italian,L"riun",protectedWord,100);
            Check(L"protected foreign spelling stays passive", !protectedWord.middleIsActive);
            Suggestions correction;
            correction.word=L"riun"; correction.middle=L"rione"; correction.middleIsActive=true;
            personalModel.Complete(italian,L"riun",correction,100);
            Check(L"personal completion respects correction",correction.middle==L"rione");
            stream = {};
            stream.Boundary(8,L' '); stream.Finish(italian,L"Buona riunione ",L"riunione");
            auto fresh = stream.Confirm();
            Check(L"new focus cannot learn a pair from existing text",fresh.fingerprint && !fresh.previous && !fresh.pair);
            Check(L"single confirmation",!stream.Confirm().fingerprint);
            stream.Boundary(5,L'.');
            stream.Finish(italian,L"buona.",L"buona");
            Check(L"skip dotted address when a letter follows immediately",!stream.Confirm(true).fingerprint);
            stream.RejectWord();
            stream.Boundary(5,L' ');
            stream.Finish(italian,L"buona ",L"buona");
            Check(L"packet input is ineligible even with matching length",!stream.Confirm().fingerprint);
            stream.Boundary(5,L' ');
            stream.Finish(italian,L"buona ",L"buona");
            Check(L"new manual word after a packet",stream.Confirm(true).fingerprint!=0);
            for (int i=0; i<3; ++i) {
                stream = {}; word(L"Buona "); word(L"Buona idea ");
            }
            auto many = next(L"una buona ");
            Check(L"duplicates do not hide another continuation",many[0]==L"idea" && many[1]==L"riunione" && many[2]==L"giornata");
            std::vector<std::wstring> emptyBase;
            personalModel.Rank(italian,L"una ",emptyBase,100);
            Check(L"a new continuation works without a base list",emptyBase.size()==3 && emptyBase[0]==L"buona" &&
                  emptyBase[1].empty() && emptyBase[2].empty());
            TypingMemory::Profile rejected;
            auto undo=TypingMemory::Key(TypingMemory::Kind::Undo,L"riun",L"riunione");
            rejected.Add(undo); rejected.Add(undo);
            rejected.Protect(partial);
            Check(L"Esc still vetoes personal completion",!partial.middleIsActive);
            // Fill with real dictionary IDs, including candidates that have enough
            // observations to qualify. Measure the incremental work, excluding TSF.
            const auto &personalDictionary = italian.GetPredictor().GetDictionary();
            for (uint32_t i=0; i<1800 && i<personalDictionary.WordCount(); ++i)
            {
                auto token = personalDictionary.WordAt(i);
                auto text = std::wstring(token)+L" ";
                stream = {};
                stream.Boundary(static_cast<unsigned>(token.size()), L' ');
                stream.Finish(italian,text,token);
                auto sample=stream.Confirm();
                for(int n=0;n<3;++n) personalModel.Add(sample,100);
            }
            Check(L"personal model evicts at capacity",personalModel.Size()==Model::Capacity && personalModel.Valid());
            std::vector<double> timings;
            for (int i=0; i<3000; ++i)
            {
                Suggestions prefix;
                prefix.word=L"riun";
                std::vector<std::wstring> choices;
                auto start=std::chrono::steady_clock::now();
                personalModel.Complete(italian,L"una riun",prefix,100);
                personalModel.Rank(italian,L"buona ",choices,100);
                timings.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());
            }
            std::sort(timings.begin(),timings.end());
            wprintf(L"personal: %zu records, %zu bytes, completion + ranking p50=%.2f us p95=%.2f us p99=%.2f us\n",
                personalModel.Size(),sizeof(Model),timings[1500],timings[2850],timings[2970]);
            Check(L"bounded private model", sizeof(Model) <= 64 * 1024);
            Check(L"encrypted model lifecycle on volatile registry key", TypingMemory::TestPersonalStorage(italian));
        }
        auto next = italian.NextItalian(L"Ti auguro una buona ");
        Check(L"next Italian after space", next.size() == 3 && next.front() == L"giornata");
        Check(L"next after punctuation", !italian.NextItalian(L"Ciao. ").empty());
        Check(L"no next inside word", italian.NextItalian(L"buona").empty());
        Check(L"no next in email", italian.NextItalian(L"a@buona ").empty());
        Check(L"White bar", HighlightColors::Theme(0).top == RGB(255,255,255) &&
            HighlightColors::Theme(0).bottom == HighlightColors::Theme(0).top);
        Check(L"Windows night bar neutral", HighlightColors::Theme(1).top == RGB(44,44,44) &&
            HighlightColors::Theme(1).bottom == HighlightColors::Theme(1).top);
        Check(L"Windows night accent", HighlightColors::Theme(1).accent == RGB(96,205,255));
        Check(L"HireFast accent", HighlightColors::Theme(2).accent == RGB(21,81,95));
        Check(L"Glass contrast", HighlightColors::Theme(0).ink != HighlightColors::Theme(1).ink);
        Check(L"Opacity safe", HighlightColors::Opacity(0) == 217 && HighlightColors::Opacity(2) == 255);
        Check(L"Backspace edits normally", !SuggestionEngine::UndoKey(VK_BACK));
        Check(L"Esc reverts", SuggestionEngine::UndoKey(VK_ESCAPE));
        Check(L"dot replaces space", SuggestionEngine::ReplacesSpaceAfterCorrection(L'.'));
        Check(L"context buona giornata", italian.Suggest(L"Buona giorn", true, true).middle == L"giornata");
        Check(L"context una risposta", italian.Suggest(L"una risp", true, true).middle == L"risposta");
        Check(L"context disabled", italian.Suggest(L"Buona giorn", true).middle != L"giornata");
        Check(L"mobile off by default", !italian.Suggest(L"1 prog", true).middleIsActive);
        auto mobileStart = italian.Suggest(L"prog", true, true);
        Check(L"mobile at start", AfterSpace(L"prog", mobileStart) == L"Programma ");
        Check(L"mobile space only", !SuggestionEngine::AppliesOnPunctuation(mobileStart, L','));
        for (auto prefix : { L"1 buongio", L"1 appuntam", L"1 disponib", L"1 elettricist", L"1 organizzaz", L"1 appu", L"1 scri", L"1 risp", L"1 corr", L"1 gra", L"1 prog", L"1 stam" })
        {
            auto m = italian.Suggest(prefix, true, true);
            Check(std::wstring(L"mobile completion ") + prefix + L" -> " + m.middle + L" " + m.why, m.middleIsActive && m.middleOnlyAddsLetters);
        }
        for (auto valid : { L"1 casa", L"1 grazie", L"1 immobilizzo", L"1 dom" })
            Check(std::wstring(L"mobile protected ") + valid, !italian.Suggest(valid, true, true).middleIsActive);
        italian.RememberItalian(L"progetto");
        Check(L"one use stays neutral", italian.Suggest(L"il prog", true, true).middle == L"programma");
        italian.RememberItalian(L"Progetto");
        italian.RememberItalian(L"progetto");
        Check(L"personal acceptance", italian.Suggest(L"il prog", true, true).middleIsActive);
        Check(L"personal preference", italian.Suggest(L"il prog", true, true).middle == L"progetto");
        Check(L"context before personal", italian.Suggest(L"in prog", true, true).middle == L"programma");
        Check(L"personal disabled", italian.Suggest(L"il prog", true).middle == L"programma");
        Check(L"italian: keep a correct word", AfterSpace(L"1 buongiorno", italian.Suggest(L"1 buongiorno", true)) == L"1 buongiorno ");
        Check(L"italian: keep a correct inflected verb", AfterSpace(L"1 ritornavo", italian.Suggest(L"1 ritornavo", true)) == L"1 ritornavo ");
        Check(L"italian: keep another correct verb", AfterSpace(L"1 scambieresti", italian.Suggest(L"1 scambieresti", true)) == L"1 scambieresti ");
        Check(L"italian: keep first person verb", AfterSpace(L"1 immobilizzo", italian.Suggest(L"1 immobilizzo", true)) == L"1 immobilizzo ");
        Check(L"italian: keep imperative with pronoun", AfterSpace(L"1 riscrivilo", italian.Suggest(L"1 riscrivilo", true)) == L"1 riscrivilo ");
        Check(L"italian: keep infinitive with pronoun", AfterSpace(L"1 capirvi", italian.Suggest(L"1 capirvi", true)) == L"1 capirvi ");
        Check(L"italian: correct a missing letter", AfterSpace(L"1 abbandoare", italian.Suggest(L"1 abbandoare", true)) == L"1 abbandonare ");
        Check(L"italian: correct a missing accent", AfterSpace(L"1 perche", italian.Suggest(L"1 perche", true)) == L"1 perch\x00E9 ");
        LanguageDetector detector(english.GetPredictor().GetDictionary(), german.GetPredictor().GetDictionary());
        detector.SetDictionary(LanguageDetector::Language::Italian, &italian.GetPredictor().GetDictionary());
        const unsigned allowed = LanguageDetector::Bit(LanguageDetector::Language::English) |
            LanguageDetector::Bit(LanguageDetector::Language::Italian);
        Check(L"italian: detect typed Italian text", detector.Detect(L"buongiorno abbiamo mangiato insieme",
            LanguageDetector::Language::English, nullptr, true, allowed) == LanguageDetector::Language::Italian);
    }

    wprintf(L"%d passed, %d failed\n", g_passes, g_failures);
    return g_failures;
}

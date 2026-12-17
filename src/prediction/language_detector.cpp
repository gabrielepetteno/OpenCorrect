#include "casing.h"
#include "language_detector.h"
#include "suggestion_engine.h"

#include <algorithm>
#include <cmath>
#include <cwctype>
#include <string>

namespace
{
    std::wstring Normalized(std::wstring_view word)
    {
        std::wstring lower(word);
        for (wchar_t &c : lower)
            c = (c == 0x2018 || c == 0x2019) ? L'\'' : static_cast<wchar_t>(Casing::Lower(c));
        return lower;
    }
}

void TypedWords::Add(std::wstring_view word)
{
    // Without the space or mark after it, nor anything else around it.
    while (!word.empty() && !std::iswalnum(word.back()))
        word.remove_suffix(1);
    while (!word.empty() && !std::iswalnum(word.front()))
        word.remove_prefix(1);
    if (word.empty())
        return;
    _words.push_back(Normalized(word));
    if (_words.size() > kCapacity)
        _words.pop_front();
}

bool TypedWords::Contains(std::wstring_view lowerWord) const
{
    return std::find(_words.begin(), _words.end(), lowerWord) != _words.end();
}

size_t TypedWords::FindBefore(std::wstring_view lowerWord, size_t before, size_t window) const
{
    size_t end = (std::min)(before, _words.size());
    for (size_t i = end; i > 0 && end - i < window; --i)
    {
        if (_words[i - 1] == lowerWord)
            return i - 1;
    }
    return std::wstring::npos;
}

LanguageDetector::LanguageDetector(const Dictionary &english, const Dictionary &german)
{
    _lists[static_cast<int>(Language::English)] = &english;
    _lists[static_cast<int>(Language::German)] = &german;
}

void LanguageDetector::SetDictionary(Language language, const Dictionary *dictionary)
{
    _lists[static_cast<int>(language)] = dictionary;
}

float LanguageDetector::PairEvidence(Language a, Language b, std::wstring_view lowerWord) const
{
    const Dictionary *listA = _lists[static_cast<int>(a)];
    const Dictionary *listB = _lists[static_cast<int>(b)];
    if (listA == nullptr || listB == nullptr)
        return 0.0f;
    int countA = listA->FrequencyOf(lowerWord);
    int countB = listB->FrequencyOf(lowerWord);
    if (countA == 0 && countB == 0)
        return 0.0f; // a name, a typo, a word neither list has: no evidence
    // How common the word is in each list, relative to the list's size;
    // +1 so a word only one list has gets a large but finite ratio.
    double shareA = (countA + 1.0) / static_cast<double>((std::max<int64_t>)(1, listA->TotalFrequency()));
    double shareB = (countB + 1.0) / static_cast<double>((std::max<int64_t>)(1, listB->TotalFrequency()));
    float evidence = static_cast<float>(std::log(shareA / shareB));
    return std::clamp(evidence, -settings.maxWordEvidence, settings.maxWordEvidence);
}

// Recognition and permission to replace are separate decisions. Keep
// a plausible foreign word clickable even when the sentence is ambiguous.
void LanguageDetector::ProtectOtherLanguages(Suggestions &s, Language detected, unsigned allowed,
    const SuggestionEngine &italian) const
{
    if (!s.middleIsActive || s.word.empty() || !(allowed & Bit(Language::Italian)) ||
        !(allowed & ~Bit(detected)) || !s.why || std::wstring_view(s.why) == L"shortcut")
        return;
    auto word = Normalized(s.word);
    if (detected == Language::Italian && std::wstring_view(s.why) == L"contraction") return;
    for (int i = 0; i < kLanguageCount; ++i)
    {
        auto other = static_cast<Language>(i);
        if (other == detected || !(allowed & Bit(other)) || !_lists[i]) continue;
        if (!_lists[i]->Contains(word) && !(other == Language::Italian && italian.IsItalianForm(word)))
            continue;
        // Don't suppress a likely completion in the current language
        // just because a subtitle list also includes the same fragment.
        if (PairEvidence(detected, other, word) > 0.0f) continue;
        s.middleIsActive = false;
        s.learnIfKept = false;
        s.why = L"protected multilingual word";
        return;
    }
}

float LanguageDetector::WordEvidence(std::wstring_view lowerWord) const
{
    return PairEvidence(Language::German, Language::English, lowerWord);
}

std::vector<LanguageDetector::CountedWord> LanguageDetector::CountedWords(std::wstring_view text,
    const TypedWords *typed, bool lastWordTyped) const
{
    // How far back in what was typed a word may be found (a word typed and
    // then corrected is in there twice), and how many words of the text in
    // a row may be missing from it before the typed stretch ends.
    constexpr size_t kTypedWindow = 4;
    constexpr int kMaxMisses = 1;
    std::vector<CountedWord> counted;
    size_t typedPosition = typed != nullptr ? typed->Size() : 0;
    int misses = 0;
    float weight = 1.0f;
    size_t end = text.size();
    // The word being typed, right at the caret, if there is one.
    bool atCaret = end > 0 && std::iswalnum(text[end - 1]);
    while (static_cast<int>(counted.size()) < settings.contextWords && end > 0)
    {
        // Skip to the end of the previous word, noting a sentence end on
        // the way.
        while (end > 0 && !std::iswalnum(text[end - 1]))
        {
            wchar_t c = text[end - 1];
            if (c == L'.' || c == L'!' || c == L'?' || c == L'\n' || c == L'\r')
                weight = settings.earlierSentenceWeight;
            --end;
        }
        if (end == 0)
            break;
        size_t start = FindWordStart(text.substr(0, end));
        std::wstring word(text.substr(start, end - start));
        end = start;

        bool hasDigit = false;
        for (wchar_t &c : word)
        {
            hasDigit = hasDigit || std::iswdigit(c);
            c = (c == 0x2018 || c == 0x2019) ? L'\'' : static_cast<wchar_t>(Casing::Lower(c));
        }
        bool current = atCaret;
        atCaret = false;
        if (hasDigit)
            continue;
        // Not typed - pasted, or in the field before: no evidence, and it
        // doesn't take a place among the words counted either.
        if (typed != nullptr)
        {
            if (current)
            {
                if (!lastWordTyped)
                    continue;
            }
            else
            {
                size_t found = typed->FindBefore(word, typedPosition, kTypedWindow);
                if (found == std::wstring::npos)
                {
                    if (++misses > kMaxMisses)
                        break;
                    continue;
                }
                typedPosition = found;
                misses = 0;
            }
        }
        counted.push_back({ std::move(word), weight });
    }
    return counted;
}

float LanguageDetector::Evidence(std::wstring_view text, const TypedWords *typed, bool lastWordTyped,
    int *clearEnglish, int *clearGerman) const
{
    float evidence = 0.0f;
    for (const CountedWord &counted : CountedWords(text, typed, lastWordTyped))
    {
        float said = WordEvidence(counted.word);
        if (clearGerman != nullptr && said >= settings.clearWordEvidence)
            ++*clearGerman;
        if (clearEnglish != nullptr && said <= -settings.clearWordEvidence)
            ++*clearEnglish;
        evidence += counted.weight * said;
    }
    return evidence;
}

LanguageDetector::Language LanguageDetector::Detect(std::wstring_view textBeforeCaret, Language selected,
    const TypedWords *typed, bool lastWordTyped, unsigned allowed) const
{
    allowed |= Bit(selected);
    const int base = static_cast<int>(selected);
    unsigned active = 0;
    for (int i = 0; i < kLanguageCount; ++i)
        if ((allowed & (1u << i)) && _lists[i] != nullptr)
            active |= 1u << i;
    if (!(active & Bit(selected)) || active == Bit(selected))
        return selected;

    // A frequency lookup is a binary search. Reuse each lookup across
    // all language pairs instead of searching again for every comparison.
    float totals[kLanguageCount]{};
    int votes[kLanguageCount]{};
    bool strongFirst[kLanguageCount]{};
    auto words = CountedWords(textBeforeCaret, typed, lastWordTyped);
    for (const auto &word : words)
    {
        int counts[kLanguageCount]{};
        double shares[kLanguageCount]{};
        for (int i = 0; i < kLanguageCount; ++i)
        {
            if (!(active & (1u << i))) continue;
            counts[i] = _lists[i]->FrequencyOf(word.word);
            shares[i] = (counts[i] + 1.0) / (std::max<int64_t>)(1, _lists[i]->TotalFrequency());
        }
        for (int i = 0; i < kLanguageCount; ++i)
        {
            if (i == base || !(active & (1u << i))) continue;
            if (counts[i] || counts[base])
                totals[i] += word.weight * std::clamp(static_cast<float>(std::log(shares[i] / shares[base])),
                    -settings.maxWordEvidence, settings.maxWordEvidence);
            if (!counts[i]) continue;
            double runnerUp = 0;
            for (int j = 0; j < kLanguageCount; ++j)
                if (i != j) runnerUp = (std::max)(runnerUp, shares[j]);
            float lead = static_cast<float>(std::log(shares[i] / runnerUp));
            if (lead >= settings.clearWordEvidence) ++votes[i];
            // A strong word at the start still counts when the user types
            // an ambiguous second word, e.g. "Buongiorno a".
            strongFirst[i] |= words.size() <= 2 && word.word.size() >= 3 &&
                counts[i] >= 1000 && lead >= 3.5f;
        }
    }

    Language detected = selected;
    float best = settings.selectedBias;
    for (int i = 0; i < kLanguageCount; ++i)
    {
        if (i == base || !(active & (1u << i))) continue;
        auto language = static_cast<Language>(i);
        int needed = settings.wordsToSwitch;
        if ((selected == Language::Italian || language == Language::Italian) && needed == 3)
            needed = strongFirst[i] ? 1 : 2;
        if (totals[i] > best && votes[i] >= needed)
        {
            best = totals[i];
            detected = language;
        }
    }
    return detected;
}

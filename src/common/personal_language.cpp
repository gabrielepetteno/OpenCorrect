#include "personal_language.h"
#include "../prediction/casing.h"

#include <algorithm>
#include <cwctype>
#include <utility>

namespace Personal
{
    namespace
    {
        constexpr uint32_t learned = 1u << 31;

        std::wstring Lower(std::wstring_view word)
        {
            std::wstring result(word);
            for (auto &c : result) c = Casing::Lower(c);
            return result;
        }

        // Restrict observations to single Italian/Latin words. No addresses,
        // numbers, punctuation, code fragments or whole sentences.
        uint64_t Token(std::wstring_view word)
        {
            if (word.empty() || word.size() > 32) return 0;
            uint64_t h = 14695981039346656037ULL;
            for (auto c : word)
            {
                c = Casing::Lower(c);
                if ((c < L'a' || c > L'z') && std::wstring_view(L"\u00e0\u00e8\u00e9\u00ec\u00f2\u00f9").find(c) == word.npos) return 0;
                h = (h ^ c) * 1099511628211ULL;
            }
            return h;
        }

        uint64_t Pair(uint64_t first, uint64_t last)
        {
            return first && last ? ((first ^ 0xb3944a574df0ce41ULL) * 1099511628211ULL) ^ last : 0;
        }

        // Context is read only from the same bounded TSF snapshot.
        uint64_t Pop(std::wstring_view &text)
        {
            if (!text.ends_with(L' ')) return 0;
            text.remove_suffix(1);
            auto i = text.find_last_of(L" \t\r\n");
            auto id = Token(text.substr(i == text.npos ? 0 : i+1));
            text = i == text.npos ? std::wstring_view{} : text.substr(0,i+1);
            return id;
        }

        std::wstring_view Resolve(const SuggestionEngine &engine, uint32_t id, uint32_t check,
                                  std::wstring_view prefix = {})
        {
            const auto &dict = id & learned ? engine.GetLearnedWords() : engine.GetPredictor().GetDictionary();
            uint32_t index = id & ~learned;
            if (index >= dict.WordCount()) return {};
            auto text = dict.WordAt(index);
            if (!prefix.empty() && (text.size() <= prefix.size() || !text.starts_with(prefix))) return {};
            return static_cast<uint32_t>(Token(text)) == check ? text : std::wstring_view{};
        }

        std::wstring Display(const SuggestionEngine &engine, uint32_t id, std::wstring_view lower)
        {
            const auto &dict = id & learned ? engine.GetLearnedWords() : engine.GetPredictor().GetDictionary();
            return dict.CanonicalCasingOf(std::wstring(lower));
        }
    }

    void Stream::Boundary(unsigned letters, wchar_t separator)
    {
        _letters = std::exchange(_rejected, false) ? 0 : letters;
        _separator = separator;
    }

    void Stream::Finish(const SuggestionEngine &engine, std::wstring_view before, std::wstring_view word)
    {
        const auto letters = std::exchange(_letters, 0u);
        const auto sep = std::exchange(_separator, wchar_t{});
        const auto hash = Token(word);
        if (!hash || word.size() != letters || before.empty() || before.back() != sep ||
            std::wstring_view(L" .,!?;:").find(sep) == before.npos)
        {
            *this = {};
            return;
        }
        before.remove_suffix(1);
        if (!before.ends_with(word)) { *this = {}; return; }
        before.remove_suffix(word.size());
        if (!before.empty() && std::wstring_view(L" \t\r\n").find(before.back()) == before.npos)
        {
            *this = {};
            return;
        }

        const auto lower = Lower(word);
        auto index = engine.GetPredictor().GetDictionary().Find(lower);
        if (index < 0)
        {
            index = engine.GetLearnedWords().Find(lower);
            if (index < 0) { *this = {}; return; }
            index |= learned;
        }
        auto last = Pop(before);
        auto pair = Pair(Pop(before), last);
        _pending = {last == _previous ? last : 0, pair == _pair ? pair : 0,
                    static_cast<uint32_t>(index), static_cast<uint32_t>(hash)};
        _pendingWord = sep == L' ' ? hash : 0;
    }

    Sample Stream::Confirm(bool nextLetter)
    {
        // A dot followed immediately by a letter may be part of a URL.
        if (nextLetter && !_pendingWord && _pending.fingerprint)
        {
            *this = {};
            return {};
        }
        auto result = std::exchange(_pending, Sample{});
        if (result.fingerprint)
        {
            _previous = std::exchange(_pendingWord, uint64_t{});
            _pair = Pair(result.previous, _previous);
        }
        return result;
    }

    unsigned Model::Entry::Weight(unsigned today) const
    {
        unsigned elapsed = today > day ? today-day : 0;
        return hits >> (std::min)(elapsed / 30, 8u);
    }

    bool Model::Valid() const
    {
        if (_version != 1 || _used > Capacity) return false;
        for (size_t i = 0; i < _used; ++i)
            if (!_entries[i].hits || _entries[i].hits > 255 || !_entries[i].fingerprint) return false;
        return true;
    }

    void Model::Observe(uint64_t context, const Sample &sample, unsigned day)
    {
        // Fixed storage. Promote recently reinforced entries, prefer evicting
        // stale or one-off observations before established preferences.
        size_t slot = _used, victim = 0;
        unsigned lowest = 256;
        for (size_t i = 0; i < _used; ++i)
        {
            const auto &e = _entries[i];
            if (e.context == context && e.fingerprint == sample.fingerprint)
            {
                slot = i;
                break;
            }
            if (_used == Capacity && e.Weight(day) < lowest)
            {
                lowest = e.Weight(day);
                victim = i;
            }
        }
        unsigned previous = 0;
        if (slot < _used) previous = _entries[slot].Weight(day);
        else if (_used == Capacity) slot = victim;
        else ++_used;
        if (slot+1 < _used)
            std::move(_entries.begin()+slot+1, _entries.begin()+_used, _entries.begin()+slot);
        _entries[_used-1] = {context, sample.candidate, sample.fingerprint, day, (std::min)(255u, previous+1)};
    }

    void Model::Add(const Sample &sample, unsigned day)
    {
        if (!sample.fingerprint) return;
        Observe(0,sample,day);
        if (sample.previous) Observe(sample.previous,sample,day);
        if (sample.pair) Observe(sample.pair,sample,day);
    }

    void Model::Rank(const SuggestionEngine &engine, std::wstring_view before,
                     std::vector<std::wstring> &choices, unsigned day) const
    {
        const auto last = Pop(before);
        if (!last || !_used) return;
        const auto pair = Pair(Pop(before),last);
        std::array<unsigned,3> scores{};
        std::array<std::wstring,3> top{};
        for (size_t i = _used; i; --i)
        {
            const auto &e = _entries[i-1];
            if (!e.context || (e.context != last && e.context != pair)) continue;
            unsigned weight = e.Weight(day);
            if (weight < 3) continue;
            if (e.context == pair) weight += 256;
            if (weight <= scores.back()) continue;
            auto lower = Resolve(engine,e.candidate,e.fingerprint);
            if (lower.empty()) continue;
            auto word = Display(engine,e.candidate,lower);
            // Keep the strongest context for each spelling.
            size_t pos = std::find(top.begin(), top.end(), word) - top.begin();
            if (pos == top.size()) --pos;
            if (scores[pos] >= weight) continue;
            while (pos && weight > scores[pos-1])
            {
                scores[pos] = scores[pos-1];
                top[pos] = std::move(top[pos-1]);
                --pos;
            }
            scores[pos] = weight;
            top[pos] = std::move(word);
        }
        if (!scores[0]) return;
        std::vector<std::wstring> result;
        auto append = [&](const std::wstring &word) {
            if (result.size() < 3 && !word.empty() &&
                std::find(result.begin(),result.end(),word) == result.end()) result.push_back(word);
        };
        for (auto &word : top) append(word);
        for (auto &word : choices) append(word);
        result.resize(3); // Empty segments are inert when no base list exists.
        choices = std::move(result);
    }

    void Model::Complete(const SuggestionEngine &engine, std::wstring_view before,
                         Suggestions &s, unsigned day) const
    {
        if (!_used || s.word.size()<3 || !Token(s.word) || !before.ends_with(s.word)) return;
        before.remove_suffix(s.word.size());
        if (!before.empty() && !iswspace(before.back())) return;
        auto prefix = Lower(s.word);
        if (engine.GetPredictor().GetDictionary().Contains(prefix) ||
            engine.GetLearnedWords().Contains(prefix) || engine.IsItalianForm(prefix)) return;
        // Never displace a spelling correction, casing rule or shortcut.
        if (s.middleIsActive && !s.middleOnlyAddsLetters) return;
        // A passive middle may be protecting a foreign word or abbreviation.
        if (!s.middleIsActive && !s.middle.empty()) return;
        if (s.word.substr(1) != prefix.substr(1)) return;

        auto last = Pop(before);
        auto pair = Pair(Pop(before), last);
        unsigned best = 2;
        std::wstring choice;
        for (size_t i = _used; i; --i)
        {
            const auto &e = _entries[i-1];
            if (e.context && e.context != last && e.context != pair) continue;
            unsigned weight = e.Weight(day);
            if (weight < 3) continue;
            if (e.context) weight += e.context == pair ? 512 : 256;
            if (weight <= best) continue;
            auto lower = Resolve(engine,e.candidate,e.fingerprint,prefix);
            if (lower.empty()) continue;
            choice = Display(engine,e.candidate,lower);
            best = weight;
        }
        if (choice.empty()) return;
        if (s.word.front() != prefix.front() ||
            (!s.middle.empty() && Casing::Lower(s.middle.front()) != s.middle.front()))
            choice.front() = Casing::Upper(choice.front());
        if (s.middle == choice) return;
        if (!s.middle.empty() && s.middle != s.word) s.right = s.middle;
        if (s.right == choice) s.right.clear();
        s.middle = std::move(choice);
        s.middleOnlyAddsLetters = s.mobileOnly = s.middleIsActive = true;
        s.learnIfKept = false;
        s.why = L"personal completion";
    }
}

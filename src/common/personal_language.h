#pragma once

#include "../prediction/suggestion_engine.h"
#include <array>
#include <cstdint>

namespace Personal
{
    // One observation can update word frequency, a pair and a triple.
    // The target is a dictionary index with a fingerprint, never raw text.
    struct Sample
    {
        uint64_t previous = 0, pair = 0;
        uint32_t candidate = 0, fingerprint = 0;
    };

    // Owned by one focused text service. Unconfirmed edits never reach disk.
    class Stream
    {
    public:
        void Boundary(unsigned letters, wchar_t separator);
        void Finish(const SuggestionEngine &engine, std::wstring_view before, std::wstring_view word);
        void RejectWord() { *this = {}; _rejected = true; }
        Sample Confirm(bool nextLetter = false);
    private:
        bool _rejected = false;
        unsigned _letters = 0;
        wchar_t _separator = 0;
        uint64_t _previous = 0, _pair = 0, _pendingWord = 0;
        Sample _pending{};
    };

    class Model
    {
    public:
        static constexpr size_t Capacity = 1024;
        void Add(const Sample &sample, unsigned day);
        void Rank(const SuggestionEngine &engine, std::wstring_view before,
                  std::vector<std::wstring> &choices, unsigned day) const;
        void Complete(const SuggestionEngine &engine, std::wstring_view before,
                      Suggestions &s, unsigned day) const;
        size_t Size() const { return _used; }
        bool Valid() const;
    private:
        struct Entry {
            uint64_t context = 0;
            uint32_t candidate = 0, fingerprint = 0, day = 0, hits = 0;
            unsigned Weight(unsigned today) const;
        };
        std::array<Entry, Capacity> _entries{};
        uint32_t _version = 1, _used = 0;
        void Observe(uint64_t context, const Sample &sample, unsigned day);
    };
}

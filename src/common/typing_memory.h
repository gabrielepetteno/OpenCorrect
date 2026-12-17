#pragma once

#include "../prediction/suggestion_engine.h"
#include <array>
#if defined(_WIN32) && !defined(OC_PROFILE_ONLY)
#include "personal_language.h"
#include <memory>
#endif

namespace TypingMemory
{
    enum class Kind { Undo, Choice, Mark };
    // Opaque local identifiers are pseudonymous, not encryption. A person
    // with access to the profile could test guesses against the hashes.
    uint64_t Key(Kind kind, std::wstring_view word, std::wstring_view candidate);
    std::wstring_view LastWord(std::wstring_view before);
    bool IsMark(std::wstring_view text);

    struct Profile
    {
        // High 60 bits = event ID, low 4 = saturating count. Most recent last.
        std::array<uint64_t, 256> entries{};
        void Add(uint64_t key);
        unsigned Count(uint64_t key) const;
        void Protect(Suggestions &s) const;
        void Rank(std::wstring_view before, std::vector<std::wstring> &choices) const;
    };

    inline constexpr wchar_t kPath[] = L"Software\\CorrettoreItaliano\\TypingMemory";
#ifdef OC_MEMORY_TEST
    bool TestStorage();
    bool TestPersonalStorage(const SuggestionEngine &engine);
#endif
    bool Enabled();
    bool Configure(bool enabled, bool reset);

#if defined(_WIN32) && !defined(OC_PROFILE_ONLY)
    bool SequencesEnabled();
    bool SetSequencesEnabled(bool enabled);
    struct Cache;
    class Session
    {
    public:
        Personal::Stream sequence;
        bool Learning() const { return _cache != nullptr; }
        void Confirm(bool nextLetter = false);
        void Predict(const SuggestionEngine &, std::wstring_view, std::vector<std::wstring> &) const;
        void Personalize(const SuggestionEngine &, std::wstring_view, Suggestions &) const;
        void Refresh();
        void Record(uint64_t key);
        const Profile &Preferences() const { return _profile; }
    private:
        std::shared_ptr<Cache> _cache;
        uint64_t _nextSync = 0;
        Profile _profile;
        uint32_t _epoch = 0;
        uint64_t _refreshAfter = 0;
    };
#endif
}

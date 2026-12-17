#include "typing_memory.h"
#if defined(_WIN32) && !defined(OC_PROFILE_ONLY)
#include "background_writer.h"
#include "process_security.h"
#include <windows.h>
#endif
#include "../prediction/casing.h"
#include <algorithm>
#include <cwctype>

namespace TypingMemory
{
    constexpr std::wstring_view kMarks = L".,!?;:";
    bool IsMark(std::wstring_view text)
    {
        return text.size() == 1 && kMarks.find(text[0]) != kMarks.npos;
    }

    std::wstring_view LastWord(std::wstring_view before)
    {
        if (!before.ends_with(L' ')) return {};
        before.remove_suffix(1);
        auto boundary = before.find_last_of(L" \r\n\t");
        return before.substr(boundary == before.npos ? 0 : boundary + 1);
    }

    uint64_t Key(Kind kind, std::wstring_view word, std::wstring_view candidate)
    {
        auto simple = [](std::wstring_view text)
        {
            return !text.empty() && text.size() <= 32 &&
                std::all_of(text.begin(), text.end(), [](wchar_t c) { return std::iswalpha(c) != 0; });
        };
        if (word.size() < 2 || !simple(word) || !(kind == Kind::Mark ? IsMark(candidate) : simple(candidate)))
            return 0;
        uint64_t h = 14695981039346656037ULL ^ static_cast<uint64_t>(kind);
        for (auto part : {word, candidate})
        {
            for (auto c : part) h = (h ^ Casing::Lower(c)) * 1099511628211ULL;
            h *= 1099511628211ULL;
        }
        return h & ~15ULL;
    }

    unsigned Profile::Count(uint64_t key) const
    {
        if (key)
            for (auto v : entries)
                if ((v & ~15ULL) == key) return static_cast<unsigned>(v & 15);
        return 0;
    }

    void Profile::Add(uint64_t key)
    {
        if (!key) return;
        auto found = std::find_if(entries.begin(), entries.end(), [key](uint64_t v) { return (v & ~15ULL) == key; });
        unsigned count = 1;
        if (found == entries.end()) found = entries.begin();
        else count = (std::min)(15u, static_cast<unsigned>(*found & 15) + 1);
        std::move(found + 1, entries.end(), found);
        entries.back() = key | count;
    }

    void Profile::Protect(Suggestions &s) const
    {
        if (s.middleIsActive && Count(Key(Kind::Undo, s.word, s.middle)) >= 2)
        {
            s.middleIsActive = false;
            s.learnIfKept = false;
            s.why = L"previously reverted";
        }
    }

    void Profile::Rank(std::wstring_view before, std::vector<std::wstring> &choices) const
    {
        if (choices.size() != 3 || !entries.back()) return;
        auto word = LastWord(before);
        if (word.size() < 2) return;
        size_t best = 0;
        unsigned score = 1;
        for (size_t i = 0; i < choices.size(); ++i)
        {
            unsigned n = Count(Key(Kind::Choice, word, choices[i]));
            if (n > score) { best = i; score = n; }
        }
        std::rotate(choices.begin(), choices.begin() + best, choices.begin() + best + 1);
        // Punctuation is click-only. Never displace the central suggestion.
        score = 2;
        for (auto mark : kMarks)
        {
            unsigned n = Count(Key(Kind::Mark, word, std::wstring_view(&mark, 1)));
            if (n > score) { choices.back().assign(1, mark); score = n; }
        }
    }

#if defined(_WIN32) && !defined(OC_PROFILE_ONLY)
    // One bounded registry value. A generation change invalidates writes
    // queued before the user disabled or cleared personalization.
    struct Stored
    {
        DWORD version = 1;
        DWORD epoch = 0; // odd = enabled
        Profile profile;
    };

    static Stored Read(const wchar_t *path)
    {
        Stored data{};
        DWORD bytes = sizeof(data);
        if (RegGetValueW(HKEY_CURRENT_USER, path, L"Preferences", RRF_RT_REG_BINARY, nullptr, &data, &bytes)
            != ERROR_SUCCESS || bytes != sizeof(data) || data.version != 1) return {};
        return data;
    }

    static bool Change(const wchar_t *path, DWORD expected, uint64_t key, bool enabled, bool reset)
    {
        if (!ProcessSecurity::MayWriteUserFiles()) return false;
        HANDLE lock = ProcessSecurity::OpenLockMutex(L"Local\\OpenCorrectPreferencesV1");
        if (!lock) return false;
        DWORD wait = WaitForSingleObject(lock, 200);
        bool ok = false;
        if (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED)
        {
            auto data = Read(path);
            if (!key || ((expected & 1) && data.epoch == expected))
            {
                if (key) data.profile.Add(key);
                else
                {
                    data.epoch = ((data.epoch + 2u) & ~1u) | (enabled ? 1u : 0u);
                    if (reset) data.profile = {};
                }
                ok = RegSetKeyValueW(HKEY_CURRENT_USER, path, L"Preferences", REG_BINARY, &data, sizeof(data)) == ERROR_SUCCESS;
            }
            ReleaseMutex(lock);
        }
        CloseHandle(lock);
        return ok;
    }

#ifdef OC_MEMORY_TEST
    bool TestStorage()
    {
        const auto path = std::wstring(L"Software\\OpenCorrectTest-") + std::to_wstring(GetCurrentProcessId());
        HKEY key = nullptr;
        DWORD disposition = 0;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, REG_OPTION_VOLATILE, KEY_WRITE, nullptr,
            &key, &disposition) != ERROR_SUCCESS) return false;
        RegCloseKey(key);
        if (disposition != REG_CREATED_NEW_KEY) return false;
        auto id = Key(Kind::Choice, L"buona", L"serata");
        auto p = path.c_str();
        bool ok = !Read(p).epoch && Change(p, 0, 0, true, false);
        auto epoch = Read(p).epoch;
        ok = ok && Change(p, epoch, id, true, false) && Read(p).profile.Count(id) == 1 &&
            Change(p, 0, 0, false, false) && !Change(p, epoch, id, true, false) &&
            Change(p, 0, 0, true, false) && Read(p).profile.Count(id) == 1 &&
            Change(p, 0, 0, true, true) && !Change(p, epoch, id, true, false) && !Read(p).profile.Count(id);
        return RegDeleteKeyW(HKEY_CURRENT_USER, p) == ERROR_SUCCESS && ok;
    }
#endif

    bool Enabled() { return (Read(kPath).epoch & 1) != 0; }
    bool Configure(bool enabled, bool reset) { return Change(kPath, 0, 0, enabled, reset); }

    void Session::Refresh()
    {
        auto now = GetTickCount64();
        if (now < _refreshAfter) return;
        _refreshAfter = now + 1000;
        auto data = ProcessSecurity::MayWriteUserFiles() ? Read(kPath) : Stored{};
        _epoch = data.epoch;
        _profile = (_epoch & 1) ? data.profile : Profile{};
    }

    void Session::Record(uint64_t key)
    {
        if (!key || !(_epoch & 1)) return;
        _profile.Add(key);
        BackgroundWriter::Queue([epoch = _epoch, key]() { Change(kPath, epoch, key, false, false); });
    }
#endif
}

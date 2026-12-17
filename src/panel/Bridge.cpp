#include "suggestion_engine.h"

// The WPF dispatcher serializes calls. Return three labels, the action
// (0 passive, 1 active, 2 next word) and the accepted punctuation bits.
// Keep a distinct export so a mismatched panel cannot call the old ABI.
extern "C" __declspec(dllexport) int QueryPreview(const wchar_t *dir, const wchar_t *input,
    const wchar_t *language, int mobile, int next, wchar_t *out, int capacity) noexcept
{
    if (!dir || !input || !language || !out || capacity <= 0) return 0;
    try
    {
        static std::unique_ptr<SuggestionEngine> engine;
        static std::wstring loaded;
        if (!engine || loaded != language)
        {
            auto candidate = std::make_unique<SuggestionEngine>();
            if (!candidate->Load(dir, language)) return 0;
            engine = std::move(candidate);
            loaded = language;
        }

        std::wstring_view text(input);
        auto s = engine->Suggest(text, true, mobile != 0);
        std::wstring line;
        if (next && s.word.empty())
        {
            auto n = engine->NextItalian(text);
            if (n.size() == 3) line = n[1] + L"|" + n[0] + L"|" + n[2] + L"|2|0";
        }
        if (line.empty())
        {
            int marks = (SuggestionEngine::AppliesOnPunctuation(s, L'.') ? 1 : 0) |
                        (SuggestionEngine::AppliesOnPunctuation(s, L',') ? 2 : 0);
            line = s.word + L"|" + s.middle + L"|" + s.right + (s.middleIsActive ? L"|1|" : L"|0|") +
                std::to_wstring(marks);
        }
        if (line.size() >= static_cast<size_t>(capacity)) line = L"|||0|0";
        if (line.size() >= static_cast<size_t>(capacity)) return 0;
        return wcscpy_s(out, capacity, line.c_str()) == 0;
    }
    catch (...) { return 0; }
}

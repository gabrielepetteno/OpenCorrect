#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <utility>
struct Suggestions;
namespace Writing {
    enum class Mode { General, Chat, Professional, Document, Technical, Off };
    struct Options {
        Mode mode = Mode::General;
        std::vector<std::wstring> disabled, protectedWords;
        std::vector<std::pair<std::wstring,std::wstring>> custom;
        bool Enabled(std::wstring_view id) const;
        bool Protected(std::wstring_view word) const;
    };
    bool Parse(std::wstring_view config, std::wstring_view app, Options &result);
    std::wstring Help();
    std::wstring Review(std::wstring_view text);
    void Refine(std::wstring_view text, bool full, Suggestions &s, const Options &options);
}

#pragma once

#include "../common/language_state.h"
#include "tray_text.h"

#include <array>
#include <vector>

// The languages as the tray shows them: named in the tray's own language,
// the one of this Windows first (when supported), and
// only those the user writes in where a choice is offered.
namespace TrayLanguages
{
    using Language = LanguageState::Language;

    inline const wchar_t *Name(Language language, LANGID ui = GetUserDefaultUILanguage())
    {
        switch (language)
        {
        case Language::German: return TrayText::Pick(L"German", L"Deutsch", L"Tedesco", ui);
        case Language::Spanish: return TrayText::Pick(L"Spanish", L"Spanisch", L"Spagnolo", ui);
        case Language::Italian: return TrayText::Pick(L"Italian", L"Italienisch", L"Italiano", ui);
        default: return TrayText::Pick(L"English", L"Englisch", L"Inglese", ui);
        }
    }

    inline std::array<Language, LanguageState::kLanguageCount> InOrder()
    {
        if (TrayText::German())
            return { Language::German, Language::English, Language::Spanish, Language::Italian };
        if (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH)
            return { Language::Spanish, Language::English, Language::German, Language::Italian };
        if (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ITALIAN)
            return { Language::Italian, Language::English, Language::German, Language::Spanish };
        return { Language::English, Language::German, Language::Spanish, Language::Italian };
    }

    // The languages the user writes in, in that order.
    inline std::vector<Language> Written()
    {
        unsigned written = LanguageState::LanguagesSetting();
        std::vector<Language> result;
        for (Language language : InOrder())
        {
            if ((written & LanguageState::Bit(language)) != 0)
                result.push_back(language);
        }
        return result;
    }

    // The language after current among those written, for the language
    // shortcut: round and round.
    inline Language Next(Language current)
    {
        std::vector<Language> written = Written();
        for (size_t i = 0; i < written.size(); ++i)
        {
            if (written[i] == current)
                return written[(i + 1) % written.size()];
        }
        return written.empty() ? current : written.front();
    }
}

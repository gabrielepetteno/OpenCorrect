#pragma once

// Upper and lower case of a character, umlauts included. std::towlower and
// std::towupper only know A-Z in the "C" locale, the one every process here
// runs in (we're a guest in other apps: setlocale isn't ours to call) - so
// "Über" was never found under "über", and got "corrected" to "Überraschung".
// Covers Latin-1, which is all the word lists use; "ß" has no capital
// here and stays as it is.
namespace Casing
{
    constexpr wchar_t Lower(wchar_t c)
    {
        if ((c >= L'A' && c <= L'Z') || (c >= 0x00C0 && c <= 0x00DE && c != 0x00D7))
            return static_cast<wchar_t>(c + 0x20);
        return c;
    }

    // The letter without its accent, for a lowercase letter: the accented
    // vowels, n with tilde and c with cedilla become the plain letter -
    // what a keyboard without them types instead (Spanish "tambien" for
    // "tambi\u00e9n", "nino" for "ni\u00f1o"). The umlauts and sharp s stay
    // as they are: they're keys of their own on the keyboards that write
    // them, and German treats them as letters ("Mutter" and "M\u00fctter").
    constexpr wchar_t Base(wchar_t c)
    {
        if (c < 0x00E0)
            return c;
        if (c <= 0x00E3 || c == 0x00E5)
            return L'a';
        if (c == 0x00E7)
            return L'c';
        if (c >= 0x00E8 && c <= 0x00EB)
            return L'e';
        if (c >= 0x00EC && c <= 0x00EF)
            return L'i';
        if (c == 0x00F1)
            return L'n';
        if (c >= 0x00F2 && c <= 0x00F5)
            return L'o';
        if (c >= 0x00F9 && c <= 0x00FB)
            return L'u';
        if (c == 0x00FD || c == 0x00FF)
            return L'y';
        return c;
    }

    constexpr wchar_t Upper(wchar_t c)
    {
        if ((c >= L'a' && c <= L'z') || (c >= 0x00E0 && c <= 0x00FE && c != 0x00F7))
            return static_cast<wchar_t>(c - 0x20);
        return c;
    }
}

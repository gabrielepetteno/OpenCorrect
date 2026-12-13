#pragma once

#include <cstdint>
#include <string_view>

// A word's letters as bits: a-z, the three umlauts, sharp s, n with tilde
// (a key of its own on Spanish keyboards); every other character - the
// accented vowels among them - shares one bit. Dictionary keeps one per word, and Autocorrector
// bounds the edit distance from them before computing it (a shared bit only
// ever makes that bound lower, never wrong) - see autocorrect.cpp.
constexpr int kOtherLetterBit = 31;
constexpr wchar_t kExtraLetters[] = { 0x00E4, 0x00F6, 0x00FC, 0x00DF, 0x00F1 }; // ä ö ü ß ñ
constexpr int kExtraLetterCount = static_cast<int>(sizeof(kExtraLetters) / sizeof(kExtraLetters[0]));
constexpr int kTildeNBit = 26 + 4;

inline int LetterBitIndex(wchar_t c)
{
    if (c >= L'a' && c <= L'z')
        return c - L'a';
    for (int i = 0; i < kExtraLetterCount; ++i)
    {
        if (c == kExtraLetters[i])
            return 26 + i;
    }
    return kOtherLetterBit;
}

inline uint32_t LetterMask(std::wstring_view word)
{
    uint32_t mask = 0;
    for (wchar_t c : word)
        mask |= 1u << LetterBitIndex(c);
    return mask;
}

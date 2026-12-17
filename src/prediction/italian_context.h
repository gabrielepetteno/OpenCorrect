#pragma once

#include "dictionary.h"
#include <array>

// One-based dictionary IDs; zero as the first ID denotes a bigram.
// The sorted, fixed-size rows require no per-token heap index.
class ItalianContext
{
public:
    bool Load(const std::wstring &path, const Dictionary &dict);
    bool Assign(const std::vector<uint32_t> &data, size_t vocabulary);
    std::vector<std::wstring> Lookup(const Dictionary &dict, const std::wstring &first,
        const std::wstring &last) const;
private:
    using Row = std::array<uint32_t, 5>;
    std::vector<Row> _rows;
};

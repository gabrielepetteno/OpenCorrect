#include "italian_context.h"

#include <algorithm>
#include "utf8.h"
#include <fstream>

namespace
{
    constexpr size_t kMaxRows = 32768;
    constexpr uint32_t kSeed = 2166136261u;
    uint32_t Mix(uint32_t hash, uint32_t value) { return (hash ^ value) * 16777619u; }
}

// The checksums catch corruption and stale dictionary IDs. The model is
// loaded alongside the dictionaries and is never fetched at runtime.
bool ItalianContext::Load(const std::wstring &path, const Dictionary &dict)
{
    _rows.clear();
    std::ifstream file(DictionaryPath(path), std::ios::binary | std::ios::ate);
    uint32_t header[4]{};
    auto size = file.tellg();
    if (!file || size < 16 || size > static_cast<std::streamoff>(16 + kMaxRows * 20)) return false;
    file.seekg(0);
    file.read(reinterpret_cast<char *>(header), sizeof header);
    if (!file || header[0] != 0x314e434f || header[1] > kMaxRows || size != 16 + 20 * header[1])
        return false;
    std::vector<uint32_t> data(5 * header[1]);
    if (!file.read(reinterpret_cast<char *>(data.data()), 20 * header[1])) return false;
    uint32_t checksum = kSeed;
    for (auto v : data) checksum = Mix(checksum, v);
    if (checksum != header[3]) return false;
    uint32_t fingerprint = kSeed;
    for (uint32_t i = 0; i < dict.WordCount(); ++i)
    {
        for (auto c : dict.WordAt(i)) fingerprint = Mix(fingerprint, c);
        fingerprint = Mix(fingerprint, 0);
    }
    return fingerprint == header[2] && Assign(data, dict.WordCount());
}

bool ItalianContext::Assign(const std::vector<uint32_t> &data, size_t vocabulary)
{
    _rows.clear();
    if (data.empty() || data.size() % 5 || data.size() > kMaxRows * 5) return false;
    std::vector<Row> rows;
    rows.reserve(data.size() / 5);
    for (size_t i = 0; i < data.size(); i += 5)
    {
        Row r{};
        std::copy_n(data.begin() + i, 5, r.begin());
        for (size_t j = 0; j < r.size(); ++j)
            if ((j && !r[j]) || r[j] > vocabulary) return false;
        if (r[2] == r[3] || r[2] == r[4] || r[3] == r[4]) return false;
        if (!rows.empty() && std::pair(rows.back()[0], rows.back()[1]) >= std::pair(r[0], r[1]))
            return false;
        rows.push_back(r);
    }
    _rows.swap(rows);
    return true;
}

std::vector<std::wstring> ItalianContext::Lookup(const Dictionary &dict, const std::wstring &first,
    const std::wstring &last) const
{
    if (_rows.empty()) return {};
    auto id = [&](const std::wstring &word) { return static_cast<uint32_t>(dict.Find(word) + 1); };
    uint32_t b = id(last);
    if (!b) return {};
    uint32_t a = first.empty() ? 0 : id(first);
    for (;;)
    {
        auto row = std::lower_bound(_rows.begin(), _rows.end(), Row{a, b});
        if (row != _rows.end() && (*row)[0] == a && (*row)[1] == b)
        {
            std::vector<std::wstring> result;
            result.reserve(3);
            for (size_t j = 2; j < 5; ++j)
            {
                if ((*row)[j] > dict.WordCount()) return {};
                result.emplace_back(dict.WordAt((*row)[j] - 1));
            }
            return result;
        }
        if (!a) return {};
        a = 0;
    }
}

// The game's own file containers: .pkg archives, the table of every file (files.toc) and the pack sets (.bpsi).
// Each reads bytes already in memory. A malformed .pkg or files.toc is refused whole. docs/packs.md.
#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace msr::data {

using Bytes = std::span<const uint8_t>;

// A .pkg archive (0x1906C0). Entries point into the bytes given, which must outlive it.
class PackFile {
 public:
    bool open(Bytes file);
    std::optional<Bytes> find(uint32_t hash) const;   // 0x521758, 0x52141C
    size_t size() const { return entries_.size(); }

 private:
    std::unordered_map<uint32_t, Bytes> entries_;
};

// files.toc (0x13B154): the size of every file the game may open.
class FileTable {
 public:
    bool open(Bytes file);
    std::optional<uint32_t> size_of(uint32_t hash) const;   // 0x51DEEC
    size_t size() const { return sizes_.size(); }

 private:
    std::unordered_map<uint32_t, uint32_t> sizes_;
};

// The pack sets (0x13B9EC): which packs a scenario or a part of one needs, in the file's order.
class PackSets {
 public:
    bool open(Bytes file);   // false for a cut-off file, whose sets up to the cut are kept
    const std::vector<std::string>* find(std::string_view key) const;   // 0x16CF00; null when there is no such set
    size_t size() const { return sets_.size(); }

 private:
    std::unordered_map<uint32_t, std::vector<std::string>> sets_;   // by the key's hash, as the original compares names
};

}  // namespace msr::data

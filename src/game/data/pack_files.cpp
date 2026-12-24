#include "game/data/pack_files.h"

#include <array>
#include <utility>

namespace msr::data {
namespace {

// The original's buffer for a pack set's name is 264 bytes and it writes a zero after the name (0x13B9EC).
constexpr uint32_t kLongestName = 263;

constexpr std::array<uint32_t, 256> make_crc_table() {
    std::array<uint32_t, 256> table{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int bit = 0; bit < 8; ++bit) c = (c >> 1) ^ ((c & 1) ? 0xEDB88320u : 0);
        table[i] = c;
    }
    return table;
}
constexpr std::array<uint32_t, 256> kCrc = make_crc_table();   // the original's is at 0x7090A8

class Reader {
 public:
    explicit Reader(Bytes bytes) : bytes_(bytes) {}
    size_t left() const { return bytes_.size() - at_; }
    bool skip(size_t n) {
        if (n > left()) return false;
        at_ += n;
        return true;
    }
    bool word(uint32_t* out) {
        if (left() < 4) return false;
        const uint8_t* p = bytes_.data() + at_;
        *out = uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
        at_ += 4;
        return true;
    }
    // A length that counts the closing zero, then the text.
    bool name(std::string* out) {
        uint32_t length = 0;
        // FIX (A): a longer name overruns the original's stack buffer.
        if (!word(&length) || length > kLongestName || length > left()) return false;
        const std::string_view text(reinterpret_cast<const char*>(bytes_.data() + at_), length);
        *out = text.substr(0, text.find('\0'));
        at_ += length;
        return true;
    }

 private:
    Bytes bytes_;
    size_t at_ = 0;
};

}  // namespace

uint32_t name_hash(std::string_view name) {
    uint32_t c = 0xFFFFFFFFu;
    // FIX (A): the original indexes its table with a signed byte; 0x80 and up reads outside it.
    for (const char ch : name) c = kCrc[(c ^ uint8_t(ch)) & 0xFF] ^ (c >> 8);
    return c;
}

bool PackFile::open(Bytes file) {
    entries_.clear();
    Reader in(file);
    uint32_t header_size = 0, data_size = 0, count = 0;   // the original keeps the two sizes and never checks them
    if (!in.word(&header_size) || !in.word(&data_size) || !in.word(&count) || count > in.left() / 12) return false;
    entries_.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t hash = 0, start = 0, end = 0;
        in.word(&hash);
        in.word(&start);
        in.word(&end);
        // FIX (A): the original takes any start and end here, and hands out a negative size when end is before start.
        if (start > end || end > file.size()) {
            entries_.clear();
            return false;
        }
        entries_[hash] = file.subspan(start, end - start);   // the last of two equal hashes is the one found
    }
    return true;
}

std::optional<Bytes> PackFile::find(uint32_t hash) const {
    const auto it = entries_.find(hash);
    if (it == entries_.end()) return std::nullopt;
    return it->second;
}

bool FileTable::open(Bytes file) {
    sizes_.clear();
    Reader in(file);
    uint32_t count = 0;   // the room the original makes; it reads pairs to the end of the file whatever this says
    // FIX (A): with more pairs than that the original writes through null.
    if (!in.word(&count) || in.left() % 8 != 0 || in.left() / 8 > count) return false;
    sizes_.reserve(in.left() / 8);
    uint32_t hash = 0, size = 0;
    while (in.word(&hash) && in.word(&size)) sizes_[hash] = size;
    return true;
}

std::optional<uint32_t> FileTable::size_of(uint32_t hash) const {
    const auto it = sizes_.find(hash);
    if (it == sizes_.end()) return std::nullopt;
    return it->second;
}

bool PackSets::open(Bytes file) {
    sets_.clear();
    Reader in(file);
    std::unordered_map<uint32_t, std::vector<std::string>> sets;
    uint32_t set_count = 0;
    if (!in.skip(8) || !in.word(&set_count)) return false;   // the original skips the magic and version unread
    for (uint32_t i = 0; i < set_count; ++i) {
        std::string key;
        uint32_t pack_count = 0;
        if (!in.name(&key) || !in.word(&pack_count) || pack_count > in.left() / 4) return false;
        std::vector<std::string> packs(pack_count);
        for (std::string& pack : packs) {
            if (!in.name(&pack)) return false;
        }
        sets[name_hash(key)] = std::move(packs);
    }
    sets_ = std::move(sets);
    return true;
}

const std::vector<std::string>* PackSets::find(std::string_view key) const {
    const auto it = sets_.find(name_hash(key));
    return it == sets_.end() ? nullptr : &it->second;
}

}  // namespace msr::data

#include "game/data/pack_files.h"

#include <algorithm>
#include <array>
#include <utility>

#include "game/base/string_id.h"

namespace msr::data {
namespace {

// The original's buffer for a pack set's name is 264 bytes and it writes a zero after the name (0x13B9EC).
constexpr uint32_t kLongestName = 263;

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
    bool copy(size_t n, char* out) {
        if (n > left()) return false;
        std::copy_n(bytes_.data() + at_, n, out);
        at_ += n;
        return true;
    }

 private:
    Bytes bytes_;
    size_t at_ = 0;
};

// The names of a .bpsi: a length that counts the closing zero, then the text. All of them pass through one buffer, so
// a name the file is too short for comes out as the start of the name before it (0x13B9EC).
class SetNames {
 public:
    explicit SetNames(Reader* in) : in_(in) {}
    bool ok() const { return ok_; }
    bool too_long() const { return too_long_; }
    std::string next() {
        uint32_t length = 0;
        ok_ = in_->word(&length);
        // FIX (A): a longer name overruns the original's stack buffer.
        if (length > kLongestName) {
            too_long_ = true;
            ok_ = false;
            return {};
        }
        if (ok_) ok_ = in_->copy(length, buffer_.data());
        buffer_[length] = '\0';
        return buffer_.data();
    }

 private:
    Reader* in_;
    std::array<char, kLongestName + 1> buffer_{};
    bool ok_ = true;
    bool too_long_ = false;
};

}  // namespace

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
    uint32_t set_count = 0;
    if (!in.skip(8) || !in.word(&set_count)) return false;   // the original skips the magic and version unread
    SetNames names(&in);
    for (uint32_t i = 0; names.ok() && i < set_count; ++i) {
        const std::string key = names.next();
        if (names.too_long()) break;
        uint32_t pack_count = 0;
        in.word(&pack_count);   // a missing count is 0 and is not an error by itself
        std::vector<std::string> packs;
        for (uint32_t j = 0; names.ok() && j < pack_count; ++j) {
            std::string pack = names.next();
            if (!names.too_long()) packs.push_back(std::move(pack));
        }
        sets_[name_hash(key)] = std::move(packs);
    }
    return names.ok();
}

const std::vector<std::string>* PackSets::find(std::string_view key) const {
    const auto it = sets_.find(name_hash(key));
    return it == sets_.end() ? nullptr : &it->second;
}

}  // namespace msr::data

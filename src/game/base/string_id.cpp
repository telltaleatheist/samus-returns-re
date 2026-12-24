#include "game/base/string_id.h"

#include <array>
#include <memory>
#include <unordered_map>

namespace msr {
namespace {

constexpr uint32_t kNoText = 0xFFFFFFFFu;   // the hash of nothing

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

}  // namespace

uint32_t name_hash(std::string_view name) {
    uint32_t c = kNoText;
    // FIX (A): the original indexes its table with a signed byte; 0x80 and up reads outside it.
    for (const char ch : name) c = kCrc[(c ^ uint8_t(ch)) & 0xFF] ^ (c >> 8);
    return c;
}

struct StringId::Entry {
    std::string text;
    uint32_t hash;
    int uses;
};

// 0x7049EC, made by 0x152550. Nothing here walks the names, so their order doesn't matter.
struct StringId::Pool {
    Entry empty{{}, kNoText, 1};
    std::unordered_map<uint32_t, std::unique_ptr<Entry>> names;
    // A second "" under the same hash, which is not the empty id: a real name with that hash finds this one.
    Pool() { names.emplace(kNoText, std::make_unique<Entry>(Entry{{}, kNoText, 1})); }
};

StringId::Pool& StringId::pool() {
    static Pool* const pool = new Pool;   // never destroyed: ids in other globals may outlive any order of ours
    return *pool;
}

StringId::Entry* StringId::intern(std::string_view text, uint32_t hash) {
    if (text.empty()) return &pool().empty;
    std::unique_ptr<Entry>& entry = pool().names[hash];   // 0x1524E8 compares the hash alone
    if (!entry) entry = std::make_unique<Entry>(Entry{std::string(text), hash, 0});
    ++entry->uses;
    return entry.get();
}

StringId::StringId() : entry_(&pool().empty) {}

StringId::StringId(const char* text) {
    const std::string_view name = text ? text : "";
    entry_ = intern(name, name_hash(name));
}

StringId::StringId(std::string_view text, uint32_t hash) : entry_(intern(text, hash)) {}

StringId::StringId(const StringId& other) : entry_(other.entry_) {
    if (entry_ && !empty()) ++entry_->uses;
}

StringId& StringId::operator=(const StringId& other) {
    if (entry_ == other.entry_) return *this;
    Entry* const next = other.entry_;
    if (next && next != &pool().empty) ++next->uses;
    release();
    entry_ = next;
    return *this;
}

void StringId::release() {
    // FIX (A): the original counts down through null when the id was already released.
    if (entry_ && !empty() && --entry_->uses == 0) {
        const uint32_t hash = entry_->hash;   // the entry is gone before erase returns
        pool().names.erase(hash);
    }
    entry_ = nullptr;
}

bool StringId::empty() const { return entry_ == &pool().empty; }
const char* StringId::c_str() const { return entry_ ? entry_->text.c_str() : ""; }
uint32_t StringId::hash() const { return entry_ ? entry_->hash : kNoText; }
int StringId::uses() const { return entry_ ? entry_->uses : 0; }
size_t StringId::names() { return pool().names.size(); }

}  // namespace msr

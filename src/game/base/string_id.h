// String ids: a name kept once and compared by its hash. docs/string-ids.md.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace msr {

// The number a name is known by (0x1D0248): CRC-32 from 0xFFFFFFFF, without the usual final inversion. The name is taken
// as it is: no change of case or slashes.
uint32_t name_hash(std::string_view name);

// A counted handle to a name. Two names with one hash are one id, with the text that came first. An id is one of:
//   a name    counted; the name goes when its last id does
//   empty     what null and "" give; never counted
//   released  after release(): no name, equal only to another released id. It reads as "" and may be assigned to.
// The original takes no lock here although its loader thread uses ids too; ours are for one thread.
class StringId {
 public:
    StringId();                                          // 0x1B2FE0, empty
    explicit StringId(const char* text);                 // 0x1B2D94
    StringId(std::string_view text, uint32_t hash);      // 0x1B2EBC: the hash its string object kept, not worked out again
    StringId(const StringId& other);
    StringId& operator=(const StringId& other);          // 0x1D0DD4
    ~StringId() { release(); }

    void release();                                      // 0x1B3180
    bool released() const { return entry_ == nullptr; }
    bool empty() const;                                  // the empty id itself, not a name whose text is ""
    const char* c_str() const;
    uint32_t hash() const;
    friend bool operator==(const StringId& a, const StringId& b) { return a.entry_ == b.entry_; }

    // For tests.
    int uses() const;
    static size_t names();

 private:
    struct Entry;
    struct Pool;
    static Pool& pool();
    static Entry* intern(std::string_view text, uint32_t hash);
    Entry* entry_;   // +0x00
};

}  // namespace msr

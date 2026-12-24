// The game's string: text of its own, with its length and its hash kept beside it. docs/string-ids.md.
#pragma once
#include <cstdint>

namespace msr {

class String {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    String() = default;                              // 0x191414; 0x1D0200 when it is given an allocator
    explicit String(const char* text) { set(text); } // 0x1912A8
    String(const String& other);                     // 0x1913C0
    String& operator=(const String& other);          // 0x1D0180
    ~String() { clear(); }                           // 0x1B28E8

    void set(const char* text);                      // 0x16E660; null leaves it as clear() does
    void clear();                                    // 0x1D019C
    // 0x16E6A4, with its length and hash known. Null with a length makes room for a text of that length.
    void assign(const char* text, int32_t length, uint32_t hash);

    const char* c_str() const { return text_ ? text_ : ""; }
    int32_t length() const { return length_; }
    uint32_t hash() const { return hash_; }          // name_hash of the text, 0xFFFFFFFF without one
    friend bool operator==(const String& a, const char* b) { return a.equals(b); }

 private:
    bool equals(const char* text) const;             // 0x16EDA8

    char* text_ = nullptr;                           // +0x00
    int32_t length_ = 0;                             // +0x04
    // +0x08 not kept, 4 bytes: the allocator, null for the default; ours always uses new
    // +0x0C not kept, 1 byte: whether a copy takes the allocator along (0x1913C0)
    uint32_t hash_ = 0xFFFFFFFFu;                    // +0x10
};

}  // namespace msr

// Bytes in memory, written and read at a place that moves along. docs/named-values.md.
#pragma once
#include <cstdint>

namespace msr {

// vtable 0x006E6E84
class MemoryStream {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static constexpr uint32_t kText = 0x100;                 // the longest text read_text gives, its end included

    MemoryStream() = default;                                // @ 0x001D13D4
    virtual ~MemoryStream();                                 // @ 0x001D1414 and 0x001D12C0
    MemoryStream(const MemoryStream&) = delete;
    MemoryStream& operator=(const MemoryStream&) = delete;

    uint32_t size() const { return size_; }                  // @ 0x00538710
    uint32_t place() const { return place_; }
    const uint8_t* data() const { return data_; }
    uint32_t left() const { return place_ < size_ ? size_ - place_ : 0; }
    bool has_more() const { return int32_t(place_) < int32_t(size_); }   // inline at 0x003AB674
    // Moves to a place from the start. Past the end it goes to the end and answers false; so it does at the end itself.
    bool move_to(uint32_t place);                            // @ 0x001D1240
    // Both answer how many bytes. Reading past the end gives what there is.
    uint32_t write(const void* bytes, uint32_t count);       // @ 0x001D1378
    uint32_t write(const MemoryStream& other) { return write(other.data_, other.size_); }   // all of it: 0x1E4CD4 at 0x1C5B64
    uint32_t fill(uint8_t value, uint32_t count);            // @ 0x001E4C84
    uint32_t read(void* out, uint32_t count);                // @ 0x00191854
    // Up to a 0 or kText characters, whichever comes first. `out` has room for one more, which is always 0.
    void read_text(char* out);                               // @ 0x001D1318

 private:
    void make_room(uint32_t count);                          // @ 0x00538470

    // +0x04 not kept, 4 bytes, the allocator: ours uses new
    // +0x08 not kept, 1 byte: how its memory is aligned, 4
    uint32_t place_ = 0;                                     // +0x0C
    // +0x10 not kept, 1 byte: the tag its memory is counted under
    // +0x11 not kept, 1 byte: whether what is read has its bytes turned around (0x16EAB0); 0x1D13D4 says no
    uint8_t* data_ = nullptr;                                // +0x14
    uint32_t size_ = 0;                                      // +0x18
    // +0x1C not kept, 8 bytes: for a stream over an open file (0x191690)
};

}  // namespace msr

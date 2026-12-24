#include "game/base/memory_stream.h"

#include <cstring>
#include <new>

namespace msr {

MemoryStream::~MemoryStream() {
    ::operator delete(data_);
}

bool MemoryStream::move_to(uint32_t place) {
    if (!data_)
        return false;
    place_ = place < size_ ? place : size_;
    return place < size_;
}

// Past the end it grows by all that is written, not only by what doesn't fit.
void MemoryStream::make_room(uint32_t count) {
    if (!data_) {
        data_ = static_cast<uint8_t*>(::operator new(count));
        place_ = 0;
        size_ = count;
    }
    if (place_ + count <= size_)
        return;
    uint8_t* const data = static_cast<uint8_t*>(::operator new(size_ + count));
    std::memcpy(data, data_, size_);
    ::operator delete(data_);
    data_ = data;
    size_ += count;
}

uint32_t MemoryStream::write(const void* bytes, uint32_t count) {
    make_room(count);
    std::memcpy(data_ + place_, bytes, count);
    place_ += count;
    return count;
}

uint32_t MemoryStream::fill(uint8_t value, uint32_t count) {
    make_room(count);
    std::memset(data_ + place_, value, count);
    place_ += count;
    return count;
}

uint32_t MemoryStream::read(void* out, uint32_t count) {
    if (!data_ || place_ >= size_)
        return 0;
    if (count > size_ - place_)
        count = size_ - place_;
    std::memcpy(out, data_ + place_, count);
    place_ += count;
    return count;
}

// Where the stream ends, the last character read (or a space) comes again and again. FIX (A): the text always ends.
void MemoryStream::read_text(char* out) {
    char c = ' ';
    uint32_t i = 0;
    for (; i < kText && c; ++i) {
        read(&c, 1);
        out[i] = c;
    }
    out[i] = 0;
}

}  // namespace msr

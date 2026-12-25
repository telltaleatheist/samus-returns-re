// The values of a file, one after another (0x1D1054). FIX (A): reading past the end or a text without one spoils the reader, which
// then gives only empty values; the original reads on, out of step.
#pragma once
#include <cstdint>
#include <cstring>

#include "game/data/pack_files.h"

namespace msr::data {

class FileReader {
 public:
    static constexpr size_t kLongestText = 255;   // 0x1D1054 stops after 256 bytes, the closing zero among them

    explicit FileReader(Bytes bytes, size_t at = 0) : bytes_(bytes), at_(at) {}
    bool good() const { return good_; }
    void spoil() { good_ = false; }
    size_t at() const { return at_; }
    size_t left() const { return bytes_.size() - at_; }

    template <class T> T take() {
        T value{};
        if (const uint8_t* from = next(sizeof value)) std::memcpy(&value, from, sizeof value);
        return value;
    }
    bool flag() { return take<uint8_t>() != 0; }
    void skip(size_t size) { next(size); }
    Bytes bytes(size_t size) {
        const uint8_t* const from = next(size);
        return from ? Bytes(from, size) : Bytes();
    }
    const char* text() {
        const Bytes rest = bytes_.subspan(at_);
        const void* const end = rest.empty() ? nullptr : std::memchr(rest.data(), 0, rest.size());
        const size_t length = end ? static_cast<const uint8_t*>(end) - rest.data() : kLongestText + 1;
        if (length > kLongestText) good_ = false;
        const uint8_t* const from = next(length + 1);
        return from ? reinterpret_cast<const char*>(from) : "";
    }

 private:
    const uint8_t* next(size_t size) {
        if (!good_ || size > bytes_.size() - at_) {
            good_ = false;
            return nullptr;
        }
        at_ += size;
        return bytes_.data() + at_ - size;
    }

    Bytes bytes_;
    size_t at_;
    bool good_ = true;
};

}  // namespace msr::data

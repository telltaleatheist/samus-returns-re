// Reads a file whose parts lead to one another by where they lie in it, with lists of {thing, next}: a model's, an animation's, an effect's.
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <type_traits>
#include <vector>

#include "game/file/devices.h"

namespace msr::resource {

struct ModelMaterial;

// FIX (A): the original turns the file's offsets into addresses, and back when it is done, wherever they lead. This reads them
// in place and says when one leads outside.
class FileReader {
 public:
    explicit FileReader(file::Bytes bytes) : bytes_(bytes) {}
    bool good() const { return good_; }
    void spoil() { good_ = false; }

    const uint8_t* data(uint32_t at, uint64_t size) {
        if (at <= bytes_.size() && size <= bytes_.size() - at)
            return bytes_.data() + at;
        good_ = false;
        return nullptr;
    }
    template <class T> T get(uint32_t at) {
        static_assert(std::is_trivially_copyable_v<T>);
        T value{};
        if (const uint8_t* const from = data(at, sizeof value))
            std::memcpy(static_cast<void*>(&value), from, sizeof value);
        return value;
    }
    uint32_t word(uint32_t at) { return get<uint32_t>(at); }
    const char* text(uint32_t at) {
        if (at == 0)
            return "";
        if (at < bytes_.size() && std::memchr(bytes_.data() + at, 0, bytes_.size() - at))
            return reinterpret_cast<const char*>(bytes_.data() + at);
        good_ = false;
        return "";
    }
    // Calls `take` with the offset of each thing in a list.
    template <class Take> void each(uint32_t entry, Take take) {
        for (size_t left = bytes_.size() / 8; entry != 0 && good_; entry = word(entry + 4))
            if (left-- == 0)   // it goes in circles
                good_ = false;
            else
                take(word(entry));
    }

 private:
    file::Bytes bytes_;
    bool good_ = true;
};

// The things of one list, and where in the file each lies, for those that lead to them.
template <class T> struct FileThings {
    FileReader& file;
    std::vector<T>& all;
    std::map<uint32_t, size_t> places = {};

    template <class Read> void read(uint32_t list, Read read_one) {
        file.each(list, [&](uint32_t at) {
            places[at] = all.size();
            all.push_back(read_one(at));
        });
    }
    // Good once all are read. Null for 0.
    const T* at(uint32_t offset) {
        if (offset == 0)
            return nullptr;
        const auto found = places.find(offset);
        if (found != places.end())
            return &all[found->second];
        file.spoil();
        return nullptr;
    }
};

ModelMaterial read_material(FileReader& file, uint32_t at);   // 0x114 bytes, in a model's file and in an effect's

}  // namespace msr::resource

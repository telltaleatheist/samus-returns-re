// The engine's list of pairs: keys and values in two arrays, looked through from the first. docs/blackboards.md.
#pragma once
#include <cstdint>
#include <memory>
#include <new>
#include <type_traits>

namespace msr {

template <class K, class V>
class PairList {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;

    PairList() = default;
    explicit PairList(uint32_t room) { reserve(room); }      // inline at 0x00111784
    ~PairList() {                                            // inline at 0x001124B8
        for (uint32_t i = 0; i < count_; ++i) std::destroy_at(keys_ + i);
        for (uint32_t i = 0; i < count_; ++i) std::destroy_at(values_ + i);
        ::operator delete(keys_);
        ::operator delete(values_);
    }
    PairList(const PairList&) = delete;
    PairList& operator=(const PairList&) = delete;

    uint32_t size() const { return count_; }
    const K& key(uint32_t index) const { return keys_[index]; }
    V& value(uint32_t index) { return values_[index]; }
    const V& value(uint32_t index) const { return values_[index]; }

    // The first with that key, or size().
    uint32_t find(const K& key) const {                      // inline at 0x00143368 and many more
        uint32_t i = 0;
        while (i < count_ && !(keys_[i] == key)) ++i;
        return i;
    }
    // Adds one at the end, also when the key is there already.
    V& append(const K& key, const V& value) {                // @ 0x001DC594, 0x00127068
        if (count_ == room_) reserve(room_ + step_);
        new (keys_ + count_) K(key);
        return *new (values_ + count_++) V(value);
    }
    void reserve(uint32_t room) {                            // @ 0x00141B40
        if (room_ >= room) return;
        values_ = moved(values_, room);
        keys_ = moved(keys_, room);
        room_ = room;
    }
    // Puts the last one in its place.
    void remove_at(uint32_t index) {                         // inline at 0x001A47F8, 0x0034EF24
        if (index >= count_) return;
        --count_;
        if (index != count_) {
            values_[index] = values_[count_];
            keys_[index] = keys_[count_];
        }
        std::destroy_at(values_ + count_);
        std::destroy_at(keys_ + count_);
    }
    void clear() {                                           // keeps its room
        static_assert(std::is_trivially_copyable_v<K> && std::is_trivially_copyable_v<V>);
        count_ = 0;
    }

 private:
    template <class T>
    T* moved(T* from, uint32_t room) {
        T* const to = static_cast<T*>(::operator new(size_t(room) * sizeof(T)));
        for (uint32_t i = 0; i < count_; ++i) {
            new (to + i) T(from[i]);
            std::destroy_at(from + i);
        }
        ::operator delete(from);
        return to;
    }

    V* values_ = nullptr;        // +0x00
    K* keys_ = nullptr;          // +0x04
    uint32_t count_ = 0;         // +0x08
    uint32_t room_ = 0;          // +0x0C
    uint32_t step_ = 10;         // +0x10
    // +0x14 not kept, 1 byte: the tag its memory is counted under
    // +0x18 not kept, 4 bytes, the allocator: ours uses new
};

}  // namespace msr

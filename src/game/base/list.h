// The engine's list: a growing array, which most of its classes hold their things in. docs/lists.md.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <source_location>

namespace msr {

// Ends the program, naming the place that added to the list.
[[noreturn]] void full_list(uint32_t room, const std::source_location& where);

// The original has one compiled copy per type, and in many places the code inline; the addresses are those of examples.
template <class T>
class List {
 public:
    static constexpr uint32_t k3dsSize = 0x18;

    // room: how many it can hold before it first grows. step: by how many it grows, 0 when it may not by itself.
    // grows_on_access: whether operator[] past the end makes the list longer.
    explicit List(uint32_t room = 0, uint32_t step = 10, bool grows_on_access = true) : step_(step), grows_on_access_(grows_on_access) {
        reserve(room);                                          // inline at 0x1287E4, 0x1F905C
    }
    List(const List& other) : step_(other.step_), grows_on_access_(other.grows_on_access_) { copy(other); }   // 0x1DBDE4
    List& operator=(const List& other) {                        // 0x1C28C8, 0x6B13A4: keeps its own step and room
        if (this != &other) {
            clear();
            copy(other);
        }
        return *this;
    }
    ~List() {                                                   // 0x6B3710, 0x1C262C
        clear();
        ::operator delete(data_);
    }

    uint32_t size() const { return count_; }
    bool empty() const { return count_ == 0; }
    T* begin() { return data_; }
    T* end() { return data_ + count_; }
    const T* begin() const { return data_; }
    const T* end() const { return data_ + count_; }

    // 0x1EDF40, 0x1DBB64. Past the end it adds empty elements up to that one, if the list allows it; if not, the element is
    // what the room beyond the end holds. FIX (A): past the room, an empty element that isn't in the list.
    T& operator[](uint32_t index) {
        if (index >= count_ && grows_on_access_) {
            reserve(room_for(index));
            resize(index + 1);
        }
        if (index >= room_) return nowhere();
        return data_[index];
    }

    // 0x6B2DBC, 0x1DB920, 0x2140E0. FIX (A): ends the program where the original loops forever, when the list is full and
    // may not grow.
    void append(const T& value, const std::source_location& where = std::source_location::current()) {
        const uint32_t room = room_for(count_);
        if (room <= count_) full_list(room_, where);
        if (room > room_ && &value >= begin() && &value < end()) {   // FIX (A): the original reads it after freeing it
            const T kept(value);
            reserve(room);
            new (data_ + count_) T(kept);
        } else {
            reserve(room);
            new (data_ + count_) T(value);
        }
        ++count_;
    }

    // Makes room for that many. Each element is copied to the new room and its old one destroyed before the next.
    void reserve(uint32_t room) {                               // 0x15A8E4, 0x1DBD18, 0x1C2580
        if (room_ >= room) return;
        T* const data = static_cast<T*>(::operator new(size_t(room) * sizeof(T)));
        for (uint32_t i = 0; i < count_; ++i) {
            new (data + i) T(data_[i]);
            std::destroy_at(data_ + i);
        }
        ::operator delete(data_);
        data_ = data;
        room_ = room;
    }

    // Adds empty elements, or destroys the last ones, first to last. Makes room for exactly that many, whatever the step.
    void resize(uint32_t count) {                               // 0x1C2860, 0x1EDE38
        reserve(count);
        for (uint32_t i = count_; i < count; ++i) new (data_ + i) T();
        for (uint32_t i = count; i < count_; ++i) std::destroy_at(data_ + i);
        count_ = count;
    }
    void clear() { resize(0); }                                 // keeps its room

    // Moves those after it down by one, each copied and then destroyed. Does nothing past the end.
    void remove_at(uint32_t index) {                            // inline at 0x195E08, 0x15E744, 0x5DF7EC
        if (index >= count_) return;
        std::destroy_at(data_ + index);
        for (; index + 1 < count_; ++index) {
            new (data_ + index) T(data_[index + 1]);
            std::destroy_at(data_ + index + 1);
        }
        --count_;
    }
    // The first that is equal, or end().
    T* find(const T& value) {                                   // inline at 0x195DFC, 0x2039D0
        T* at = begin();
        while (at != end() && !(*at == value)) ++at;
        return at;
    }
    // Only the first that is equal.
    void remove(const T& value) { remove_at(uint32_t(find(value) - begin())); }   // inline at 0x195DE8, 0x15E71C

 private:
    // The room it has once it can hold an element at `index`: a whole number of steps, or what it has.
    uint32_t room_for(uint32_t index) const { return room_ > index || step_ == 0 ? room_ : (index / step_ + 1) * step_; }

    void copy(const List& other) {
        reserve(other.count_);
        for (const T& value : other) append(value);
    }

    static T& nowhere() {
        alignas(T) static std::byte place[sizeof(T)];
        static T* const element = new (place) T();
        std::destroy_at(element);
        return *new (element) T();
    }

    T* data_ = nullptr;          // +0x00
    uint32_t count_ = 0;         // +0x04
    uint32_t room_ = 0;          // +0x08
    uint32_t step_;              // +0x0C
    bool grows_on_access_;       // +0x10
    // +0x11 not kept, 1 byte: the tag its memory is counted under (docs/startup.md)
    // +0x14 not kept, 4 bytes, the allocator: ours uses new
};

}  // namespace msr

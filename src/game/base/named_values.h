// Values kept by name: a menu widget's properties, a section of a blackboard. docs/named-values.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/list.h"
#include "game/base/memory_stream.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/math/vector3.h"

namespace msr::data { class FileReader; }

namespace msr {

class NamedValues {
 public:
    static constexpr uint32_t k3dsSize = 0x54;
    struct Entry {
        uint32_t id;       // +0x00, the name's hash
        uint32_t place;    // +0x04, of the value among the values
        char kind;         // +0x08, 'b', 'c', 'f', 'i', 's', 'u' or 'v' (docs/named-values.md)
    };

    // @ 0x0057CA80, 0x00194DDC: made empty, and destroyed.

    // Sets the value of that name, added if it isn't there. A value that is there keeps its kind, whatever is written.
    // Text is cut after MemoryStream::kText characters.
    void set(uint32_t id, bool value);                        // @ 0x006BC7DC
    void set(uint32_t id, int32_t value);                     // inline at 0x006A5A4C, 0x004A567C
    void set(uint32_t id, float value);                       // @ 0x006BC88C
    void set(uint32_t id, const char* text);                  // @ 0x0057C8E8
    void set(uint32_t id, const Vector3& value);              // inline at 0x0029CBA0
    // These keep the name itself too.
    void set(const StringId& name, bool value);               // @ 0x00218A3C
    void set(const StringId& name, int32_t value);            // @ 0x006BCCCC, inline at 0x001DB444
    void set(const StringId& name, float value);              // @ 0x001DCE6C
    void set(const StringId& name, const char* text);         // @ 0x001F7B8C
    void set(const StringId& name, const Vector3& value);     // inline at 0x0029CBA0

    void set(const StringId& name, const uint8_t* bytes, uint32_t count);   // inline at 0x001BF7F0
    void set_hash(uint32_t id, uint32_t value);               // inline at 0x001C5428
    void set_hash(const StringId& name, uint32_t value);      // inline at 0x001AB1F8

    // The value of that name if it is there with that kind. If not, `value` stays as it is and the answer is false.
    bool get(uint32_t id, bool* value);                       // these four inline in 0x0013A868 and many more
    bool get(uint32_t id, int32_t* value);
    bool get(uint32_t id, float* value);
    bool get(uint32_t id, String* value);
    bool get(uint32_t id, Vector3* value);                    // inline at 0x005A5E88
    bool get(uint32_t id, std::vector<uint8_t>* value);       // inline at 0x0018D72C
    bool get_hash(uint32_t id, uint32_t* value);              // inline at 0x0024C0F4
    bool get_number(const StringId& name, float* value);      // @ 0x001D988C: a float, or an int made one

    // Copies the other's values into this one, which has none, but not its names.
    void copy_values(const NamedValues& other);               // inline at 0x001C5A30

    // Adds what a file holds. A name that is there already keeps its value, unless `replace`. False, with those before it added,
    // at a kind there isn't; so at the file's end, which spoils the reader.
    bool read(data::FileReader& from, bool replace);          // @ 0x00211D4C

    // Adds them all to `to`, as `read` takes them.
    void write(MemoryStream& to);                             // inline at 0x0024BA84

    const List<Entry>& entries() const { return entries_; }
    const List<StringId>& names() const { return names_; }    // of those set by a StringId
    const Entry* find(uint32_t id) const;                     // @ 0x001D984C, but null when it isn't there
    const MemoryStream& values() const { return values_; }

    // Hands one entry's value to `to.set_property(id, value)`, which has a version for bool, int32_t, float and const String&.
    // Its answer, or false for a kind that has none.
    template <class T>
    bool hand_over(const Entry& entry, T& to) {               // @ 0x0013A868
        switch (entry.kind) {
            case 'b': return hand_over<bool>(entry.id, to);
            case 'i': return hand_over<int32_t>(entry.id, to);
            case 'f': return hand_over<float>(entry.id, to);
            case 's': return hand_over<String>(entry.id, to);
            default: return false;
        }
    }

 private:
    void write_value(const Entry& entry, uint32_t size, MemoryStream& to);
    template <class V, class T>
    bool hand_over(uint32_t id, T& to) {
        V value{};
        get(id, &value);
        return to.set_property(id, value);
    }
    void go_to(uint32_t id, char kind);
    bool go_to_value(uint32_t id, char kind);
    void keep(const StringId& name);                          // @ 0x001D412C

    List<Entry> entries_;                                     // +0x00
    List<StringId> names_;                                    // +0x18
    MemoryStream values_;                                     // +0x30
};

}  // namespace msr

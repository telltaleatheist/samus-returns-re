// What the game remembers, by section and name: the profile, the game now, the checkpoint, the last save. docs/blackboards.md.
#pragma once
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "game/base/named_values.h"
#include "game/base/ordered_table.h"
#include "game/base/pair_list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"

namespace msr::data { class FileReader; }

namespace msr::game {

class Blackboard;
struct Section;

// Sections that are saved in a file of their own.
struct SectionPackage {
    static constexpr uint32_t k3dsSize = 0x58;
    SectionPackage(Blackboard* its, const StringId& called) : owner(its), name(called), ids(kBuckets) {}
    static constexpr uint32_t kBuckets = 11;

    Blackboard* owner;                              // +0x00
    StringId name;                                  // +0x04
    OrderedTable<uint32_t, uint32_t> ids;           // +0x08, of the sections that belong in it, there or not
    PairList<uint32_t, Section*> sections;          // +0x38, those that are there
    bool changed = false;                           // +0x54
};

struct Section {
    static constexpr uint32_t k3dsSize = 0x5C;
    static StringId s_id_name;   // @ 0x00708508, "ID": what a section keeps its own id under
    Section() = default;
    explicit Section(const Section& other);         // @ 0x001C5A30: in no package, and without the names (docs/blackboards.md)

    void set_changed();                             // inline at 0x001C5428
    void write(MemoryStream& to);                   // @ 0x0024BA84, and marks it as unchanged
    // Sets the text unless it is there already.
    void set_text(const StringId& name, const String& text);   // @ 0x001C5710

    SectionPackage* package = nullptr;              // +0x00
    NamedValues values;                             // +0x04
    bool changed = false;                           // +0x58
};

// vtable 0x006CBC20
class Blackboard {
 public:
    static constexpr uint32_t k3dsSize = 0x80;

    Blackboard() = default;                         // @ 0x00114D0C
    virtual ~Blackboard();                          // @ 0x00114E8C
    Blackboard(const Blackboard&) = delete;
    Blackboard& operator=(const Blackboard&) = delete;

    // The section with that id, made if it isn't there. So all that reads or writes a value makes its section, has_value too.
    Section& section(uint32_t id);                  // @ 0x001C5428
    bool has_section(uint32_t id) const;            // @ 0x00143368
    bool has_value(uint32_t id, const StringId& name);          // @ 0x001C53C4
    // The value's letter (docs/named-values.md), or 'n' when there is none.
    char kind_of(uint32_t id, const StringId& name);            // @ 0x0024B3BC

    // Set a value, and mark its section and package as changed, unless the value is there already. Nothing is set while locked.
    void set(uint32_t id, const StringId& name, bool value);              // @ 0x001DB19C
    void set(uint32_t id, const StringId& name, int32_t value);           // @ 0x001DB444
    void set(uint32_t id, uint32_t name, int32_t value);                  // @ 0x006A5A4C
    void set(uint32_t id, uint32_t name, float value);                    // inline at 0x00187008
    void set(uint32_t id, const StringId& name, float value);             // inline at 0x0022ACE4
    void set(uint32_t id, const StringId& name, const Vector3& value);    // inline at 0x0029CBA0
    void set(uint32_t id, const StringId& name, const String& text);      // inline at 0x00335B40
    void set_bits(uint32_t id, const StringId& name, uint32_t value);     // of the kind `u`. Inline at 0x001AB1F8
    // Bytes are always written, and marked as changed.
    void set(uint32_t id, const StringId& name, std::span<const uint8_t> bytes);   // @ 0x001BF7F0

    // The value if it is there with that kind. If not, `value` stays as it is and the answer is false.
    bool get(uint32_t id, const StringId& name, bool* value);             // inline at 0x0022A8AC
    bool get(uint32_t id, const StringId& name, int32_t* value);          // inline at 0x0022A8AC
    bool get(uint32_t id, const StringId& name, float* value);            // @ 0x001DB0F8
    bool get(uint32_t id, const StringId& name, Vector3* value);          // inline at 0x005A5E88
    bool get(uint32_t id, const StringId& name, String* value);           // @ 0x001C5670
    bool get(uint32_t id, const StringId& name, std::vector<uint8_t>* value);   // inline at 0x0018D72C
    bool get_bits(uint32_t id, const StringId& name, uint32_t* value);    // inline at 0x0014C6A8

    void add(uint32_t id, Section* section);        // @ 0x001A4534, which it then owns
    void remove(uint32_t id);                       // @ 0x001A47A8
    void remove_all_but(std::span<const uint32_t> ids);                   // @ 0x0024B5CC
    void clear();                                   // @ 0x001433CC, the packages stay
    void copy_from(const Blackboard* other);        // @ 0x0024B4C0; null just clears
    // Takes over the other's sections: all of them, or those that changed there, with or without those that are missing here.
    enum class Take { kAll, kChangedAndMissing, kChanged };
    void take_from(const Blackboard* other, Take what);                   // @ 0x001A494C
    void set_changed();                             // @ 0x0024B544
    void set_unchanged();                           // each section and package. @ 0x001A4704
    // Where it is saved when it has no packages, and the ending of all its files.
    void set_file(const String& name, const String& ending) { file_ = name, ending_ = ending; }
    // The names of its files, in small letters, each with its package: null for the one file without packages. @ 0x002F769C, 0x002F7614
    std::vector<std::pair<std::string, SectionPackage*>> files() const;
    // The sections of one package, or all of them when there are no packages, written from the stream's start: up to its place are
    // the bytes of a file. docs/blackboards.md, "In a file".
    void write(SectionPackage* package, MemoryStream& to);                // @ 0x0024B964
    // Empties it, and fills it from its files by their names: each package's that is there, up to the first that is damaged. Without packages, or if none
    // of their files is there, from the one it has without them. False when the last one read was damaged, or there was none. @ 0x0024B744
    bool load(const std::function<bool(const std::string& file, std::string* data)>& read_file);
    // Adds the sections of such a file. False for one that is cut off or damaged, and then none is added.
    bool read(data::FileReader& from);              // @ 0x0024C0F4
    void lock(bool locked) { locked_ = locked; }    // inline at 0x00143A1C, 0x0013081C
    bool is_locked() const { return locked_; }

    // A package is made anew each time, also when there is one of that name.
    SectionPackage& add_package(const StringId& name, std::span<const uint32_t> ids);   // @ 0x0024B2C4
    // Where the sections go that no package names. Made if it isn't there.
    void set_default_package(const StringId& name);  // @ 0x0024B420

 private:
    std::string file_of(const char* name) const;   // with the ending, in small letters
    SectionPackage& make_package(const StringId& name);   // @ 0x0024B060
    void remove_at(uint32_t index);                 // @ 0x001A47F8
    template <class Name, class V>
    void set_number(uint32_t id, const Name& name, V value);

    PairList<uint32_t, Section*> sections_;         // +0x04
    OrderedTable<StringId, SectionPackage*> packages_{SectionPackage::kBuckets};   // +0x20
    SectionPackage* default_package_ = nullptr;     // +0x50
    String file_{""};                               // +0x54, where it is saved without packages
    String ending_{""};                             // +0x68, of its files' names
    bool locked_ = false;                           // +0x7C
};

}  // namespace msr::game

// What an actor file (.bmsad) says of a creature, a door or an item: the parts it is made of, and what each part is told.
// docs/actor-files.md.
#pragma once
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "game/base/list.h"
#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/data/pack_files.h"
#include "game/reflection/class.h"
#include "game/world/actor_actions.h"

namespace msr::data { class FileReader; }

namespace msr::game {

struct PartCall;

// A call of a function by name, for a part of an entity.
struct FunctionCall {
    static constexpr uint32_t k3dsSize = 0x34;
    StringId part;                     // +0x00
    StringId function;                 // +0x04
    MemoryStream arguments;            // +0x08, their values alone, one after another
    const PartCall* from = nullptr;    // +0x2C
    bool m30 = false;                  // +0x30, 1 in those from a file
};

// What a part is told when an entity is made with it. It stays where it is made: `call` points back to it.
struct PartCall {
    static constexpr uint32_t k3dsSize = 0x44;
    PartCall() = default;                                      // inline at 0x001E20A0
    PartCall(const PartCall&) = delete;
    void read(data::FileReader& from, const StringId& part);   // @ 0x001F3A84

    StringId name;                             // +0x00
    std::unique_ptr<NamedValues> arguments;    // +0x04
    bool lasts = false;                        // +0x08: one out of the store of entities isn't told it again
    bool skipped = false;                      // +0x09, by the maker of entities (0x1A8290)
    uint32_t start = 0;                        // +0x0C, of `call`'s arguments
    FunctionCall call;                         // +0x10
};

// One part, and its class's settings. A part that has some of its own derives from this. vtable 0x006D3314
class CCharClassComponent : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0079C224
    static void declare(Declare<CCharClassComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    void read(data::FileReader& from);                     // @ 0x001E20A0
    // vtable +0x14: its settings by name, and what else its class keeps in the file. One that the class doesn't have, or not of that
    // type, is passed over. @ 0x0035DBAC
    virtual void read_settings(data::FileReader& from);
    // vtable +0x18: once that is read. Only what is ported does something here (docs/actor-files.md). @ 0x0035DF88
    virtual void after_reading() {}

    StringId name;                     // +0x08
    StringId component;                // +0x0C, the class of the part itself
    float interval = 0;                // +0x10, 1 over the file's number; 0 and -1 stay
    int32_t m14 = 0;                   // +0x14
    std::deque<PartCall> calls;        // +0x18, a list in the original
};

// vtable 0x006CBB0C
class CCharClass : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x120;
    static CClass s_class;   // @ 0x0079C198
    static void declare(Declare<CCharClass>& d);
    const CClass* get_class() const override { return &s_class; }

    CCharClass() = default;                                // @ 0x00248FD0
    ~CCharClass() override;
    // Reads the whole file (docs/actor-files.md). FIX (A): false for a damaged file. @ 0x001C471C
    bool read(data::Bytes file);

    std::vector<std::unique_ptr<CCharClassComponent>> parts;   // +0x08, a chain in the original
    std::vector<StringId> sounds;                              // +0x20, a chain in the original; their files (.wav)
    StringId name;                     // +0x38
    String model;                      // +0x3C
    int32_t users = 0;                 // +0x50
    OrderedTable<StringId, ActionGroup*> groups{11};           // +0x54
    List<StringId> needs;              // +0x84, the actor files read along with it
    List<StringId> m9C;                // +0x9C
    // +0xB4 not kept, 48 bytes: a table by name that the file doesn't fill
    // After the comma: where an entity keeps a copy (0x1D662C).
    bool mE4 = false;                  // +0xE4
    float mE8 = -1.0f;                 // +0xE8, +0x11C
    float mEC = 0;                     // +0xEC, +0xC0
    float mF0 = 0;                     // +0xF0, +0xC4
    float scale = 1.0f;                // +0xF4, +0xB0 and the two after it: along x, y and z
    float mF8 = 0;                     // +0xF8, +0xC8
    Vector3 mFC{0, 0, 0};              // +0xFC, +0xCC
    float m108 = 0;                    // +0x108, +0xD8 and +0xDC
    int32_t stored = 1;                // +0x10C, so many of them
    int32_t m110 = 0;                  // +0x110
    bool is_stored = false;            // +0x114, its entities are made ahead (entity_store.h)
    bool m115 = false;                 // +0x115
    bool m116 = false;                 // +0x116
    bool not_enemy = true;             // +0x118, 4 bytes: the file's word isn't "Enemies"
    bool m_ai_goes_on = false;         // +0x11C, while the player holds a creature
};

}  // namespace msr::game

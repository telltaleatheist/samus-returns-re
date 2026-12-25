// What an actor file (.bmsad) says that the thing can do: its actions, in sets, in groups. docs/actor-files.md.
#pragma once
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "game/base/named_values.h"
#include "game/base/ordered_table.h"
#include "game/base/string_id.h"
#include "game/world/shared_animations.h"

namespace msr::data { class FileReader; }

namespace msr::game {

struct ActionSet;
struct ActionGroup;

// A function that an action calls, or a group. A group's times are 0 in all the cartridge's files, as none has a call.
struct ActionCall {
    static constexpr uint32_t k3dsSize = 0x20;
    struct Span {
        static constexpr uint32_t k3dsSize = 0x0C;
        int32_t first = 0;                         // +0x00, a frame
        int32_t last = 0;                          // +0x04
        std::unique_ptr<NamedValues> arguments;    // +0x08
        void read(data::FileReader& from);         // @ 0x001F14E0
    };
    ActionCall() = default;            // @ 0x001F8048
    ActionCall(const ActionCall&) = delete;
    // frames: how long the action is. @ 0x001F7DB0
    void read(data::FileReader& from, int32_t frames);

    StringId name;                     // +0x00
    std::vector<Span> spans;           // +0x04, a list in the original
    bool whole = false;                // +0x1C: it has no span, or a single one as long as the action
};

// Something that happens in a frame of an action. Its class's vtable is 0x006CBCC0, that of the next 0x006CE124; ours needs none.
struct ActionEvent {
    static constexpr uint32_t k3dsSize = 0x14;
    void read(data::FileReader& from);             // @ 0x0020291C

    int16_t kind = -1;                             // +0x04
    std::unique_ptr<NamedValues> arguments;        // +0x08
    uint32_t frame = 0;                            // +0x0C
    bool m10 = false;                              // +0x10
};

// Something of an action that has no frame.
struct ActionNote {
    static constexpr uint32_t k3dsSize = 0x0C;
    void read(data::FileReader& from);             // @ 0x00203C4C

    int16_t kind = -1;                             // +0x04
    std::unique_ptr<NamedValues> arguments;        // +0x08
};

struct ActionAnimation {
    static constexpr uint32_t k3dsSize = 4;
    KeptAnimation* animation = nullptr;            // +0x00, null when it couldn't be loaded, and when another actor's file brings it
    StringId file;                                 // ours alone: its file
};

struct Action {
    static constexpr uint32_t k3dsSize = 0xF8;
    static constexpr float kFrame = 1.0f / 30;     // at 0x001F8C4C
    enum Kind : uint8_t { kRepeats = 1, kStays = 2 };   // at its end it goes round, or nothing follows
    // It may move the whole creature, or turn it; the one after it doesn't pass over; its model's joints step at once; its model steps though hidden.
    enum Flag : uint32_t { kMovesIt = 0x04, kTurnsIt = 0x08, kNextAtOnce = 0x10, kStepsJoints = 0x20, kStepsHidden = 0x80 };

    explicit Action(uint32_t animations) : animations(animations) {}   // @ 0x001F905C
    ~Action();                                     // @ 0x00592094
    Action(const Action&) = delete;
    // An action that stands behind its 8 bytes of numbers. actor: the name of the actor file. @ 0x001E84B4, with 0x001F8800
    static std::unique_ptr<Action> read(data::FileReader& from, ActionSet* set, const StringId& actor);

    ActionSet* set = nullptr;                      // +0x00
    uint8_t m04 = 0;                               // +0x04, a Kind or 0: 1 with flag 1, else 2 with flag 2
    int32_t m08 = 0;                               // +0x08: one with a smaller number doesn't take its place
    uint32_t frames = 0;                           // +0x0C
    float seconds = 0;                             // +0x10
    float m14 = 0.12f;                             // +0x14, seconds to pass over to it in
    float m18 = -1.0f;                             // +0x18, the same to the one that follows
    uint32_t flags = 0;                            // +0x1C; 0x40: another actor's file brings its animations
    StringId name;                                 // +0x20
    StringId m24;                                  // +0x24, the action that follows, or empty
    StringId actor;                                // +0x28
    std::deque<ActionCall> calls;                  // +0x2C, a list in the original
    OrderedTable<StringId, ActionAnimation> animations;   // +0x44: "Default", and others for instance for aiming up
    // +0x74 not kept, 36 bytes: the store the table's nodes come from
    std::vector<std::vector<ActionEvent>> events;  // +0x98, by their frame; lists of pointers in the original
    std::vector<ActionNote> notes[3];              // +0xB0, +0xC8 and +0xE0, lists in the original: it starts, is cut short, ends

    // The animation it has then, null for none. @ 0x002184F0
    KeptAnimation* animation(const StringId& when) const;
    // What it calls by that name in that frame, or its group does; null for nothing. @ 0x001BE5EC, with 0x001BE10C
    const ActionCall::Span* call(const StringId& name, int32_t frame) const;
    NamedValues* arguments(const StringId& name, int32_t frame) const;   // of that, or null. @ 0x001D9CFC

 private:
    static constexpr uint32_t kShared = 0x40;
    SharedAnimations::Key shared(const StringId& when) const;
    // One that is there already stays. @ 0x00209DBC
    void add_animation(const StringId& name, const char* file);
};

// The actions for the whole body, or for its upper or lower half.
struct ActionSet {
    static constexpr uint32_t k3dsSize = 0x5C;
    ActionSet(const StringId& name, int32_t count, ActionGroup* group);   // @ 0x001F794C
    ~ActionSet();
    ActionSet(const ActionSet&) = delete;

    // The action of that name. In a `place` that has a name, the one with that before its own goes first. @ 0x001FAD18, with 0x001D83B0
    const Action* find(const StringId& name, uint32_t place) const;

    OrderedTable<StringId, Action*> actions;       // +0x00; in the original the action lies in the table's node
    // +0x30 not kept, 36 bytes: the store its nodes come from, as many as the file says
    StringId name;                                 // +0x54
    ActionGroup* group;                            // +0x58
};

struct ActionGroup {
    static constexpr uint32_t k3dsSize = 0x4C;
    explicit ActionGroup(const StringId& name) : name(name) {}   // @ 0x001E05F4
    ~ActionGroup();
    ActionGroup(const ActionGroup&) = delete;
    // What follows its name in the file. A group that is there already gets more this way. Inline at 0x001C471C
    void read(data::FileReader& from, const StringId& actor);

    OrderedTable<StringId, ActionSet*> sets{3};    // +0x00
    StringId name;                                 // +0x30
    std::deque<ActionCall> calls;                  // +0x34, a list in the original

 private:
    // The one with that name, made if it isn't there. @ 0x001E0428
    ActionSet* set_named(const StringId& name, int32_t count);
};

}  // namespace msr::game

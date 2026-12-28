// What Samus takes by touching it: an ability, a tank. docs/items.md.
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/sound/sound_id.h"
#include "game/world/component.h"

namespace msr::game {

enum class BlockKind : uint8_t;
struct Block;

// vtable 0x006D2484.
class CPickableComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x58;
    static CClass s_class;   // @ 0x007918F8
    static void declare(Declare<CPickableComponent>& d);             // @ 0x003471B8
    const CClass* get_class() const override { return &s_class; }

    CPickableComponent() = default;                                  // @ 0x00347630
    void set_params(MemoryStream& given) override;                   // @ 0x00347574
    void renew() override;                                           // @ 0x003470EC
    void put_away() override;                                        // @ 0x00347120
    void step(float delta) override;                                 // @ 0x00347248
    int32_t call(FunctionCall& given) override;                      // @ 0x00347510
    virtual void show_taken();                                       // vtable +0x80, its effect. @ 0x00347474
    virtual void taken(CEntity& by);                                 // vtable +0x88. @ 0x00346D18
    virtual void go();                                               // vtable +0x8C. @ 0x001D71D0

    StringId m_script_function;                      // +0x30, "Name.Function", told who took it
    // +0x34 not kept, 4 bytes: a second one, which no function of the class reads
    float m_living_time = -1.0f;                     // +0x38, seconds until it is gone, fading in the last; 0 or less: it stays
    StringId m_effect;                               // +0x3C
    sound::SoundId m_hums = 0;                       // +0x40
    // +0x48 not kept, 8 bytes: an object and its function that says whether it may be taken; nothing ported sets it
    // +0x50 not kept, 8 bytes: the same, told that it was taken

 protected:
    void fade_out();                                                 // its sound. @ 0x00346EB8
    void show_whole(float alpha);                                    // how much is seen of it. In 0x00347120 and 0x00347248
};

// An item for whoever plays: so much of something among her items, or of a value of one of her parts. vtable 0x006D7498
class CPickableItemComponent : public CPickableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xDC;
    static CClass s_class;   // @ 0x00791984
    static void declare(Declare<CPickableItemComponent>& d);         // @ 0x003AD210
    const CClass* get_class() const override { return &s_class; }

    enum class Other : int32_t { kNone = 0, kAsMuch = 1, kFull = 2, kCustom = 3 };   // what m_other gets

    CPickableItemComponent() = default;                              // @ 0x003ADD68
    void set_scenario_params(MemoryStream& given) override;          // @ 0x003AD2F8
    void pre_begin_play() override;                                  // @ 0x003ACE04
    void begin_play() override;                                      // @ 0x003ADA14
    void renew() override;                                           // @ 0x003AD074
    void entered(ScenarioEntities& to) override;                     // @ 0x003AD4AC
    void left(ScenarioEntities& from) override;                      // @ 0x003AD860
    void player_is_reset(Blackboard& kept) override;                 // @ 0x003AD58C
    void step(float delta) override;                                 // @ 0x003AD968
    int32_t call(FunctionCall& given) override;                      // @ 0x003ADA34
    void taken(CEntity& by) override;                                // @ 0x003AC5DC
    void go() override {}                                            // @ 0x003AD20C

    bool player_has_it() const;                                      // @ 0x003AD8A8
    void give_once();                                                // @ 0x003AD060
    void uncover();                                                  // the block before it broke. @ 0x001ABD74
    virtual void give_and_go();                                      // vtable +0x94. @ 0x003ACFDC, and in 0x003AD968

    StringId m_item;                                 // +0x58, or the value's name
    float m_amount = 0;                              // +0x5C
    float m_custom = -1.0f;                          // +0x60
    Other m_kind = Other::kNone;                     // +0x64
    StringId m_other;                                // +0x68, a second item or value
    StringId m_part;                                 // +0x6C, of the player's; "": it is among her items
    String m_text;                                   // +0x70, a key
    String m_function;                               // +0x84, of a script, told who took it
    bool m_is_ability = true;                        // +0x98
    // +0x9C not kept, 20 bytes: the text's key up to its last blank
    bool m_is_item = true;                           // +0xB0, m_part is ""
    // +0xB1 not kept, 1 byte: m_function isn't ""
    // +0xB2 not kept, 1 byte: the text's key says "Beam"
    float m_waits = 0;                               // +0xB4, seconds until it can be taken
    BlockKind m_hidden_by{};                         // +0xB8, the block before it; kUndefined: none
    StringId m_cover;                                // +0xBC, the scenery before that
    Block* m_block = nullptr;                        // +0xC0
    // +0xC4 not kept, 4 bytes: the block's group, which it knows itself
    bool m_was_taken = false;                        // +0xC8
    StringId m_kept_as;                              // +0xCC, "entity_NAME_enabled": what the blackboard has it under once it was taken
    // +0xD0 not kept, 4 bytes: a name for how many of them were taken, which no function of the class reads
    bool m_marks_itself = false;                     // +0xD4, an ability that is kept under m_kept_as too
    bool m_has_message = true;                       // +0xD5
    bool m_was_given = false;                        // +0xD6
    float m_seconds = 0;                             // +0xD8, since it is there

 private:
    void take_item(MemoryStream& given);                             // "SetCustomParams". @ 0x003AD090, 0x003ADBB0
    bool is_kept_by_having_it() const;                               // an ability that needs no mark on the blackboard
    void give();                                                     // @ 0x003AC77C
    void vanish();                                                   // the same two's end
    void stop_hiding();                                              // it is none of the level's hidden ones. @ 0x0059DC24
};

// A suit. It stays until its script says that it is over, for the cutscene in which she puts it on. vtable 0x006D7538
class CPickableSuitComponent : public CPickableItemComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xDC;
    static CClass s_class;   // @ 0x00791A9C
    static void declare(Declare<CPickableSuitComponent>& d);         // @ 0x003ADFE4
    const CClass* get_class() const override { return &s_class; }

    void give_and_go() override;                                     // @ 0x003ADF48
    virtual bool item_ends();                                        // "OnItemEnd". vtable +0x98. @ 0x003AE070
};

// The Spring Ball, which lies where Arachnus was beaten. vtable 0x006DD554
class CPickableSpringBallComponent : public CPickableItemComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xDC;
    static CClass s_class;   // @ 0x00791A10
    static void declare(Declare<CPickableSpringBallComponent>&) {}   // @ 0x0041A92C
    const CClass* get_class() const override { return &s_class; }

    void player_is_reset(Blackboard& kept) override;                 // @ 0x0041A930
};

}  // namespace msr::game

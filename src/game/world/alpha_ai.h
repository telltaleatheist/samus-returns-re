// The AI of an Alpha Metroid, and of the newborn, the first that Samus meets. docs/alpha.md.
#pragma once
#include <array>
#include <cstdint>

#include "game/base/list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/collision/contact.h"
#include "game/math/matrix.h"
#include "game/sound/sound_id.h"
#include "game/world/aerial_ramming.h"
#include "game/world/boss_ai.h"
#include "game/world/electric_mines.h"
#include "game/world/nav_mesh.h"

namespace msr::game {

class MetroidFactors;

// What Alphas and Gammas share. vtable 0x006DE26C
class CCharClassBaseAlphaAIComponent : public CCharClassBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1C0;
    static CClass s_class;   // @ 0x00781D18
    static void declare(Declare<CCharClassBaseAlphaAIComponent>& d);   // @ 0x0042C19C
    const CClass* get_class() const override { return &s_class; }

    CCharClassBaseAlphaAIComponent() = default;                      // @ 0x0042C40C

    StringId m_mine{"alphaelectricmine"};            // +0x194, the actor of its electric mines
    Vector3 m_mine_offset{0, 0, 0};                  // +0x198
    float m_mines_most_pause = 1.0f;                 // +0x1A4, seconds from one mine to the next
    float m_mines_most_distance = 300.0f;            // +0x1A8
    float m_mines_least_distance = 150.0f;           // +0x1AC
    StringId m_mines_effect{""};                     // +0x1B0
    float m_mines_apart = 80.0f;                     // +0x1B4, of the same throw
    float m_ram_wall_distance = 300.0f;              // +0x1B8
    float m_ram_slope_distance = 150.0f;             // +0x1BC

 protected:
    static Bounds3 with_margin(Bounds3 box, const CEntity& own, const Vector3& margin);   // so much around its place is in it too. In 0x005C1C54, 0x005C1EA4
};

// vtable 0x006DB100
class CCharClassAlphaAIComponent : public CCharClassBaseAlphaAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x5B8;
    static CClass s_class;   // @ 0x00781AEC
    static void declare(Declare<CCharClassAlphaAIComponent>& d);     // @ 0x003E56F4
    const CClass* get_class() const override { return &s_class; }

    void set_defaults() override;                                    // in the constructor. @ 0x003E7648
    void after_reading() override;                                   // @ 0x003E56DC
    void name_death_cameras() override;                              // @ 0x003E5CD8
    void add_presets() override { m_presets += 3; }                  // @ 0x003E5654
    void add_attacks() override;                                     // @ 0x003E6AD0, with 0x003E5E04, 0x003E6C44, 0x003E60B0 and 0x003E6200
    float preset_from(int32_t preset) const override { return preset == 1 ? 0.66f : preset == 2 ? 0.33f : 0.0f; }   // in 0x003E5654
    Bounds3 fight_box(const CEntity& own) const override;            // @ 0x005C1C54
    Struck struck(const CEntity& own) const override;                // @ 0x005C1C20

    enum class Type : int32_t { kUnknown = 0, kNewborn = 1, kNormal = 2, kEvolved = 3 };

    Type m_type = Type::kNormal;                     // +0x1C0
    float m_stagger = 500.0f;                        // +0x1C4, how fast a missile throws it back
    float m_death_impulse = 0;                       // +0x1C8
    float m_frozen_for = 10.0f;                      // +0x1CC, seconds
    float m_frozen_speed = 0.5f;                     // +0x1D0, a share of its own
    float m_frozen_charged_for = 10.0f;              // +0x1D4, the same after a charged shot
    float m_frozen_charged_speed = 0.5f;             // +0x1D8
    float m_frozen_charged_damage = 250.0f;          // +0x1DC, at most, until it is free
    Vector3 m_fight_box{0, 0, 0};                    // +0x1E0
    StringId m_death_camera{""};                     // +0x1EC
    StringId m_death_close_camera{""};               // +0x1F0
    float m_hit_speed_chance = 0;                    // +0x1F4, that a hit has it go faster for a time
    float m_hit_speed = 2.0f;                        // +0x1F8, so many times
    float m_hit_speed_for = 0.56f;                   // +0x1FC, seconds
    StringId m_hit_speed_curve{""};                  // +0x200
    StringId m_plasma_effect{""};                    // +0x204
    StringId m_missile_plasma_effect{""};            // +0x208
    float m_mines_after = 2.5f;                      // +0x20C, seconds since its last attack
    CCharClassAerialRammingAttack m_ram;             // +0x210
    CCharClassAlphaTripleAerialRammingAttack m_triple_ram;   // +0x2FC
    CCharClassAlphaElectricMinesAttack m_mines_attack;   // +0x3F0
    CCharClassAlphaGiantElectricMineAttack m_giant_mine;   // +0x48C, for an Evolved one alone
    CCharClassAlphaSingleElectricMinesAttack m_single_mines;   // +0x52C
};

// So many times its usual speed for a time, after a hit; it comes and goes along a curve.
struct HitSpeed {
    void begins(float times, float seconds) { m_wanted = times, m_left = m_for = seconds; }
    void step(float delta, float most, const char* curve);           // @ 0x0030B9F4, 0x00313468

    float m_now = 1.0f;                              // an Alpha's +0xD0C, a Gamma's +0xD90
    float m_wanted = 1.0f;                           // +0xD10, +0xD94
    float m_left = 0;                                // +0xD14, +0xD98, seconds
    float m_for = 0;                                 // +0xD18, +0xD9C
};

// vtable 0x006D5A08
class CBaseAlphaAIComponent : public CBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xCC4;
    static CClass s_class;   // @ 0x00781A60
    static void declare(Declare<CBaseAlphaAIComponent>& d);          // @ 0x0039092C
    const CClass* get_class() const override { return &s_class; }

    CBaseAlphaAIComponent() { m_tells_point = false; }               // @ 0x00391D58
    void renew() override;                                           // @ 0x00390808
    void step(float delta) override;                                 // @ 0x00391AC0

    static CEntity* make_mine(const StringId& actor);                // null without such an actor. In 0x003909E0 and 0x004375F4
    std::optional<float> camera_floor() const override;              // where its giant mine is, if that is lower. @ 0x005BA564
    void add_mine_path(float preset, const char* path);              // of the level, where it leaves mines. @ 0x0039144C
    CAerialRammingAttack::She where_she_is() const;                  // she hangs, or she stands on a slope or near to a wall. @ 0x003916E4

    // The mines that it leaves while one of its attacks has it do so: up to three close together, then the next ones after a time or a way. docs/alpha.md, "The mines"
    void start_mines(int32_t first);                                 // `first`: so many of the three are passed over; below 0: by chance. @ 0x003913FC
    void stop_mines();                                               // @ 0x00390DD8
    void step_mines(float delta);                                    // in 0x00391AC0
    // A hit that its lightning keeps off: sparks fly where it met it, along with its body, and lightning runs about a missile. False: there were no sparks. The ends of 0x0030CA44 and 0x003141A8
    bool show_kept_off(const Hit& hit, const StringId& sparks, const StringId& on_missile, bool with_sparks) const;
    virtual const List<String>& mine_paths() const;                  // its preset's. vtable +0x1B8. @ 0x005BA5B8

    float m_mine_distance = 260.0f;                  // +0xA84, from the last mine, for the next ones
    float m_mines_charge_for = 0.3f;                 // +0xA88, seconds that it shows that it will leave some
    bool m_leaves_mines = false;                     // +0xA8C
    float m_since_mine = 0;                          // +0xA90, seconds
    float m_mine_in = 0;                             // +0xA94, seconds left
    int32_t m_mine = 0;                              // +0xA98, which of the three comes next
    int32_t m_mine_first = -1;                       // +0xA9C, that start_mines asked for
    int32_t m_mine_first_before = 0;                 // +0xAA0, which was the first the last time
    Vector3 m_mine_at{0, 0, 0};                      // +0xAA4, where the last one came out
    uint32_t m_mines_left = 0;                       // +0xAB0, how many of these there are
    std::array<EntityHandle, 3> m_mines;             // +0xAB4, of this time
    List<List<String>> m_mine_paths;                 // +0xAC0, for each preset; the original has room for 3 presets with 8 names each
    EntityHandle m_giant_mine;                       // +0xCB0, that it left
    bool m_shows_mine = false;                       // +0xCB4, the camera has that in view, and the way back up from there
    float m_mine_low = 0;                            // +0xCB8, as far down as this
    CAerialRammingAttack::She m_she = CAerialRammingAttack::She::kInTheOpen;   // +0xCBC, where Samus is, for its ram
    // +0xCC0 not kept, 4 bytes: its settings once more

 protected:
    void find_ground(Touch& ground, float down);     // under it, on the layer of the level's walls, and its path along that when it is another. In 0x0030BF84, 0x00313A94
    void throw_away(const Hit& hit, float fast);     // the way the shot flew, or away from its target. In 0x0030BE64, 0x003138FC
    void throw_by(const Hit& hit, float fast);       // the way the shot flew, whether it says one or not. In 0x0030C4D0, 0x0030CA44, 0x003141A8
    // Whether it could go on along one of its paths, from where it is, for as long as it is faster after a hit. In 0x0030CA44, 0x003141A8
    bool has_room_ahead(float times, float seconds) const;
    // Whether a hit has it dodge, by that chance, so many times as fast for that time: while it follows a path that goes on straight for long enough, and isn't faster already. In 0x0030C4D0, 0x003141A8
    bool may_dodge(const HitSpeed& speed, float chance, float times, float seconds) const;
    bool start_its(const char* name, const char* tag, uint32_t flags) const;   // or the action that the one at play says instead, with that tag
    void call_script(const char* function) const;    // of its own script, if it has one
    DrawnModel* drawn_model() const;                 // null without one
    static constexpr float kThrownFor = 0.77f;       // seconds more, after a Super Missile
    // Of the damage, by the weapon, for a part of it that can be hurt; while Samus holds it, for any. @ 0x0030B218, 0x00312728
    float factor(const MetroidFactors& all, const Hit& hit, bool in_mouth) const;

 private:
    const CCharClassBaseAlphaAIComponent& settings() const { return *static_cast<const CCharClassBaseAlphaAIComponent*>(own()); }
    void plan_mine(float seconds, bool the_first);                   // @ 0x0039158C
    void follow_giant_mine(float delta);                             // in 0x00391AC0
    void leave_mine();                                               // it falls from there. @ 0x003909E0
};

// An arena of two or more layers one before the other, of which a level's script tells the shapes and the paths, by number: Samus goes from one to another, and it follows her. docs/alpha.md, "Arenas of several layers"
struct ArenaLayers {
    static constexpr uint32_t kRoom = 2;             // as many as the original has room for

    bool any() const { return m_shapes.size() > 1; }
    bool is_in_other() const { return any() && m_now != m_own; }     // than the one that it is to be in
    int32_t at(const Vector3& place, int32_t before) const;          // -1: in none. `before`: that one is asked first
    void step(float delta, const CEntity& own, bool fights);         // @ 0x0030A830
    bool may_attack() const;                         // it has been where it is to be for more than a second, and Samus is there too. @ 0x0030BD28
    const List<String>* of_now(const List<List<String>>& paths) const;   // null when there are no layers

    List<const Polygon*> m_shapes;                   // +0xD48, the level's
    int32_t m_next = 0;                              // +0xD54, that it is told to go to; -1 when it has come there, and she too
    int32_t m_now = 0;                               // +0xD58, that it is to be in
    float m_here_for = 0;                            // +0xD5C, seconds that it has been there
    int32_t m_own = -1;                              // +0xD60, where it is
    int32_t m_hers = -1;                             // +0xD64, where Samus is
    List<List<String>> m_paths;                      // +0xD68, by the layer; the original has room for 8 names for each, as in the next two
    List<List<String>> m_mine_paths;                 // +0xEB4
    List<List<String>> m_idle_paths;                 // +0x1000
};

// The Ice Beam makes it slower, a charged shot more so; a Super Missile throws it. docs/alpha.md. vtable 0x006D0000
class CAlphaAIComponent : public CBaseAlphaAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x14B4;
    static CClass s_class;   // @ 0x007819C4
    static void declare(Declare<CAlphaAIComponent>& d);              // @ 0x0030AF10
    const CClass* get_class() const override { return &s_class; }

    CAlphaAIComponent() = default;                                   // @ 0x0030D97C
    void renew() override;                                           // @ 0x0030A434
    void put_away() override;                                        // @ 0x0030A658
    void begin_play() override;                                      // @ 0x0030D5C0
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x0030D780
    void step(float delta) override;                                 // the ground under it, and its path along that. @ 0x0030BF84
    bool goes_by_motion_speed() const override;                      // while it flies. @ 0x005AD820
    HitResult met_hit(Hit& hit) override;                            // @ 0x0030CA44
    void died(const Hit& hit) override;                              // it is thrown away from her. A newborn's message goes, and its ice. @ 0x0030BE64
    void countered(CEntity& by) override;                            // the message of a newborn goes, and its ram counts as over. @ 0x0030A10C
    bool may_be_held(const Grab&, const CEntity&) const override { return true; }   // @ 0x005AD90C, 0x005AD920
    void hold_ends() override;                                       // it is turned around. @ 0x0030D8BC
    void fight_changed() override;                                   // a newborn's teaches the player to strike back, until that was done. @ 0x0030A5AC
    // Ice makes it slower. It may dodge, by a chance. A missile throws it back, where its action lets it, and so does the shot that freezes it. @ 0x0030C4D0
    void was_hurt(const Hit& hit) override;
    float speed_factor() const override;                             // by its ice, and faster after a hit. @ 0x005AD888
    void order_attacks(AttackAsked& asked, int32_t preset, bool) const override { order_varied(asked, preset, 2, 4); }   // @ 0x0030B7FC
    bool can_be_blocked() const override { return true; }            // @ 0x005AD79C
    const Touch* ground_touch() const override { return &m_ground; }   // @ 0x005AD914
    const List<String>& paths_of_preset() const override;            // its layer's, where it has some, and so the next two. @ 0x005AD7E0
    const List<String>& idle_paths() const override;                 // @ 0x005AD7A4
    const List<String>& mine_paths() const override;                 // @ 0x005AD8C8
    bool changes_layer() const override { return m_layers.any() && m_layers.m_now == m_layers.m_own && m_layers.m_next != -1; }   // @ 0x005AD84C

    void set_layer_shape(float layer, const char* name);             // vtable +0x1BC. @ 0x0030B814
    void add_layer_path(float layer, const char* name);              // vtable +0x1C4. @ 0x0030BB3C
    void add_layer_mine_path(float layer, const char* name);         // @ 0x0030BD74
    void add_layer_idle_path(float layer, const char* name);         // @ 0x0030BC34

    enum class Frozen : int32_t { kNot = 0, kByShot = 1, kByCharged = 2 };

    float m_frozen_left = 0;                         // +0xCC4, seconds
    float m_frozen_damage = 0;                       // +0xCC8, that it took since a charged shot
    Frozen m_frozen = Frozen::kNot;                  // +0xCCC
    // +0xCD0 not kept, 4 bytes: its settings once more
    Touch m_ground;                                  // +0xCD4, under it, however far down
    HitSpeed m_speed;                                // +0xD0C
    const NavFloors* m_floors = nullptr;             // +0xD1C, of its spawn group, or null
    int32_t m_own_floor = -1;                        // +0xD20, the one of those that it is over
    int32_t m_her_floor = -1;                        // +0xD24, and that Samus is over
    bool m_uses_group_edges = true;                  // +0xD28
    float m_thrown_for = 0;                          // +0xD2C, seconds until a Super Missile can throw it again
    // +0xD30 not kept, 4 bytes: the number of the material that ice colors
    float m_own_color[4] = {1, 1, 1, 1};             // +0xD34, that it has without ice
    bool m_attacks_now = false;                      // +0xD44, once the one that it is at has ended
    ArenaLayers m_layers;                            // +0xD48
    sound::SoundId m_ice_sound = 0;                  // +0x114C, while a charged shot's ice holds it
    bool m_mines_if_hanging = true;                  // +0x1154, it may leave some while Samus hangs where it can't get
    bool m_was_countered = false;                    // +0x1155
    CAlphaAerialRammingAttack m_ram;                 // +0x1158
    CAlphaTripleAerialRammingAttack m_triple_ram;    // +0x12D0
    CAlphaElectricMinesAttack m_mines_attack;        // +0x1450
    CAlphaGiantElectricMineAttack m_giant_mine_attack;   // +0x1470
    CAlphaSingleElectricMinesAttack m_single_mines;  // +0x1494

 protected:
    void step_after_hits(float delta);               // its ice, its speed and how it was thrown. In 0x0030BF84
    void preset_changed() override;                  // with its second preset it goes to the other layer. @ 0x0030B9AC

 private:
    bool is_newborn() const;
    const CCharClassAlphaAIComponent& settings() const { return *static_cast<const CCharClassAlphaAIComponent*>(own()); }
    void freeze(bool by_charged);                    // @ 0x0030A1B4
    void thaw();                                     // @ 0x00309F34
    void show_ice();                                 // @ 0x0030A71C
    void cry_at(float pitch) const;                  // in the two before
    void thrown_by_super_missile(const Hit& hit);    // in 0x0030CA44
    void find_floors();                              // in 0x0030BF84
};

}  // namespace msr::game

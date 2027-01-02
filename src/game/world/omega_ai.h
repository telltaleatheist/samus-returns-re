// The AI of an Omega Metroid. docs/omega.md.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "game/base/string_id.h"
#include "game/world/ai_attack_component.h"
#include "game/world/boss_ai.h"
#include "game/world/omega_attacks.h"
#include "game/world/omega_plasma.h"
#include "game/world/omega_pool_light.h"
#include "game/world/omega_stalactites.h"

namespace msr::game {

// vtable 0x006DB2A8
class CCharClassOmegaAIComponent : public CCharClassBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x804;
    static CClass s_class;   // @ 0x00788E20
    static void declare(Declare<CCharClassOmegaAIComponent>& d);     // @ 0x003EC194
    CCharClassOmegaAIComponent() { m_follows = Follows::kGround; }   // @ 0x003EEE44
    const CClass* get_class() const override { return &s_class; }

    // Not kept: a flag at +0x84 that is on, which nothing found reads. @ 0x003EBF84
    void after_reading() override;
    void name_death_cameras() override;                              // @ 0x003ED1D4
    void add_presets() override { m_presets += 2; }                  // it fights another way once it is hurt enough. @ 0x003EBAA8
    void add_attacks() override;                                     // the same for both ways to fight. @ 0x003ECA98
    float preset_from(int32_t preset) const override { return preset == 1 ? 0.66f : 0.0f; }   // in 0x003EBAA8
    StringId turn_action(const CEntity& own) const override;         // near to her one that is an attack. @ 0x005C2244
    bool ignores(const CEntity& own, const Hit& hit) const override;   // @ 0x005C232C
    Bounds3 fight_box(const CEntity& own) const override;            // while stalactites fall with 800 above it and below. @ 0x005C2428
    ElectrifiedReaction reaction_to_armor(const Hit& hit) const override;   // its plasma doesn't throw it. @ 0x005C25A4

    float m_shell_recovers_after = 0;                // +0x194, seconds without it
    float m_shell_recovers_at = 0;                   // +0x198, so much harm since it broke
    float m_shell_life = 0;                          // +0x19C
    StringId m_death_camera;                         // +0x1A0
    StringId m_death_close_camera;                   // +0x1A4
    StringId m_stalactite;                           // +0x1A8, an actor's name
    bool m_is_evolved = false;                       // +0x1AC
    CCharClassOmegaClawAttack m_claw;                // +0x1B0
    CCharClassOmegaBiteAttack m_bite;                // +0x234
    CCharClassOmegaPlasmaStreamAttack m_stream;      // +0x2D0
    CCharClassOmegaCrushingJumpAttack m_crushing_jump;   // +0x384
    CCharClassAttack m_slap;                         // +0x418
    CCharClassInitSelectorAttack m_front;            // +0x49C
    CCharClassOmegaPlasmaArcAttack m_arc;            // +0x548
    CCharClassOmegaStalactiteWaveAttack m_quake;     // +0x5FC
    CCharClassOmegaTailAttack m_tail;                // +0x6B8
    CCharClassOmegaPlasmaPoolAttack m_pool;          // +0x740
};

// A shell covers its chest, with a life of its own. While it is whole nothing but a hit in its open mouth takes any of the Omega's life. It breaks, and grows back once.
// vtable 0x006D0758
class COmegaAIComponent : public CBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x35CC;
    static CClass s_class;   // @ 0x007890CC
    static void declare(Declare<COmegaAIComponent>& d);              // @ 0x00316BF4
    const CClass* get_class() const override { return &s_class; }

    COmegaAIComponent() { m_tells_point = false; }                   // @ 0x00318FE8
    void take_settings(CCharClassComponent* its, bool its_own) override;   // @ 0x00318CD8
    void renew() override;                                           // @ 0x00316AB4
    void order_attacks(AttackAsked& asked, int32_t preset, bool by_distance) const override;   // none from far off right after its leap, if it can do anything else. @ 0x002584E4
    void attack_begun(const CAttack& attack) override;               // @ 0x00316A64
    void begin_play() override;                                      // @ 0x00318C60
    void step(float delta) override;                                 // @ 0x00317BF0
    HitResult met_hit(Hit& hit) override;                            // @ 0x0031879C, 0x003175A0
    void was_hurt(const Hit& hit) override;                          // @ 0x00318768
    void happened(int16_t kind, NamedValues* arguments) override;    // its action takes its shell away, or gives it back; or goes on with its plasma's arc. @ 0x00316FE8
    bool may_be_held(const Grab&, const CEntity&) const override { return true; }   // @ 0x005AECC8
    bool may_be_held_by(const Hit& hit) const override;              // hit in the chest, without its shell. @ 0x005AECD0

    // How she keeps out of its reach, within 300 to the left or right, a bit for each: spins_for_long, clings_above. @ 0x005AEBD8
    enum : uint32_t { kSpaceJumps = 2, kSpiderBall = 4 };
    uint32_t her_ways() const;

    int32_t stalactites() const { return m_stalactites; }            // @ 0x005E5858
    void set_stalactites(int32_t which);                             // @ 0x005E5864

    float fell_at(int32_t place) const;                              // when the last one fell there, by its attack's time; 0: none yet; -1: there is no such place. @ 0x005AEBB0
    void fell(int32_t place, float at);                              // and all around it. @ 0x00316C44

    const CCharClassOmegaAIComponent& settings() const { return *static_cast<const CCharClassOmegaAIComponent*>(own()); }

    bool m_has_shell = true;                         // +0xA84
    float m_without_shell_for = 0;                   // +0xA88, seconds
    float m_hurt_without_shell = 0;                  // +0xA8C, how much
    bool m_shell_recovers = false;                   // +0xA90, its action for that has begun
    int32_t m_shell_recovered = 0;                   // +0xA94, how often: only the first time it does
    float m_shell_life = 0;                          // +0xA98
    bool m_shell_is_to_break = false;                // +0xA9C, as soon as its action lets it
    float m_shell_flashes_for = 0;                   // +0xB44, seconds left, as it was hit
    StringId m_last_bite{""};                        // +0xB40, the action with which its last one began
    COmegaClawAttack m_claw;                         // +0x3448
    COmegaBiteAttack m_bite;                         // +0x346C
    COmegaPlasmaStreamAttack m_stream;               // +0x3480
    COmegaCrushingJumpAttack m_crushing_jump;        // +0x34A8
    CAttack m_slap;                                  // +0x34BC
    COmegaPlasmaFrontAttack m_front;                 // +0x34CC
    COmegaPlasmaArcAttack m_arc;                     // +0x34EC
    COmegaStalactiteWaveAttack m_quake;              // +0x3520
    COmegaTailAttack m_tail;                         // +0x3558
    COmegaPlasmaPoolAttack m_pool;                   // +0x357C
    bool m_used_tail = false;                        // +0x343C, its first attack with the tail is over
    int32_t m_stalactites = 39;                      // +0x3440, so many places along the ceiling from which one can fall, 37 to 40. A level's script sets it
    std::array<float, 40> m_fell_at{};               // +0xAA0. @ 0x00317BB0
    std::vector<const CEntity*> m_falling;           // +0x3400, the stalactites there are; a list there
    OmegaPoolLight m_light;                          // +0xB50
    bool m_is_lit = false;                           // +0xB4C, in the last step

 protected:
    bool may_get_angry() const override;                             // @ 0x005AEB78

 private:
    void harm_shell(float by);
    void break_shell();
    void step_shell(float delta);
    void step_abuse();
    void go_on_with_arc(NamedValues& says);          // its action's event 146
    bool mark_where_plasma_hits();                   // what it fires meets the level; whether it does
    void step_light(bool hits);                      // what it pours burns along the floor
    bool is_abused() const;                          // she stays where nothing gets at her
};

// vtable 0x006D6168
class COmegaAttackComponent : public CAIAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    static CClass s_class;   // @ 0x00789158
    static void declare(Declare<COmegaAttackComponent>&) {}          // @ 0x0039AFF4
    const CClass* get_class() const override { return &s_class; }
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;   // its plasma goes through the Screw Attack. @ 0x0039AFF8
};

}  // namespace msr::game

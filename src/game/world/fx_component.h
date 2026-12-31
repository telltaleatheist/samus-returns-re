// The part of an entity that shows effects: what its actions set off, and how it dissolves with a burst when it dies. docs/effects.md, "What an action sets off".
#pragma once
#include <cstdint>
#include <vector>

#include "game/graphics/shared_effects.h"
#include "game/world/actor_actions.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr { class NamedValues; }

namespace msr::game {

struct HeldEffect;
struct ModelObject;

// vtable 0x006CC3EC
class CFXComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x108;
    static CClass s_class;   // @ 0x0079AEA8
    static void declare(Declare<CFXComponent>& d);                   // @ 0x0026787C
    const CClass* get_class() const override { return &s_class; }

    CFXComponent() = default;                                        // @ 0x0026BA44
    ~CFXComponent() override;                                        // @ 0x0026BBC4
    void renew() override;                                           // @ 0x00265604
    void put_away() override;                                        // @ 0x0026B724
    void begins_to_play(CEntity* before) override;                   // what lights that one up goes on here. @ 0x00267434
    void entered(ScenarioEntities&) override;                        // @ 0x00269150
    void turned_on() override;                                       // @ 0x0026A49C
    void turned_off() override;                                      // @ 0x002651D8
    void set_visible(bool visible) override;                         // @ 0x00265544
    void end_hurt();                                                 // @ 0x001E07F0
    void step(float delta) override;                                 // @ 0x002691B4
    int32_t call(FunctionCall& given) override;                      // @ 0x0026A5E8
    void happened(int16_t kind, NamedValues& with);                  // vtable +0x74. @ 0x00267B7C
    void dissolve(float seconds);                                    // its model, and it bursts. @ 0x00266F50
    void show_hurt(float seconds);                                   // it is lit up. @ 0x002666E8

    // What is seen of Samus and of her ball as a wave takes Aeion from them: a glow that runs over the model, away from where the wave came from, and a burst to that side.
    // `after` some seconds, or at once. Without `anew` the glow alone, as far as it is. @ 0x00266B14
    // It flashes as what was struck, all of it, for so many seconds; or only after some. `always`: also when it is dead or out of play. @ 0x0026694C
    void show_struck(float seconds, float after, bool always);
    void show_loss(float after, const Vector3& away, bool anew);
    void end_loss();                                                 // @ 0x00266580
    void show_weak(float after);                                     // what stays on her while she has no abilities. @ 0x002668FC
    void end_weak();                                                 // @ 0x0026656C

    // From scripts: whether particles are born, and whether it is on.
    void set_all_active(MemoryStream& given);                        // @ 0x002690A0
    void set_active(MemoryStream& given);                            // @ 0x00267388
    void set_enabled(MemoryStream& given);                           // @ 0x00267580

    // An effect that it keeps by a name, to switch it.
    struct Kept {
        static constexpr uint32_t k3dsSize = 0x0C;
        HeldEffect* m_effect = nullptr;                              // +0x00
        bool m_was_on = false;                                       // +0x04, or would be, were its entity in play
        bool m_was_shown = false;                                    // +0x05
        bool m_lasts = false;                                        // +0x06, it stays when its entity goes in the store
        bool m_starts_off = false;                                   // +0x07
        const PartCall* m_told = nullptr;                            // +0x08, what made it; it starts as that says
        StringId m_name;                                             // beside it, at +0x40
    };
    HeldEffect* effect(const StringId& name) { return kept(name) ? kept(name)->m_effect : nullptr; }   // null: none of that name. @ 0x0026A488
    void enable(const StringId& name, bool on, bool restarts);       // on only while it is in play. @ 0x001C5C40
    void switch_on(HeldEffect& effect, bool on, bool restarts);      // also while the part isn't in play; and it goes where it belongs at once. @ 0x001E0858
    void enable_all(bool on, bool restarts);                         // each, as the one before. @ 0x001F1F4C
    void activate(const StringId& name, bool on, bool then_off);     // particles are born, and it is on; or no more, and it is off after the last. @ 0x0017FF4C
    HeldEffect* hold(const StringId& name, const StringId& path, const Vector3& at);   // one of its own, there; no particles are born until it is activated. Null without such a file. In 0x0032D684
    // The one that it keeps by that name, or a new one that goes along with the joint; its particles are born. As at 0x002EF5EC
    void show_at_joint(const StringId& name, const StringId& path, const char* joint);
    // The same beside the joint, and turning with it. In 0x002592F8
    void show_with_joint(const StringId& name, const StringId& path, const char* joint, const Vector3& at, const Vector3& angles);
    // One that it doesn't keep, beside the joint and turning with it, until its last particle is gone. False: there is none. In 0x0030CA44
    bool fire_with_joint(const StringId& path, const char* joint, const Vector3& at, const Vector3& angles);
    void play_to_end(const StringId& name);                          // from its start, on until its last particle is gone; as at 0x0037C1AC
    void go_with_joint(HeldEffect& effect, const Vector3& at, const char* joint) { put(effect, {at, {0, 0, 0}, Link::kWithJointPlace, joint}, ""); }   // one that isn't its own
    void go_with_model(HeldEffect& effect, const Vector3& at) { put(effect, {at, {0, 0, 0}, Link::kWithModel, nullptr}, ""); }   // the same
    void go_with_entity(HeldEffect& effect, const Vector3& at, const Vector3& angles) { put(effect, {at, angles, Link::kWithEntity, nullptr}, ""); }   // the same
    HeldEffect* begin_once(const StringId& path, bool made_ahead = true);                    // one that it doesn't keep, on until its last particle is gone; null: there is none. As at 0x00414A48
    HeldEffect* begin(const StringId& path) { return make(path, false, 0); }   // the same, on until who asked for it gives it back
    // One that it doesn't keep: on the floor below the joint, that far beside it and turned as the joint is, until its last particle is gone. As at 0x002CC9B0
    void set_off_on_floor(const StringId& path, const char* joint, const Vector3& at);
    void give_back(HeldEffect& effect);                              // such a one. @ 0x002661AC
    void end_and_let_go(const StringId& name);                       // no more are born, and it is given back after the last. 0x00267330, 0x002673EC

    // +0x30 not kept, 12 bytes: the pass, which is the world's here, and how large its effects are, which is 1
    std::vector<Kept> m_kept;                        // +0x3C, and the names at +0x40
    bool m_visible = true;                           // +0x60
    // +0x64 not kept, 20 bytes: how long it is lit up, and times of what isn't ported
    float m_hurt_left = 0.0f;                        // +0x78, seconds
    // +0x7C not kept, 4 bytes: as those before
    float m_struck_for = 0.0f;                       // +0x80, how long it is to flash once that begins
    float m_struck_in = 0.0f;                        // +0x84, seconds until then
    float m_struck_left = 0.0f;                      // +0x88
    HeldEffect* m_dissolving = nullptr;              // +0x8C, the material that its model dissolves in, on while it does; null: it never does
    HeldEffect* m_dissolving_too = nullptr;          // +0x90, a second one, such as a glow; only with the first
    StringId m_burst;                                // +0x94, the effect as it begins to dissolve; empty: enemydeath
    bool m_bursts = true;                            // +0x98
    float m_weak_in = 0.0f;                          // +0xA0, seconds until that is seen
    float m_selected_low_radius = 1000.0f;           // +0xA8
    float m_selected_high_radius = 400.0f;           // +0xAC
    // +0xB0 not kept, 8 bytes: times of what isn't ported
    float m_loss_in = 0.0f;                          // +0xB8, seconds until it is seen that she loses Aeion
    Vector3 m_loss_away{0, 0, 0};                    // +0xBC
    const ActionCall::Span* m_tag = nullptr;         // +0xC8, its action's "FX Control", by which effects are switched
    ModelObject* m_hurt_model = nullptr;             // +0xCC, null: it isn't lit up as one that was hurt
    std::vector<StringId> m_hurt_parts;              // +0xD0, +0xD4, the meshes that are; none: all of them
    // +0xD8 not kept, 4 bytes: another model that something is laid on
    ModelObject* m_struck_model = nullptr;           // +0xDC, that flashes, or did last
    // +0xE0 not kept, 4 bytes: as the one before
    ModelObject* m_loss_model = nullptr;             // +0xE4, what the glow lies on; null: none

 private:
    void take_tag(const ActionCall::Span* now);      // what its action has on, from its beginning to its end. In 0x002691B4, and as it ends in 0x002651D8
    // How an effect stands to its entity. The others go along with it.
    enum class Link : uint8_t { kNone = 0, kEntity = 1, kModel = 2, kJoint = 3, kWithEntity = 4, kWithModel = 5, kWithJoint = 6, kWithPlace = 7, kWithJointPlace = 8, kWithJointTurn = 9 };
    struct Where {
        Vector3 at{0, 0, 0}, angles{0, 0, 0};        // from what it is linked to
        Link link = Link::kNone;
        const char* joint = nullptr;                 // null: none is named
    };
    // Takes one along by itself: where the entity or the joint is, and the effect's own place beside it. 0x00365FB0, 0x00401D14, 0x0042D18C
    struct Follower : EffectFollower {
        Follower(CFXComponent& part, HeldEffect& effect, CEntity& whom, const Where& where);
        ~Follower() override;                                        // @ 0x00366020, 0x00401DAC, 0x0042D250
        void step(bool in_any_case) const;                           // only one that is seen, otherwise. @ 0x00365E5C, 0x00401C30, 0x0042D010
        CFXComponent* m_part;                                        // +0x14; +0x2C of one by a joint
        EntityHandle m_whom;                                         // +0x10; +0x28
        Vector3 m_at;                                                // +0x18; +0x10
        Vector3 m_angles;                                            // +0x24; +0x1C
        Link m_link;                                                 // its class, and +0x34
        StringId m_joint;                                            // +0x30, by a joint alone
    };
    std::vector<Follower*> m_followers;              // +0xEC, and their effects at +0xF0
    // +0xF8 not kept, 16 bytes: the room for those

    static bool goes_by_itself(Link link) { return link == Link::kWithEntity || (link >= Link::kWithPlace && link <= Link::kWithJointTurn); }   // what 0x0024A9A8 makes
    Kept* kept(const StringId& name);                                // @ 0x001F1EE0
    void keep(HeldEffect& effect, const StringId& name, const PartCall* told, bool lasts);   // in place of one of that name; without a name it flies. @ 0x00266208
    void forget(const HeldEffect& effect);                           // @ 0x002671E0
    void give_back(bool all);                                        // or without those that last. In 0x0026B72C
    HeldEffect* make(const StringId& path, bool made_ahead, int32_t kind);   // in 0x002657FC
    void create_and_link(FunctionCall& given);                       // in 0x0026A5E8, as the next two
    void create_cover(MemoryStream& given);                          // a material that lies on its model
    void show_there(const StringId& name, const StringId& path, const Where& where);
    void link(MemoryStream& given);
    void lay(HeldEffect& effect, bool on);                           // a material on its own model, or off it
    void init_dissolving(MemoryStream& given);                       // in 0x0026A5E8
    void init_hurt(MemoryStream& given);                             // in 0x0026A5E8
    void end_struck();                               // in 0x002691B4 and 0x0026B72C
    void end_dissolving();                                           // @ 0x00266EB8
    void show_once(NamedValues& with);                               // in 0x00267B7C, at 0x002682A8
    void put(HeldEffect& effect, const Where& where, const char* whose);   // it stays where it is when what it is linked to isn't there. @ 0x002648FC
    void put_on_floor(HeldEffect& effect, Where where);            // @ 0x00269F7C
};

// Whether particles of it are born from now on. vtable +0x2C
void let_emit(HeldEffect& effect, bool on);

}  // namespace msr::game

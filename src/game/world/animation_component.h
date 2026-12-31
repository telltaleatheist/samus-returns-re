// The part of an entity that plays its actions, by their names, and says what the one at play is like. docs/animation-trees.md, "The animation part".
#pragma once
#include <cstdint>

#include "game/world/component.h"

namespace msr { class NamedValues; }

namespace msr::game {

struct Action;
struct ActionGroup;
class AnimationTree;
class CAnimatedNode;

// Who hears of what happens in an entity's actions: its CCallbacksComponent.
class ActionListener : public CComponent {
 public:
    virtual void happened(int16_t kind, NamedValues* arguments, CAnimatedNode& node) = 0;
};

// Another part of the same entity that asked to be told that an action ended.
class ActionEndListener {
 public:
    static constexpr uint32_t k3dsSize = 0x10;       // there whom to tell, and by which function
    virtual ~ActionEndListener() = default;
    virtual bool action_ended(const Action& ended) = 0;              // false: no more
};

// What of an action's motion is asked for.
enum MotionParts : uint32_t { kMotionPlace = 2, kMotionTurn = 4 };

// vtable 0x006D2C70
class CAnimationComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x140;
    static CClass s_class;   // @ 0x0079B8E8
    static void declare(Declare<CAnimationComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CAnimationComponent();                                           // @ 0x00354580
    ~CAnimationComponent() override;                                 // @ 0x00354894

    void start() override;                                           // finds its class's actions. @ 0x0035120C
    void prepare() override;                                         // finds who hears of them. @ 0x003515D8
    void pre_begin_play() override;                                  // @ 0x00351470
    void step(float delta) override;                                 // @ 0x0035410C
    void renew() override;                                           // begins again with its first action. @ 0x0035173C
    void begins_to_play(CEntity*) override {}                        // @ 0x0035181C
    void turned(const Vector3& angles) override;                     // what was left of a motion is gone. Inline at 0x001D73A0
    int32_t call(FunctionCall& given) override;                      // @ 0x003542C4

    // What an action sets off. With number 147 it is turned to its other side, by angles that are the same but for their signs; with 20 it plays another action, always or by chance. Left out: the other numbers
    // that come here, which play one only in the air, by its speed and the like, turn it to Samus or by angles that they name, and change how joints look at her. @ 0x00351C7C, with 0x00354200 and 0x00352508
    void happened(int16_t kind, NamedValues& arguments);

    bool use_tree(const StringId& path);                             // unless it has one. @ 0x001A9420
    void stop_all();                                                 // what runs is cut short. @ 0x0017607C
    void set_action(MemoryStream& given);                            // "SetAction". @ 0x00354504
    void set_default_loop(MemoryStream& given);                      // "SetDefaultLoop". @ 0x0035156C
    bool has_track(const char* name);                                // "HasTrack". @ 0x0035419C

    // Starts the action of that name in the nodes that go by "FullBody", passing over to it in so many seconds; below 0: in the action's own
    // time. False when none of them runs or may. ActionFlag has the flags. @ 0x001E1FF8
    bool play(const StringId& name, float seconds = -1.0f, uint32_t flags = 0, int32_t frame = 0, const CAnimatedNode* from = nullptr);
    // As what an action names is started. Without a name nothing is. @ 0x00353AF8
    void play_named(const StringId& name, float seconds, bool keeps_seconds, int32_t frame, bool only_after);
    bool may_play(const StringId& name, uint32_t flags) const;       // some node may. @ 0x003512D0
    void set_default(const StringId& name);                          // @ 0x0035153C
    void set_time(float seconds, bool tells_events);                 // of all that runs. @ 0x00351C10
    // Of those that go by that name. That frame's events are told, or all since the last that were. @ 0x001C8804, and by a frame 0x001C8840
    void set_time_in(const char* nodes, float seconds, bool since_last = false);
    // What the first of those that go by that name plays, or null, and how far in it is: 0 without one.
    const Action* action_in(const char* nodes) const;                // @ 0x001D83EC, 0x005B3498
    const Action* action_before(const char* nodes) const;            // and what that one played before. @ 0x005B3900
    float seconds_in(const char* nodes) const;                       // @ 0x001D8414
    int32_t frame_in(const char* nodes) const;                       // @ 0x001D8444
    void hold(bool holds);                                           // the actions stay where they are, or go on. @ 0x001E1F48
    bool is_over() const;                                            // no action that runs has any way to go. @ 0x005B37F8
    StringId asked_for() const;                                      // the name by which the first that runs was asked for. @ 0x005B3E6C
    bool steps_joints_at_once() const;                              // for the model's step. @ 0x003532D8
    bool steps_hidden() const;                                      // the same: also while it isn't shown. @ 0x00353C24
    void go_on(const Action& ended, const CAnimatedNode& node);      // the action that follows, once they were told. @ 0x00351244
    void listen(ActionEndListener& who);                             // from now on they are told, after all others. @ 0x003519B4
    void stop_listening(ActionEndListener& who);                     // @ 0x00353148

    // The action of that name for that half, or null. With `by_place` one for where it is ("left", "right", "water") goes first.
    // @ 0x001BBCD4, but for its memory of the last one
    const Action* find_action(const StringId& half, const StringId& name, bool by_place) const;
    // The first of that name, of any half, that moves the creature, or null. @ 0x005B3750
    const Action* find_moving(const StringId& name) const;
    // That of the half that moves a joint, or of the last half that was looked at; null without one. @ 0x00212D08
    const Action* find_for_joint(const StringId& name, const StringId& joint) const;
    // The arguments of the tag of the action at play, or null. @ 0x005B33F8
    NamedValues* tag(const StringId& name) const;
    bool tag_number(const StringId& tag, const StringId& argument, float* value) const;   // @ 0x001D849C

    // How the action moves the whole creature: its joint "DC_RootMotion" from `at` on for so many seconds, into the action that follows if it
    // comes to that. With `own_speed` these are the action's own seconds. `tweaked`: as its tags say. @ 0x005B3938
    Matrix motion(float at, float seconds, const Action* action, bool own_speed, bool tweaked, uint32_t parts) const;
    // The same from where the action that moves it is, for the node that does. @ 0x005B4078
    Matrix motion_ahead(float seconds, bool own_speed, bool tweaked, uint32_t parts) const;
    Matrix motion_from(float at, float seconds, bool own_speed, bool tweaked, uint32_t parts) const;   // of that action from any time on. @ 0x005B4134
    Matrix motion_so_far(uint32_t parts) const;                      // of that action from its first frame to where it is. @ 0x005B4194
    Matrix motion_left(uint32_t parts) const;                        // of that action to its end, in the action's own seconds. @ 0x005B4248
    // How an action would move the creature, from its first frame to its end, whatever plays; false when none has that joint. @ 0x005B3F14
    bool motion_of(const StringId& name, Matrix* out) const;
    // How far an action carries the creature that is turned so, as its tags say. In 0x00353C7C
    Vector3 way_of(const Action& action, const Vector3& angles) const;
    // How the action at play carries the creature from its first frame to its end, when it is turned so. Without one: nowhere. In 0x00353E4C
    Vector3 whole_way(const Vector3& angles) const;
    void keep_motion(const Action& stopped);                         // what is left of it when it is cut short. @ 0x00353B58
    void forget_motion();                                            // @ 0x00163DE0

    // Where a joint of its model is so many seconds into that action, whatever plays; below 0: at its end. `with_models`: moved by the model's own matrix too. False without the action or the joint.
    // @ 0x00212C5C, with 0x00217A68
    bool joint_in(float seconds, const Action* action, const StringId& joint, Matrix* out, bool with_models = true) const;

    AnimationTree* m_tree = nullptr;                // +0x30, its own
    StringId m_default{"relax"};                    // +0x34, the action after one that names none
    StringId m_later{"relax"};                      // +0x38, that the default becomes after mB4
    StringId m_first{""};                           // +0x3C, "SetInitialAction"
    StringId m_first_default{""};                   // +0x40, "SetInitialDefaultLoop"
    StringId m_spawn_action{"relax"};               // +0x44, "m_sDefaultSpawnAction"
    Matrix m_motion = scale_matrix(1, 1, 1);        // +0x48, kept of an action that was cut short
    Vector3 m88{0, 0, 0};                           // +0x88
    Vector3 m94{0, 0, 0};                           // +0x94
    uint32_t mA0 = 7;                               // +0xA0
    uint32_t mA4 = 0;                               // +0xA4, MotionParts to keep then
    uint32_t mA8 = 0;                               // +0xA8, MotionParts that were
    float mAC = 0;                                  // +0xAC, from when in the action
    ActionListener* m_listener = nullptr;           // +0xB0, a handle in the original
    float mB4 = 0;                                  // +0xB4, seconds until m_later
    bool m_back = false;                            // +0xB8, time goes back
    // +0xBC not kept, 24 bytes: Samus's place and way, as an event of kind 0x32 finds them (0x00351C7C)
    std::vector<ActionEndListener*> m_ends_told;    // +0xD8, who is told that an action ended
    std::vector<ActionEndListener*> m_joins;        // +0xF0, while they are being told
    std::vector<ActionEndListener*> m_leaves;       // +0x108
    bool m_is_telling = false;                      // +0x120
    ActionGroup* m_actions = nullptr;               // +0x124, "Default"
    uint32_t m_place = 0;                           // +0x128, where it is: 1 on the left, 2 on the right, 4 in water, or so their names say
    // +0x12C not kept, 20 bytes: the last action that was found, and by what

 private:
    void plays_another(NamedValues& arguments);      // by the attack part, if it is an attack. In 0x00352508
    bool any_has(uint32_t flag) const;               // the action of a node, whether that runs or not
};

CAnimationComponent* animation_of(const CEntity& entity);            // or null

}  // namespace msr::game

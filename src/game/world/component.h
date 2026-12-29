// A part of an entity: what makes a creature move, a door open or an item be picked up. docs/entities.md.
#pragma once
#include <cstdint>
#include <string>

#include "game/base/string.h"
#include "game/math/matrix.h"
#include "game/reflection/class.h"
#include "game/world/actor_class.h"

namespace msr::game {

class Blackboard;
class CEntity;
struct DrawnModel;
class ScenarioEntities;

// vtable 0x006CBB28
class CComponent : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x00799BBC
    static void declare(Declare<CComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CComponent() = default;                                          // inline at 0x0024982C
    CComponent(const CComponent&) = delete;
    ~CComponent() override;                                          // @ 0x00249F8C

    // The original's virtual functions that ported code calls; docs/entities.md has the others.
    // vtable +0x14: what the actor file says of it. With `its_own` the settings go when it goes. @ 0x002499DC
    virtual void take_settings(CCharClassComponent* settings, bool its_own);
    virtual void start() {}                                          // vtable +0x18, once all are prepared. @ 0x0024981C
    virtual void prepare() {}                                        // vtable +0x1C, once its entity has all its parts. @ 0x002498C4
    virtual void set_params(MemoryStream& given);                    // vtable +0x20. @ 0x00249EC0
    virtual void set_scenario_params(MemoryStream& given);           // vtable +0x24. @ 0x00249974
    virtual void set_trigger_params(MemoryStream& given);            // vtable +0x28. @ 0x002499AC
    virtual void pre_begin_play() {}                                 // vtable +0x2C. @ 0x002498C0
    virtual void begin_play() {}                                     // vtable +0x30. @ 0x002499D8
    virtual void renew();                                            // vtable +0x34, its order and interval are the settings' again. @ 0x002498D0
    virtual void put_away() {}                                       // vtable +0x38, its entity goes back in the store. @ 0x00249914
    // Its entity is the player from now on, in place of `before`, if there was one; or it no longer is, and `next` is.
    virtual void begins_to_play(CEntity* /*before*/) { renew(); }    // vtable +0x3C. @ 0x002498F0
    virtual void stops_playing(CEntity* /*next*/) {}                 // vtable +0x40. @ 0x00249990
    virtual void entered(ScenarioEntities&) {}                       // vtable +0x44, the scenario turned it on. @ 0x0024999C
    virtual void left(ScenarioEntities&) {}                          // vtable +0x48, or off. @ 0x002499A8
    virtual void player_is_reset(Blackboard& /*kept*/) {}            // vtable +0x4C, by what is kept of the game. @ 0x002499A0
    virtual void level_changed() {}                                  // vtable +0x50, of the player's: another level is being read. @ 0x002499A4
    virtual void step(float delta) { m20 = delta, m25 = false; }     // vtable +0x54. @ 0x002499C8
    virtual void turned_on() {}                                      // vtable +0x58. @ 0x00249A0C
    virtual void turned_off() {}                                     // vtable +0x5C. @ 0x00249824
    virtual void mode_changed(const String& /*previous*/, const String& /*next*/) {}   // vtable +0x68, of the player's: the game's mode. @ 0x0024991C
    // vtable +0x6C: a call by name that is none of the class's functions. 0: a number to read isn't there, 1: done,
    // 2: no such call. @ 0x00249A14
    virtual int32_t call(FunctionCall& given);
    virtual void set_visible(bool) {}                                // vtable +0x70. @ 0x00249828

    // Ours. Its entity is put somewhere or turned: the original does to each of the parts at hand what that needs, and ours leaves it to
    // the part. docs/entities.md, "Where it stands".
    virtual void correct_place(Vector3&) {}                          // of a movement: its vtable +0x9C
    virtual void placed(const Vector3&) {}
    virtual void turned(const Vector3&) {}
    // Ours too, of a model or a billboard: it isn't in the camera's view. 0x001BBDC4 and 0x001BBDF0 look into them for it.
    virtual bool is_out_of_view() const { return false; }
    // Ours too, of an AI, for its movement: it goes the way asked for by its settings' speed. Its vtable +0x84. @ 0x005A0ACC
    virtual bool goes_by_motion_speed() const { return false; }
    // Ours alone, of a model: what is drawn, which an animation moves.
    virtual DrawnModel* drawn_model() { return nullptr; }

    bool enabled() const;                                            // and its entity is in play. @ 0x005E3C98
    virtual void enable(bool on);                                    // vtable +0x15C of an AI. @ 0x005E3CE4

    CEntity* entity = nullptr;                                       // +0x08
    int32_t order = 0;                                               // +0x0C, the greatest is first in its entity
    float interval = 0;                                              // +0x10
    float m14 = 0;                                                   // +0x14, the seconds since its last step; starts as the interval
    bool is_enabled = true;                                          // +0x18, whatever its entity is
    float stepped_at = 0;                                            // +0x1C, the game's time at its last step, at first when it was made
    float m20 = 0;                                                   // +0x20
    bool draws_debug = false;                                        // +0x24
    bool m25 = false;                                                // +0x25
    CCharClassComponent* settings = nullptr;                         // +0x28
    bool settings_are_its_own = false;                               // +0x2C

 private:
    void set_value(MemoryStream& given);                             // inline at 0x00249A14
};

// Stands in for a component that isn't ported: it takes its settings and every call, and does nothing. It is no component of the
// original's, so nothing that looks for a class finds it.
class UnportedComponent final : public CComponent {
 public:
    explicit UnportedComponent(const StringId& component);   // names it in the log, the first time
    int32_t call(FunctionCall& given) override;              // names it too, the first time
};

// In the log, once for each text.
void log_once(const std::string& text);

// Calls the function of an object's class with that name. False when there is none. @ 0x001C6020
bool call_function(CTypedObject& object, const StringId& name, MemoryStream& given);

}  // namespace msr::game

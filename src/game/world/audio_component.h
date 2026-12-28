// The part of an entity that has its sounds: it begins them where the entity is, or one of its joints, and takes them along. docs/audio.md, "An entity's sounds"
#pragma once
#include <cstdint>
#include <initializer_list>
#include <vector>

#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/sound/sound_id.h"
#include "game/world/callbacks_component.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006CDF28. Left out: the counts of all entities' sounds (from 0x0074504C on), which nothing was found to read.
class CAudioComponent : public EntitySounds {        // @ 0x002D0E40
 public:
    static constexpr uint32_t k3dsSize = 0x74;
    static CClass s_class;   // @ 0x0078D9C8
    static void declare(Declare<CAudioComponent>&) {}
    const CClass* get_class() const override { return &s_class; }

    ~CAudioComponent() override;                                     // @ 0x002D249C

    void step(float delta) override;                                 // @ 0x002D208C
    void stops_playing(CEntity*) override { stop_those(true, false); }     // @ 0x002D1830
    void player_is_reset(Blackboard&) override { stop_those(true, true); }   // @ 0x002D1C40
    void turned_off() override { stop_those(true, false); }          // @ 0x002D0A8C

    uint32_t play(const SoundAsked& asked) override;
    void stop(const StringId& sound, float fade_out, float after) override;
    void stop_later(uint32_t which, float fade_out, float seconds) override;
    // Those that end as its action does, or as it goes itself; with neither, all. @ 0x00181B78
    void stop_those(bool with_action, bool with_entity);
    void stop_all();                                                 // at once, and it knows of none any more. @ 0x002D0EE4
    uint32_t heard(const StringId& sound) const override;

    enum Flag : uint32_t { kLoops = 1, kFollows = 2, kWithAction = 4, kWithEntity = 8, kEndsFarOff = 16 };
    struct Playing {                                 // 0x4C bytes
        StringId file;                               // ours alone: the original has the names in a list beside this one
        StringId joint;                              // +0x00
        StringId limited_as;                         // +0x04
        Vector3 at{0, 0, 0};                         // +0x08
        sound::SoundId sound = 0;                    // +0x14
        float near = 0;                              // +0x1C
        float far = 0;                               // +0x20
        // +0x24 not kept, 4 bytes: seconds from one to the next of one that doesn't loop: 0, as nothing was found to set it. +0x30 counts them
        float volume = 0;                            // +0x28
        float pitch = 0;                             // +0x2C
        float fade_in = 0;                           // +0x34: of one that was far off, how much of it was over then
        float fade_out = 0;                          // +0x38
        // +0x3C not kept, 8 bytes: 1 and 1, how much of `far` counts sideways, and up and down
        bool stopped = false;                        // +0x44
        uint32_t flags = 0;                          // +0x48
    };
    std::vector<Playing> m_sounds;                   // +0x30
    // +0x4C not kept, 36 bytes: the ear's, from the player
    // +0x70 not kept, 4 bytes: how many of them are heard

 private:
    void drop_those_over();                          // @ 0x002D1E64
    void take_along();                               // @ 0x002D1D34
    void near_or_far(Playing& each, const Vector3& ear);   // @ 0x002D0AA8
    void stop_far(Playing& each);                    // @ 0x002D10D8
    void end(Playing& each, float fade_out, float after);
    sound::SoundId begin(const Playing& of, int32_t group, bool loops) const;   // @ 0x002D11DC
    bool is_one_too_many(const StringId& file) const;
    bool may_not_sound_now() const;
    Vector3 place_of(const StringId& joint) const;   // the entity's own when it has no such joint
};

// How the game's code asks for one of an entity's: at its place, and along with it.
struct ItsSound {
    float volume, near, far, pitch;
    float fade_in = 0;
    bool loops = false, ends_with_action = false;
    bool follows = true, ends_with_entity = true, ends_far_off = true;
    const StringId* group = nullptr;                 // null: "DEFAULT"
};
// Which it is from now on; 0: none. @ 0x00593378
sound::SoundId sound_of(const CEntity& entity, const StringId& file, const ItsSound& how);
void end_sound_of(const CEntity& entity, const StringId& file, float fade_out);   // @ 0x0020EEBC
// That one, if it is still heard, and then it is forgotten which it was. Asks 0x005933E0
void end_sound(const CEntity& entity, sound::SoundId& which, float fade_out);
// One of so many, each as likely.
const StringId& any_of(std::initializer_list<const StringId*> files);
// The same of an entity's part, if it has one. @ 0x0019B834
void stop_sounds_of(const CEntity& entity, bool with_action, bool with_entity);
// The same with CAudioComponent::stop_all.
void stop_all_sounds_of(const CEntity& entity);

}  // namespace msr::game

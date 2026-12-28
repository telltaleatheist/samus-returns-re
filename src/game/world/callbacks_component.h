// The part of an entity that hears what happens in its actions and has it done. docs/animation-trees.md, "What an action sets off".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/animation_component.h"
#include "game/world/component.h"

namespace msr::game {

// A sound as an entity's audio part is asked for it.
struct SoundAsked {
    StringId sound;                                 // its file
    StringId joint;                                 // of the entity's model, where it is heard; "": the entity's place
    StringId group;                                 // "DEFAULT" when nothing is said
    int32_t type = 0;
    float volume = 0, nearest = 0, farthest = 0, pitch = 0;
    float fade_in = 0, fade_out = 0;                // seconds, or so their names say
    bool loops = false;                             // until it is stopped, and one that plays already goes on. It is what scripts call a loop
    bool stops_with_action = false, stops_with_entity = false;
    bool follows = true;                            // the entity or its joint; else it stays where it began
    bool ends_far_off = true;                       // while nobody can hear it; one that loops comes back
};

// What an entity's audio part (CAudioComponent) has to be for its actions to be heard. No class of the original.
class EntitySounds : public CComponent {
 public:
    virtual uint32_t play(const SoundAsked& asked) = 0;                          // which it is from now on, 0: none plays. @ 0x002D12FC
    virtual void stop(const StringId& sound, float fade_out, float after = 0) = 0;   // all that it plays of that file. @ 0x0020EEC4
    virtual void stop_later(uint32_t which, float fade_out, float seconds) = 0;   // @ 0x002D21E0
    virtual uint32_t heard(const StringId&) const { return 0; }                 // the first of that file, to change it; 0: none is heard. @ 0x002D2150
};

// vtable 0x006D319C
class CCallbacksComponent : public ActionListener {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0079ABD4
    static void declare(Declare<CCallbacksComponent>&) {}
    const CClass* get_class() const override { return &s_class; }

    CCallbacksComponent() = default;                                                // @ 0x0035A9C0
    void happened(int16_t kind, NamedValues* arguments, CAnimatedNode& node) override;   // vtable +0x80. @ 0x00357854

 private:
    void play_music_of_scene(NamedValues& given);
    void play_one_of(NamedValues& given);           // kind 0. @ 0x00358150, 0x0035AA00
    void fades(int16_t kind, NamedValues& given);    // kinds 56 and 57. @ 0x00358804, 0x00358894
    void shows(bool seen, NamedValues& given);       // kinds 80 and 81. @ 0x00359504, 0x00359648
    void goes_in(NamedValues& given);                // kind 60, the entity itself. @ 0x00358998
    void play_sound(NamedValues& given);            // kind 45. @ 0x00358504, 0x0035AE84
    void ask(const SoundAsked& asked, float stop_in, float fade_out);
};

}  // namespace msr::game

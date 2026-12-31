// The small scenes behind the names of the credits: who stands there, and how the camera looks at them. docs/game-object.md, "CREDITS".
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/math/matrix.h"
#include "game/math/vector3.h"

namespace msr::game {

class CEntity;

// The actors of the last picture.
constexpr const char *kRewardSamus = "samusrewards", *kZeroSamus = "samuszerorewards";

class CreditsScenes {
 public:
    // Someone in a scene, as a script says it. An actor of one name is made once for all the scenes.
    struct Actor {
        static constexpr uint32_t k3dsSize = 0x34;
        StringId m_name;                        // +0x00
        StringId m_file;                        // +0x04, its actor file
        StringId m_action;                      // +0x08
        StringId m_model;                       // +0x0C, of those that it can have; none: the one it has
        StringId m_weapon;                      // +0x10, what her cannon looks like; none: as it was
        String m_hidden_parts;                  // +0x14, of its model, with | between them
        Vector3 m_gun_color{0, 0, 0};           // +0x28, black: as it was
    };
    struct Scene {
        static constexpr uint32_t k3dsSize = 0x7C;
        Vector3 m_eye{0, 0, 0};                 // +0x00
        Vector3 m_ahead{0, 0, 0};               // +0x0C, one long, as the next two are
        Vector3 m_up{0, 0, 0};                  // +0x18
        Vector3 m_right{0, 0, 0};               // +0x24
        // +0x30 not kept, 24 bytes: the list of its actors
        std::vector<Actor> m_actors;            // ours alone: those
        StringId m_look;                        // +0x48, of the level's: its lights and fog
        float m_distance = 0;                   // +0x4C, from the eye to where it looks
        float m_most_aside = 0;                 // +0x50, how far the stick turns the actors, in radians
        float m_most_up = 0;                    // +0x54
        float m_seconds = 0;                    // +0x58, that it is shown, without the covers
        float m_field = 0;                      // +0x5C, how high the camera sees, in radians
        float m_roll = 0;                       // +0x60
        // +0x64 not kept, 24 bytes: six numbers, 0
    };

    // One more, seen as the first camera of that file stands at its start; the angles in degrees. Nothing without the file. @ 0x0025D63C
    void add(const StringId& camera, float most_aside, float most_up, float seconds, const StringId& look, std::vector<Actor> actors);
    void begin();                               // makes the actors and the two of the last picture, and hides them. @ 0x0025F2E8
    void put_up(int32_t number);                // in place of the one before; nothing past the last. @ 0x00260F18
    void hide();                                // @ 0x0025FB4C
    // The actors turn as the stick is pushed, if it counts, and move on. Past the last nobody does. @ 0x0025DDCC
    void step(int32_t number, float delta, bool stick_counts = true);
    void drop_actors();                         // by the next settle(). In 0x0026392C

    int32_t count() const { return static_cast<int32_t>(m_scenes.size()); }
    CEntity* made(const StringId& name) const;  // null without one. Inline at 0x00260AC4
    float seconds_of(int32_t number) const { return m_scenes[static_cast<size_t>(number)].m_seconds; }

    std::vector<Scene> m_scenes;
    std::vector<CEntity*> m_shown;              // the actors of the scene at play
    CEntity* m_alone = nullptr;                 // who is in the last picture; it has no other from its first step on
    std::vector<std::pair<StringId, CEntity*>> m_made;
    Matrix m_turned = scale_matrix(1, 1, 1);    // how the actors are turned now
};

}  // namespace msr::game

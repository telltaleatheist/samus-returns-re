// The game's own camera: an entity named "MainCamera", whose part puts a camera in the scene, sees the world through it and has it moved by its
// controllers. docs/scene.md, "The game's own camera".
#pragma once
#include <cstdint>

#include "game/base/handle.h"
#include "game/base/list.h"
#include "game/camera/camera_controller.h"
#include "game/world/component.h"

namespace msr::script { struct Properties; }

namespace msr::game {

class CCameraFX;
class CEntity;
class Collider;
class EntityLists;
struct CameraObject;
struct CLogicCamera;

// vtable 0x006CF208
class CCameraComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xC90;
    static CClass s_class;   // @ 0x007716BC
    static void declare(Declare<CCameraComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CCameraComponent() = default;                                    // @ 0x002EBE34
    ~CCameraComponent() override;                                    // @ 0x002EC0BC

    // Makes its camera, sees the world through it, and makes the twelve controllers, none of which is at play. @ 0x002EAA24
    void start_camera(float field, float nearest, float farthest, const Vector3& position, const Vector3& direction);
    void step(float delta) override;                                 // @ 0x002EB3B0
    void turned_on() override { m_on_for = -1.0f; }                  // @ 0x002EB9C4
    void turned_off() override { m_on_for = -1.0f; }                 // @ 0x002E9D2C

    // That controller comes to be at play, before the first that ranks no higher. As the first it has the camera, eased to where it wants to be or
    // at once. @ 0x001C6B84
    void play(const StringId& controller, bool at_once);
    void play(CCameraCtrl& controller, bool at_once);                // @ 0x001C6C0C
    // The level's camera: its controller is told where to be, and played if it is wanted and isn't already the first. @ 0x00162564
    void show(CLogicCamera& camera, bool at_once, bool takes_interp, bool plays);
    // MELEE anew, though it has the camera, as Samus struck `who` back, who is that way from her. @ 0x002A1370, a part
    void play_melee(CEntity& who, const Vector3& way, float seconds, float least_distance);
    // ANIMATED gets that file, with what a script says of it, and is played. Nothing when it has the camera and may not be interrupted.
    void play_file(const script::Properties& options, const StringId& file, CEntity* around = nullptr, const CameraCalls& calls = {});   // around whom, or null. @ 0x002EA308
    void shake(CCameraFX& preset);                                   // @ 0x002EB2E4
    void stop_shake(CCameraFX& preset);                              // @ 0x002EB8B0
    bool is_shaken_by(const CCameraFX& preset) const;                // in 0x0027085C
    void stop_shaking();                                             // @ 0x001C6B10
    void see_from(float nearest);                    // for a while; what is given back is what it was before the scene, if one plays. @ 0x002EBDE8
    void stop_file() const;                                          // @ 0x001344BC
    void look_as_at_first() const;                                   // back along z, with the field it was made with. @ 0x0013455C
    // The first at play is there from now on, and wants to be. Nothing without one.
    void put_at(const Vector3& position);                            // @ 0x002EBDAC
    void turn_to(const Vector3& direction);                          // @ 0x002EBD70

    // For a while the controller goes at that speed, if `change` is below 0 at once. @ 0x00134364
    void wait_for(CCameraCtrl& controller, float interp, float change, float seconds);
    // When the time is over the controller that it was for goes at that speed. @ 0x002EA658
    void wait_on(CCameraCtrl& controller, float interp, float change, float delta);

    CCameraCtrl* controller(const StringId& name) const;             // null without one, or a name. Inline in 0x001C6B84
    CCameraCtrl* next() const;                                       // the first behind that one that isn't over, or null. @ 0x002E9F68
    // Who has the camera looks for where it wants to be, and goes there at once when it next gets it, or eased. @ 0x00148D50
    void look_again(bool at_once) const;
    void ease_all() const;                                           // every controller eases when it gets the camera. @ 0x00148C64
    // Those that are over leave from the front, up to one that isn't, which then has the camera. The last that was looked at, or null. @ 0x001627AC, and
    // inline in 0x002EB3B0
    CCameraCtrl* drop_finished();
    void drop_all();                                                 // none is at play any more, as a level is left. @ 0x00148C88
    void forget_level();                                             // its shaking, and the region. vtable +0x80. @ 0x002EA524
    void take_away(const CClass& kind);                              // those of that class are at play no more. In 0x00262964
    CCameraCtrl* first() const { return m_at_play.empty() ? nullptr : *m_at_play.begin(); }

    // By name, from scripts.
    void show_by_name(const char* camera, bool at_once);             // @ 0x002EA5F0
    const char* controller_of(const char* camera);                   // null when there is no such camera. @ 0x002EA8A8
    const float& current_interp() const { return m_current_interp; }   // @ 0x005E5760
    Vector3 position() const;                                        // of the first at play, or 0, 0, 0. @ 0x005E5720
    Vector3 direction() const;                                       // @ 0x005E5700

    // Where the first at play has the ear, and what it looks at from there. False: near the player, where place_ear puts it. @ 0x002EA6D8
    // Two scripts' functions can say otherwise; nothing calls them.
    bool ear(Vector3* at, Vector3* looks_at) const;

    CameraObject* m_camera = nullptr;                // +0x30, in the scene's world; null until it is started
    float m_depth = -1.0f;                           // +0x34, "Depth"
    // +0x38 not kept, 4 bytes: a distance for the controllers, -1: as the player stands (0x002E9D80)
    List<CCameraCtrl*> m_at_play;                    // +0x3C, a chain in the original
    List<CCameraCtrl*> m_controllers;                // +0x54, its own; a table by name in the original
    // +0x6C not kept, 20 bytes: the rest of that table
    List<CCameraFX*> m_shakes;                       // +0x80, the presets that shake it now; a chain in the original
    // +0x98 not kept, 40 bytes: a name
    float m_first_field = 45.0f;                     // +0xC0
    float m_first_nearest = 100.0f;                  // +0xC4
    float m_first_farthest = 60000.0f;               // +0xC8
    float m_field = 45.0f;                           // +0xCC
    float m_roll = 0;                                // +0xD0
    float m_nearest = 100.0f;                        // +0xD4, m_fDefaultNear. A camera sees from 10 on all the same
    float m_farthest = 60000.0f;                     // +0xD8, m_fDefaultFar
    float m_kept_nearest = 0;                        // +0xDC, what a scene's action gives back
    // +0xE0 not kept, 4 bytes: the same for the farthest (0x002EB978)
    float m_default_interp = 1.0f;                   // +0xE4, m_fDefaultInterp
    float m_current_interp = 1.0f;                   // +0xE8, how fast the first at play goes
    float m_since_round = 1.0f;                      // +0xEC, seconds since the first last looked for where it wants to be
    float m_interp_change = -1.0f;                   // +0xF0, m_fCurrentInterpChangeSpeed: how fast that changes, below 0 at once
    float m_other_interp = 0;                        // +0xF4, in place of m_default_interp for
    float m_other_interp_for = 0;                    // +0xF8, seconds; nothing ported sets these two
    bool m_is_free = false;                          // +0xFC, the free camera is played in every step; nothing ported sets it
    // +0x100 not kept, 2928 bytes: a distance, and its input
    bool m_ignores_slow_motion = false;              // +0xC70, "IgnoreSlomo"; nothing ported sets it
    float m_on_for = -1.0f;                          // +0xC74, seconds until it is turned off, 0 or less: it stays; nothing ported sets it
    // +0xC78 not kept, 4 bytes: where a script has the ear
    Handle<Collider> m_region_before;                // +0xC7C, until all that the camera sees is in the next one
    Handle<Collider> m_region;                       // +0xC80, the shape of the level's that it keeps to
    float m_wait = 0;                                // +0xC84, seconds
    CCameraCtrl* m_waits_for = nullptr;              // +0xC88, whom that is for; a handle in the original
};

// The entity with that name and its camera, 15,000 before the level and looking back; nothing if there is one. @ 0x0026C724
void make_camera_entity(EntityLists& lists, const char* name);
// The part of the entity with the camera, or null. @ 0x001802CC
CCameraComponent* game_camera(EntityLists& lists);
// Scripts make cameras too, which stay from level to level (+0x1810 of the game object). A new one takes the place of theirs with that name.
CLogicCamera& make_script_camera(const StringId& name);              // @ 0x0026E4CC
void delete_script_camera(const StringId& name);                     // @ 0x0026E684
// The level's camera of that name, else the scripts', or null. @ 0x001801E8
CLogicCamera* find_level_camera(EntityLists& lists, const StringId& name);

}  // namespace msr::game

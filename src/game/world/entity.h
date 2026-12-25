// A creature, a door, an item: anything that stands in a level. What it does is in its parts. docs/entities.md.
#pragma once
#include <array>
#include <cstdint>
#include <memory>

#include "game/base/list.h"
#include "game/graphics/object_place.h"
#include "game/world/actor_class.h"
#include "game/world/component.h"

namespace msr::game {

// The parts an entity keeps at hand, in the original's order from +0x128 on. docs/entities.md.
enum class Way : uint8_t {
    kCallbacks, kLife, kPlayerLife, kCharacterLife, kEnemyLife, kInput, kScript, kTrigger, kMovement, kPlayerMovement, kSamusMovement,
    kMorphBallMovement, kEnemyMovement, kAnimation, kModelUpdater, kBillboard, kInterpolation, kAI, kPlayerInterpolation, kCamera,
    kPositionalSound, kAreaSound, kAttack, kGrab, kFaction, kInventory, kAIAttack, kFX, kTarget, kAINavigation, kCollision, kGun, kAim,
    kAudio, kAreaMusic, kFrozen, kSceneAnimation, kCount
};

class EntityLists;

// vtable 0x006E0750, record 0x00798904. Not in the class table yet: docs/entities.md, "Not ported yet".
class CEntity : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x1C8;

    CEntity() = default;                                 // @ 0x001E9910
    CEntity(const CEntity&) = delete;
    ~CEntity() override;                                 // @ 0x00593450

    void use_class(CCharClass& of);                      // one user more, and its numbers. @ 0x001D64CC, 0x001D662C
    void add(std::unique_ptr<CComponent> part);          // @ 0x001D6510
    void sort_parts();                                   // the greatest `order` first. @ 0x001D6808
    void start_parts();                                  // @ 0x001B9C68
    void pre_begin_play();                               // the script last. @ 0x001B9AC0
    void begin_play();                                   // once, by the lists. @ 0x00156BFC
    void turn(bool to_on);                               // on or off. @ 0x001B9B64
    // Puts it there at once, and tells its parts. `corrected`: its movement may choose another place. @ 0x001D73E0
    void put_at(Vector3 to, bool corrected = false);
    void face(const Vector3& angles);                    // the same, in radians. @ 0x001D7200
    // For the part it names, or for all when it names none. A function of the part's class goes first. @ 0x001E9714
    void call(FunctionCall& given);

    CComponent* part(const StringId& name) const;        // the first of that name, or null. @ 0x001E9878
    CComponent* way(Way which) const { return ways[static_cast<size_t>(which)]; }
    bool in_play() const { return !waits_for_group || group; }

    // +0x08 not kept, 24 bytes: a chain that nothing ported fills
    // +0x20 not kept, 24 bytes: the names of its class's sounds (docs/actor-files.md)
    // +0x38 not kept, 4 bytes, 1 at first: not known
    StringId name;                       // +0x3C
    bool is_going = false;               // +0x40, to be deleted (0x0018002C); nothing ported sets it
    List<CComponent*> parts;             // +0x44
    CCharClass* actor_class = nullptr;   // +0x5C
    const void* group = nullptr;         // +0x60, of the scenario, that turned it on; nothing ported sets it
    ObjectPlace place;                   // +0x64
    float mC0 = 0;                       // +0xC0
    float mC4 = 0;                       // +0xC4
    float mC8 = 0;                       // +0xC8
    Vector3 mCC{0, 0, 0};                // +0xCC
    float mD8 = 0;                       // +0xD8
    float mDC = 0;                       // +0xDC
    // +0xE0 not kept, 4 bytes: a string id, not known
    uint32_t mE4 = 0;                    // +0xE4, not known: lets one that is going be taken out of the lists
    bool is_new = true;                  // +0xE8, until begin_play()
    bool steps_with_enemies = false;     // +0xE9, not with the others
    // +0xEC not kept, 12 bytes: not known, but for +0xF4, the seconds until it goes (DelMeIn), -1 for never
    bool was_placed = true;              // +0xF8; nothing ported asks or clears it
    // +0xFC not kept, 12 bytes: not known
    bool was_turned = true;              // +0x108, the same
    // +0x10C not kept, 12 bytes: not known
    bool m118 = false;                   // +0x118
    float drift_factor = 1.0f;           // +0x11C, how much Phase Drift slows it
    bool waits_for_group = true;         // +0x120, not in play until a group turns it on
    std::shared_ptr<CEntity*> link;      // +0x124, what it shares with its handles, once it has any
    std::array<CComponent*, static_cast<size_t>(Way::kCount)> ways{};   // +0x128
    // +0x1BC not kept, 8 bytes: not known
    bool on = false;                     // +0x1C4
    // +0x1C5 not kept, 3 bytes: not known

 private:
    void find_ways(CComponent& added);                   // @ 0x001D6A00
};

// A pointer to an entity that is null once the entity is gone.
class EntityHandle {
 public:
    explicit EntityHandle(CEntity& to) {                 // @ 0x001EEBD4, 0x001C310C
        if (!to.link) to.link = std::make_shared<CEntity*>(&to);
        m_link = to.link;
    }
    CEntity* get() const { return *m_link; }

 private:
    std::shared_ptr<CEntity*> m_link;
};

// Of 0x1A8290's flags; docs/entities.md has the others.
enum EntityFlag : uint8_t { kListed = 0x02, kBeginsPlay = 0x04, kFlag118 = 0x10, kWaitsForGroup = 0x20, kStaysOff = 0x80 };

// A new entity of that class, with its parts, told what the file says, at 0, 0, 0. Null without a class. Its name is that one or, if
// something in the lists has it, one like it. With kListed the lists own it, else the caller does. @ 0x001A8290, with 0x001A4C24
CEntity* make_entity(EntityLists& lists, const char* name, CCharClass* of, uint8_t flags);

}  // namespace msr::game

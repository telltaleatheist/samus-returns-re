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
    void turn(bool to_on);                               // @ 0x001B9B64
    // For the part it names, or for all when it names none. A function of the part's class goes first. @ 0x001E9714
    void call(FunctionCall& given);

    CComponent* part(const StringId& name) const;        // the first of that name, or null. @ 0x001E9878
    CComponent* way(Way which) const { return ways[static_cast<size_t>(which)]; }
    bool in_play() const { return !waits_for_group || group; }

    // +0x08 not kept, 24 bytes: a chain that nothing ported fills
    // +0x20 not kept, 24 bytes: the names of its class's sounds (docs/actor-files.md)
    // +0x38 not kept, 4 bytes, 1 at first: not known
    StringId name;                       // +0x3C
    // +0x40 not kept, 1 byte: whether it is on its way out (0x18002C)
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
    // +0xE0 not kept, 56 bytes: not known, but for +0xF4, the seconds until it goes (DelMeIn), -1 for never
    bool m118 = false;                   // +0x118
    float drift_factor = 1.0f;           // +0x11C, how much Phase Drift slows it
    bool waits_for_group = true;         // +0x120, not in play until a group turns it on
    // +0x124 not kept, 4 bytes: what it shares with the pointers to it (0x1A844C)
    std::array<CComponent*, static_cast<size_t>(Way::kCount)> ways{};   // +0x128
    // +0x1BC not kept, 8 bytes: not known
    bool on = false;                     // +0x1C4
    // +0x1C5 not kept, 3 bytes: not known

 private:
    void find_ways(CComponent& added);                   // @ 0x001D6A00
};

// Of 0x1A8290's flags; the others are its caller's work (docs/entities.md).
enum EntityFlag : uint8_t { kBeginsPlay = 0x04, kFlag118 = 0x10, kWaitsForGroup = 0x20, kStaysOff = 0x80 };

// A new entity of that class, with its parts, told what the file says. Null without a class. The caller has made sure that no
// other has its name. @ 0x001A8290, with 0x001A4C24
std::unique_ptr<CEntity> make_entity(const StringId& name, CCharClass* of, uint8_t flags);

}  // namespace msr::game

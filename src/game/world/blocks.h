// A level's blocks that break, or that cover something: what stands where, in groups that sub-areas turn on and off, and the walls around each group.
// docs/blocks.md.
#pragma once
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "game/base/string_id.h"
#include "game/collision/collider.h"
#include "game/data/pack_files.h"
#include "game/math/matrix.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"

namespace msr::game {

class Blackboard;
struct PoolItem;
class BlockListener;
class Space;
class SubAreas;
struct Touch;
class BlockGroup;
struct NavPolygon;

// By what breaks it.
enum class BlockKind : uint8_t { kUndefined, kPowerBeam, kBomb, kMissile, kSuperMissile, kPowerBomb, kScrewAttack, kWeight, kBaby };
constexpr uint32_t kBlockKinds = 9;
BlockKind block_kind_of(std::string_view name);      // @ 0x00179F3C, kUndefined for a name that isn't one

enum class BlockState : uint8_t { kCovered, kStanding, kBroken };

// Which weapons uncover a block that they don't break.
enum class Uncovers : uint32_t { kAnyWeapon, kAnyWeaponButBeams, kNone };
struct BlockRules {
    Uncovers m_uncovers = Uncovers::kAnyWeaponButBeams;   // the manager's +0x98
    bool m_hits_are_locked = false;                       // +0x1C4, a weapon does nothing to any block
};
inline BlockRules g_block_rules;                     // scripts set them, and they outlast a level

// What a weapon did to a block.
enum class BlockHit : uint8_t { kWasBroken, kBroke, kHeld };

struct Block {                                       // @ 0x00181ABC
    static constexpr uint32_t k3dsSize = 0x50;

    // +0x00 not kept, 4 bytes: which of its group's it is
    BlockKind m_kind = BlockKind::kUndefined;        // +0x04, bits 5 to 9; bit 0 is always set
    uint32_t m_column = 0;                           // +0x08
    uint32_t m_row = 0;                              // +0x0C, from below
    float m_back_in = 0;                             // +0x10, broken: the seconds left
    float m_back_after = 0;                          // +0x14, 0: never
    float m_off_since = 0;                           // +0x18, on the game's clock, 0: its group is on
    float m_grows_for = 0.5f;                        // +0x1C, the seconds in which it comes back
    float m_grows_in = 0;                            // +0x20, those left
    StringId m_cover;                                // +0x24, the scenery in front of it
    StringId m_shared_cover;                         // +0x28, one that is gone for good with the first block behind it
    Vector2 m_at{0, 0};                              // +0x2C, its lower left corner
    BlockGroup* m_group = nullptr;                   // +0x34
    BlockState m_state = BlockState::kStanding;      // +0x38
    bool m39 = false;                                // +0x39, the file's: it hides a way that the map then shows
    float m_gives_in = -1.0f;                        // +0x3C, a weight's block that someone stands on while time is slow: the seconds left, below 0: no one
    float m_gives_after = 0.1f;                      // +0x40
    PoolItem* m_item = nullptr;                      // +0x44, what is seen of it
    NavPolygon* m_fills = nullptr;                   // +0x48, there with a function (0x001E51BC): the polygon of the creatures' ways that is open while it is broken
    // +0x4C not kept, 4 bytes: that function
};

// vtable 0x00798340
class BlockGroup {                                   // @ 0x00186958, 0x001A94E0
 public:
    static constexpr uint32_t k3dsSize = 0xA8;
    static constexpr uint32_t kNone = 0xFFFFFFFF;

    BlockGroup(uint32_t id, uint32_t room);          // and 0x00164094
    ~BlockGroup();                                   // @ 0x0014B228
    BlockGroup(const BlockGroup&) = delete;

    Block* add(BlockKind kind, const Vector3& at);   // @ 0x00163F50, null when the room is full
    bool finish();                                   // @ 0x00164170: what is where, and its walls. False for one that is far too large
    void find_walls();                               // @ 0x001BBE5C
    const Block* at(uint32_t column, uint32_t row) const;   // null where there is none
    // The block that was touched at that place, on the way that a line went; the nearest cell for a place outside. @ 0x005B4B04, 0x005B4980
    Block* touched(const Vector3& at, const Vector3* toward);
    // Those that a circle meets and that aren't broken, ten at most. @ 0x005B4364, 0x00538D94, less its list of where it meets them
    std::vector<Block*> within(const Vector2& middle, float radius);

    uint32_t m_id;                                   // +0x08, from 1 in the file's order
    bool m_on = false;                               // +0x0C
    // +0x0D not kept, 1 byte: always 1
    Vector3 m_origin{0, 0, 0};                       // +0x10
    uint32_t m_columns = 0;                          // +0x1C
    uint32_t m_rows = 0;                             // +0x20
    Vector2 m_least{0, 0};                           // +0x24
    Vector2 m_most{0, 0};                            // +0x2C
    uint32_t m_room;                                 // +0x34
    std::vector<Block> m_blocks;                     // +0x38
    std::vector<uint32_t> m_grid;                    // +0x44, by row: which block is there, or kNone
    // +0x48 not kept, 88 bytes: its box, and the four lines around it, which nothing ported asks for
    Collider m_collider;                             // +0xA0

 private:
    struct Cell { uint32_t column, row; };

    bool is_solid(uint32_t column, uint32_t row) const;
    Vector2 place_of(Cell cell) const;
    bool fill(std::vector<uint8_t>& seen, std::vector<uint8_t>& done, Cell cell, bool solid) const;   // @ 0x001EBA78
    void trace(Cell from, PolygonsShape& walls) const;        // in 0x001BBE5C
    void trace_hole(Cell from, PolygonsShape& walls) const;   // the same

    std::vector<Vector2> m_places;                   // +0x40, until finish()
};

// The object at the game's +0x13D0.
class Blocks {
 public:
    explicit Blocks(Space& space) : m_space(space) {}
    ~Blocks();                                       // @ 0x00135BF4
    Blocks(const Blocks&) = delete;

    bool read(data::Bytes bytes);                    // @ 0x0014B6DC, a .bmsbk. False for a damaged one
    // What a level's section remembers, the bits of two numbers: which super missile and power bomb blocks are broken, and which shared covers are gone. Those that
    // aren't are put on. @ 0x0014C6A8
    void take_back(Blackboard& from, uint32_t section);
    void keep(Blackboard& to, uint32_t section) const;   // @ 0x001AB1F8
    // Those that no sub-area has, in a group of their own. @ 0x00161094
    void gather_loose(SubAreas& sub_areas);
    // To be called until it says it is done: the first call lists the groups, and each one after that turns 31, whatever the name. @ 0x00188D74
    bool turn_group(const StringId& name, bool on);
    // The same, but for what `staying` has too; without such a group, all. @ 0x00166038
    bool turn_group(const StringId& name, bool on, const StringId& staying);
    void turn(BlockGroup& group, bool on);           // and the Scan Pulse hears of it. @ 0x00186844
    // One more, in a group of its own that is on, before an item that lies there; with scenery before it that is covered. In 0x003ACE04
    Block* hide_item(BlockKind kind, const Vector3& at, const StringId& cover);

    void set_state(Block& block, BlockState state, bool quiet);   // @ 0x0015D7AC
    // A weapon hits it: `breaks` has a bit for each kind that it breaks, `weapon` is what it is (Shot::m_bits). In 0x00547980 and 0x002E3234
    BlockHit hit(Block& block, uint32_t breaks, uint32_t weapon);
    void stand_on(Block& block);                     // by one who is heavy enough. @ 0x002B3654
    // Of all groups that are on. In 0x001218EC, and 0x00135480
    void step(float delta);
    void put_back(uint32_t group);                   // all of the group of that id, as the level began with them. @ 0x00391EBC, 0x002B36B4
    BlockGroup* group_of(const Collider& collider);  // null when it is none's
    Block* find(uint32_t group, uint32_t number);    // of the group of that id, null when there is none. @ 0x001BCF98, 0x001D8540

    using Groups = std::vector<BlockGroup*>;
    const Groups* find(const StringId& name) const;               // null: none of that name
    std::vector<std::unique_ptr<BlockGroup>> m_groups;            // +0x58, in the order they were made
    std::vector<std::pair<StringId, Groups>> m_named;             // +0x04, the last of a name counts
    BlockListener* m_listener = nullptr;                          // +0x94, told of each that breaks

 private:
    struct Cover {
        StringId name;
        bool is_gone;                                // a bit at +0x1A8, clear
    };
    struct Turning {
        BlockGroup* group;
        bool on;
    };
    static constexpr uint32_t kRemembered = 32;      // +0x1B4, of the shared covers and as many blocks

    BlockGroup& make_group(uint32_t room);           // @ 0x001662DC
    Groups& name_group(const StringId& name);        // @ 0x00188A44
    void turn_off(Block& block);                     // @ 0x001A62A8
    void turn_on(Block& block);                      // @ 0x001A63CC
    void turn_shared_cover(const StringId& name);    // @ 0x001C8AA0, as it is remembered
    void drop_shared_cover(const StringId& name);    // @ 0x00188F64
    bool go_on();                                    // @ 0x00189088
    void step(Block& block, float delta);            // @ 0x00144F88

    Space& m_space;
    std::vector<Block*> m_for_good;                  // +0x9C, super missile and power bomb blocks in the file's order; the original has room for 32
    std::vector<Cover> m_covers;                     // +0x120
    std::vector<Turning> m_turning;                  // +0x1C8
    int32_t m_left = 0;                              // +0x1E0
};

const StringId& loose_blocks();                      // @ 0x00705A98

// Samus on an edge of the level.
struct Hanging {
    Vector2 at;
    bool climbs;                                     // then she needs twice the room
};
// Whether nothing is where the block comes back: no one on the layer "BREAKABLE_TILE_BLOCKER", nor Samus hanging right beside it or below. @ 0x001D8160
bool block_has_room(const Block& block, Space& space, const Hanging* samus);

// The level's, for the shots and for who stands on them.
extern Blocks* g_level_blocks;                       // null without a level
// Null for a touch of something else. For a contact that doesn't say its direction another may be given.
Block* find_block(const Touch& touch, const Vector3* otherwise = nullptr);
// Without a level's blocks none is broken.
void keep_level_blocks(Blackboard& to, uint32_t section);
Vector2 middle_of(const Block& block);
BlockHit hit_block(Block& block, uint32_t breaks, uint32_t weapon);

// What it needs of the level, in level_loading_steps.cpp.
void turn_scenery_at_once(const StringId& name, bool on);          // 0x001D6224 with its last argument 1
PoolItem* show_block(BlockKind kind, const Matrix& place);         // 0x001E96A8, null without its model
void hide_block(PoolItem& item);                                   // 0x001D61E4
void block_group_has_turned(BlockGroup& group, bool on);     // the Scan Pulse of who plays hears of it: 0x001AACA0
void block_has_changed(const Block& block, BlockState from, bool quiet);   // 0x00180FC4
void show_block_change(const Block& block, BlockState from, bool quiet);   // its effects
bool block_may_come_back(const Block& block);                      // block_has_room, there
float seconds_of_blocks();                                         // 0x001BD4FC

}  // namespace msr::game

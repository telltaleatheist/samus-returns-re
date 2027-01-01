#include "game/world/blocks.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "crt/arm_float.h"
#include "game/collision/contact.h"
#include "game/collision/shape.h"
#include "game/collision/shape_tests.h"
#include "game/collision/space.h"
#include "game/graphics/item_pools.h"
#include "game/world/block_listener.h"
#include "game/world/entity.h"
#include "game/world/nav_mesh.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

constexpr float kSize = 100.0f, kPart = 0.01f;       // of a block, and one by it
constexpr size_t kHead = 8;                          // what the file is, and its version: nothing looks at them
constexpr uint64_t kMostCells = 1 << 12;           // the largest group of the cartridge has 32

// To the next line between blocks, less half a block. In 0x00163F50
float snapped(float x) { return std::ceil((x - 50.0f) * kPart) * kSize - 50.0f; }
float on_grid(float x) { return float(crt::to_s32(x * kPart + 0.5f)) * kSize; }   // in 0x00164170

float between_0_and_1(float x) { return !(x > 0.0f) ? 0.0f : x >= 1.0f ? 1.0f : x; }

// Where its model stands, which grows out of the middle as it comes back. 0x001EBA3C, 0x001D8508, 0x001EB854
Matrix place_of_model(const Block& block) {
    const float left = between_0_and_1(block.m_grows_in / block.m_grows_for);
    const float wide = between_0_and_1((1.0f - left) - 0.1f) * 0x1.1c71c8p0f, deep = between_0_and_1((1.0f - left) - 0.75f) * 4.0f;
    const float scale = (wide * wide) * (wide * wide), aside = kSize * 0.5f * (1.0f - scale);
    const Vector3 at{block.m_at.x + aside, block.m_at.y + aside, block.m_group->m_origin.z};
    return place_turn_and_scale(at, {0, 0, 0}, {scale, scale, (deep * deep) * (deep * deep)});
}

void turn_scenery(const StringId& name, bool on) {
    while (!turn_scenery_group(name, on, nullptr)) {}
}

void hide(Block& block) {
    if (block.m_item) hide_block(*std::exchange(block.m_item, nullptr));
}

// @ 0x001A6330
void grow(Block& block) {
    if (block.m_item) LargeItemPool::move(*block.m_item, place_of_model(block));
}

// Placed twice: first as it is when it is whole. 0x001C67D0
void show(Block& block) {
    hide(block);
    block.m_item = show_block(block.m_kind, place_turn_and_scale({block.m_at.x, block.m_at.y, block.m_group->m_origin.z}, {0, 0, 0}, {1, 1, 1}));
    grow(block);
}

// Creatures can go where it was, or no longer. @ 0x001E51BC
void tell_ways(const Block& block) {
    if (block.m_fills) block.m_fills->set_open(block.m_state == BlockState::kBroken);
}

}  // namespace

Blocks* g_level_blocks = nullptr;

Vector2 middle_of(const Block& block) { return {crt::canonical(block.m_at.x + kSize * 0.5f), crt::canonical(block.m_at.y + kSize * 0.5f)}; }

BlockKind block_kind_of(std::string_view name) {
    constexpr std::string_view kNames[kBlockKinds] = {"undefined", "power_beam", "bomb", "missile", "super_missile", "power_bomb", "screw_attack", "weight", "baby"};
    const auto at = std::find(std::begin(kNames), std::end(kNames), name);
    return at == std::end(kNames) ? BlockKind::kUndefined : BlockKind(at - std::begin(kNames));
}

const StringId& loose_blocks() {
    static const StringId name("bg_SubArea__NO_SUBAREA_RUNTIME");
    return name;
}

// --- a group ---

BlockGroup::BlockGroup(uint32_t id, uint32_t room) : m_id(id), m_room(room) {
    m_collider.m_whose = Whose::kBlocks;
    m_collider.m_in_tree = m_collider.m8A = m_collider.m_bounds_grow = true;
    m_collider.set_layers(kAi | kPlayerCollisions | kHittableProp);
    m_collider.m_shape = std::make_unique<PolygonsShape>();
}

BlockGroup::~BlockGroup() {
    for (Block& block : m_blocks) hide(block);
    if (m_collider.m_space) m_collider.m_space->remove(m_collider);
}

Block* BlockGroup::add(BlockKind kind, const Vector3& at) {
    if (m_blocks.size() >= m_room) return nullptr;
    const Vector2 place{snapped(at.x), snapped(at.y)};
    if (m_blocks.empty()) {
        m_origin.z = at.z;
        m_least = m_most = place;
    } else {                                         // it is the file's place that decides
        if (at.x < m_least.x) m_least.x = place.x;
        if (at.y < m_least.y) m_least.y = place.y;
        if (m_most.x < at.x) m_most.x = place.x;
        if (m_most.y < at.y) m_most.y = place.y;
    }
    m_places.push_back(place);
    Block& block = m_blocks.emplace_back();
    block.m_kind = kind;
    return &block;
}

bool BlockGroup::finish() {
    m_most = {on_grid(m_most.x), on_grid(m_most.y)};
    m_least = {on_grid(m_least.x), on_grid(m_least.y)};
    m_origin = {m_least.x, m_least.y, m_origin.z};
    m_columns = crt::to_u32((m_most.x - m_least.x) * kPart) + 1;
    m_rows = crt::to_u32((m_most.y - m_least.y) * kPart) + 1;
    if (!m_columns || !m_rows || uint64_t(m_columns) * m_rows > kMostCells) return false;
    m_grid.assign(size_t(m_columns) * m_rows, kNone);
    for (uint32_t i = 0; i < m_blocks.size(); ++i) {
        Block& block = m_blocks[i];
        block.m_group = this;
        block.m_column = uint32_t(crt::to_s32((m_places[i].x - m_origin.x) * kPart + 0.5f));
        block.m_row = uint32_t(crt::to_s32((m_places[i].y - m_origin.y) * kPart + 0.5f));
        block.m_at = {m_origin.x + float(block.m_column) * kSize, m_origin.y + float(block.m_row) * kSize};
        // FIX (A): the original writes outside for one that isn't within the group's edges
        if (block.m_column < m_columns && block.m_row < m_rows) m_grid[block.m_row * m_columns + block.m_column] = i;
    }
    m_places = {};
    find_walls();
    return true;
}

Block* BlockGroup::touched(const Vector3& at, const Vector3* toward) {
    constexpr float kNear = 0.001f;
    // On a line between two cells it is the one that the line went into.
    const auto cell = [](float x, float origin, const float* way, uint32_t count) {
        float in = std::floor((x - origin + kNear) * kPart);
        if (way && *way < 0) {
            const float off = x - std::floor(x + 0.5f);
            if (off - kNear <= 0 && off + kNear >= 0) in -= 1;
        }
        const float last = float(count - 1);
        return crt::to_u32(in <= 0 ? 0 : in >= last ? last : in);
    };
    return const_cast<Block*>(this->at(cell(at.x, m_origin.x, toward ? &toward->x : nullptr, m_columns), cell(at.y, m_origin.y, toward ? &toward->y : nullptr, m_rows)));
}

// The original first asks whether the middle's cell is near the group, but that one is always within it (0x005B4980), so that never fails.
std::vector<Block*> BlockGroup::within(const Vector2& middle, float radius) {
    constexpr size_t kMost = 10;
    std::vector<Block*> found;
    for (Block& block : m_blocks) {
        if (block.m_state == BlockState::kBroken || found.size() == kMost) continue;
        Contacts contacts;
        box_meets_circle({block.m_at, {block.m_at.x + kSize, block.m_at.y + kSize}}, middle, radius, true, contacts);
        if (contacts.m_count) found.push_back(&block);
    }
    return found;
}

// --- all of them ---

Blocks::~Blocks() = default;

BlockGroup& Blocks::make_group(uint32_t room) { return *m_groups.emplace_back(std::make_unique<BlockGroup>(uint32_t(m_groups.size() + 1), room)); }
Blocks::Groups& Blocks::name_group(const StringId& name) { return m_named.emplace_back(name, Groups()).second; }

const Blocks::Groups* Blocks::find(const StringId& name) const {
    const auto at = std::find_if(m_named.rbegin(), m_named.rend(), [&](const auto& one) { return one.first == name; });
    return at == m_named.rend() ? nullptr : &at->second;
}

// FIX (A): a damaged file ends it, where the original reads on; a block that its group has no room for is left out, where it writes to null.
bool Blocks::read(data::Bytes bytes) {
    data::FileReader file(bytes);
    file.skip(kHead);
    const size_t before = m_groups.size();           // those that hide items
    const auto count = file.take<int32_t>();
    for (int32_t i = 0; i < count && file.good(); ++i) {
        const auto room = file.take<uint32_t>();
        const auto sets = file.take<int32_t>();
        const bool together = file.flag();           // else each block is a group
        BlockGroup* group = &make_group(room);
        for (int32_t set = 0; set < sets && file.good(); ++set) {
            const BlockKind kind = block_kind_of(file.text());
            const auto blocks = file.take<int32_t>();
            for (int32_t j = 0; j < blocks && file.good(); ++j) {
                const auto at = file.take<Vector3>();
                const auto flag = file.take<int32_t>();
                file.skip(sizeof(int32_t));
                const auto back_after = file.take<float>();
                const StringId cover(file.text()), shared(file.text());
                if (!file.good()) break;
                Block* const block = group->add(kind, at);
                if (!block) continue;
                block->m_group = group;
                block->m_back_after = back_after;
                block->m39 = flag == 1;
                block->m_shared_cover = shared;
                if (!shared.empty() && std::none_of(m_covers.begin(), m_covers.end(), [&](const Cover& one) { return one.name == shared; }))
                    m_covers.push_back({shared, false});   // 0x00165F80
                block->m_cover = cover;
                set_state(*block, cover.empty() ? BlockState::kStanding : BlockState::kCovered, false);
                if (together || (set == sets - 1 && j == blocks - 1)) continue;
                if (!group->finish()) return false;
                group = &make_group(room);
            }
        }
        if (!file.good() || !group->finish()) return false;
    }
    for (size_t i = before; i < m_groups.size(); ++i)   // not as they are added, as they move while a group grows
        for (Block& block : m_groups[i]->m_blocks)
            if (block.m_kind == BlockKind::kSuperMissile || block.m_kind == BlockKind::kPowerBomb) m_for_good.push_back(&block);
    const auto names = file.take<int32_t>();
    for (int32_t i = 0; i < names && file.good(); ++i) {
        const StringId name(file.text());
        Groups& named = name_group(name);
        for (auto left = file.take<int32_t>(); left > 0 && file.good(); --left)
            if (const auto index = file.take<uint32_t>(); index < m_groups.size() - before) named.push_back(m_groups[before + index].get());
    }
    return file.good();
}

Block* Blocks::hide_item(BlockKind kind, const Vector3& at, const StringId& cover) {
    const auto whole = [](float x) { return float(crt::to_s32(x > 0 ? x + 0.1f : x - 0.1f)); };
    BlockGroup& group = make_group(1);
    turn(group, true);
    Block& block = *group.add(kind, {whole(crt::canonical(at.x - 50.0f)), whole(at.y), at.z});
    block.m_group = &group;
    block.m_cover = cover;
    set_state(block, cover.empty() ? BlockState::kStanding : BlockState::kCovered, true);
    group.finish();
    return &block;
}

void Blocks::gather_loose(SubAreas& sub_areas) {
    Groups loose;
    for (const auto& group : m_groups) loose.push_back(group.get());
    for (const SubAreaState& state : sub_areas)
        for (const SubAreaSetup& setup : state.m_area->m_setups)
            if (const Groups* const its = find(group_of_part(*state.m_area, &setup, kBlocksPart)))
                for (BlockGroup* const group : *its)
                    if (const auto at = std::find(loose.begin(), loose.end(), group); at != loose.end()) loose.erase(at);
    if (!loose.empty()) name_group(loose_blocks()) = std::move(loose);
}

// --- turning ---

bool Blocks::turn_group(const StringId& name, bool on) {
    if (!m_turning.empty()) return go_on();
    m_left = -1;
    const Groups* const groups = find(name);
    if (!groups) return true;
    for (size_t i = groups->size(); i-- > 0;) m_turning.push_back({(*groups)[i], on});
    return m_turning.empty();
}

bool Blocks::turn_group(const StringId& name, bool on, const StringId& staying) {
    if (!m_turning.empty()) return go_on();
    m_left = -1;
    const Groups* const others = find(staying);
    if (!others) return turn_group(name, on);
    const Groups* const groups = find(name);
    if (!groups) return true;
    auto other = others->begin();                    // both lists go by number
    for (BlockGroup* const group : *groups) {
        while (other != others->end() && (*other)->m_id < group->m_id) ++other;
        if (other == others->end() || *other != group) m_turning.push_back({group, on});
    }
    return m_turning.empty();
}

// From the last.
bool Blocks::go_on() {
    if (m_left < 1) m_left = int32_t(m_turning.size());
    for (int left = 31; left > 0 && m_left > 0; --left) {
        const Turning one = m_turning[--m_left];
        turn(*one.group, one.on);
    }
    if (m_left > 0) return false;
    m_turning.clear();
    return true;
}

void Blocks::turn(BlockGroup& group, bool on) {
    if (group.m_on == on) return;
    group.m_on = on;
    if (on) {
        m_space.add(group.m_collider);
        for (Block& block : group.m_blocks) turn_on(block);
    } else {
        for (Block& block : group.m_blocks) turn_off(block);
        m_space.remove(group.m_collider);
    }
    block_group_has_turned(group, on);
}

void Blocks::turn_off(Block& block) {
    if (!block.m_cover.empty()) turn_scenery(block.m_cover, false);
    block.m_off_since = seconds_of_blocks();
    hide(block);
}

void Blocks::turn_on(Block& block) {
    const bool for_good = block.m_kind == BlockKind::kSuperMissile || block.m_kind == BlockKind::kPowerBomb || block.m_kind == BlockKind::kBaby;
    if (block.m_state == BlockState::kBroken && block.m_off_since != 0.0f && block_may_come_back(block) && !for_good && block.m_back_after > 0.0f) {
        const float away = seconds_of_blocks() - block.m_off_since;
        if (away < block.m_back_in) {
            block.m_back_in -= away;
        } else {
            block.m_back_in = block.m_grows_in = 0;
            block.m_state = BlockState::kStanding;
            show(block);
            block.m_group->find_walls();
            tell_ways(block);
        }
    }
    block.m_off_since = 0;
    if (!block.m_cover.empty()) turn_scenery(block.m_cover, block.m_state == BlockState::kCovered);
    if (!block.m_shared_cover.empty()) turn_shared_cover(block.m_shared_cover);
    if (block.m_state == BlockState::kStanding) {
        block.m_grows_in = 0;
        show(block);
    }
    if (block.m_state != BlockState::kCovered && !block.m_cover.empty()) turn_scenery(block.m_cover, false);
}

void Blocks::turn_shared_cover(const StringId& name) {
    for (const Cover& cover : m_covers)
        if (cover.name == name) return turn_scenery(name, !cover.is_gone);
}

void Blocks::drop_shared_cover(const StringId& name) {
    for (uint32_t i = 0; i < m_covers.size(); ++i) {
        if (!(m_covers[i].name == name)) continue;
        turn_scenery_at_once(name, false);
        if (i < kRemembered) m_covers[i].is_gone = true;
        return;
    }
}

void Blocks::set_state(Block& block, BlockState state, bool quiet) {
    const BlockState from = block.m_state;
    if (from == state) return;                       // for one that stands the original does 0x001BCE0C again, which isn't ported
    const bool on = block.m_group->m_on;
    if (from != BlockState::kBroken && on) {
        if (from == BlockState::kCovered && !block.m_cover.empty()) turn_scenery_at_once(block.m_cover, false);
        if (!block.m_shared_cover.empty()) drop_shared_cover(block.m_shared_cover);
    }
    block.m_state = state;
    switch (state) {
        case BlockState::kCovered:
            hide(block);
            if (on && !block.m_cover.empty()) turn_scenery(block.m_cover, true);
            break;
        case BlockState::kStanding: show(block); break;
        case BlockState::kBroken:
            hide(block);
            block.m_back_in = block.m_back_after;
            block.m_grows_in = block.m_grows_for;
            break;
    }
    block_has_changed(block, from, quiet);
    if (state == BlockState::kBroken) {              // 0x0019DE74
        block.m_group->find_walls();
        if (m_listener) m_listener->block_broke();
    }
    tell_ways(block);
}

// --- breaking, and coming back ---

BlockHit Blocks::hit(Block& block, uint32_t breaks, uint32_t weapon) {
    constexpr uint32_t kBeams = 0x406003;
    if (block.m_state == BlockState::kBroken) return BlockHit::kWasBroken;
    if (breaks >> uint32_t(block.m_kind) & 1) {
        set_state(block, BlockState::kBroken, false);
        return BlockHit::kBroke;
    }
    const Uncovers by = g_block_rules.m_uncovers;
    if (by == Uncovers::kAnyWeapon || (by == Uncovers::kAnyWeaponButBeams && !(weapon & kBeams))) set_state(block, BlockState::kStanding, false);
    return BlockHit::kHeld;
}

void Blocks::stand_on(Block& block) {
    if (block.m_gives_in < 0) block.m_gives_in = block.m_gives_after;
    if (block.m_kind == BlockKind::kWeight && g_time_speed != 1.0f) return;
    block.m_gives_in = -1.0f;
    set_state(block, BlockState::kBroken, false);
}

void Blocks::step(float delta) {
    for (const auto& group : m_groups) {
        if (!group->m_on) continue;
        for (Block& block : group->m_blocks) step(block, delta);
    }
}

void Blocks::step(Block& block, float delta) {
    constexpr float kAgainIn = 0.3f, kWeightAgainIn = 1e-5f, kSlowly = 0.4f;
    const float speed = g_time_speed;
    const bool gives = block.m_kind == BlockKind::kWeight;
    if (block.m_state == BlockState::kBroken) {
        if (!(block.m_back_after > 0 && block.m_back_in > 0)) return;
        block.m_back_in -= delta * speed;
        if (block.m_back_in > 0) return;
        if (!block_may_come_back(block)) {
            block.m_back_in = gives ? kWeightAgainIn : kAgainIn;
            return;
        }
        block.m_back_in = 0;
        set_state(block, BlockState::kStanding, false);
        block.m_group->find_walls();
        return;
    }
    if (block.m_grows_in > 0 && block.m_state == BlockState::kStanding) {
        const float left = block.m_grows_in - delta * (speed == 1.0f ? 1.0f : kSlowly);
        block.m_grows_in = left < 0 ? 0 : left;
        grow(block);
    }
    if (!gives || !(block.m_gives_in >= 0)) return;
    block.m_gives_in -= delta * speed;
    if (!(block.m_gives_in < 0) && speed < 1.0f) return;
    block.m_gives_in = -1.0f;
    set_state(block, BlockState::kBroken, false);
}

bool block_has_room(const Block& block, Space& space, const Hanging* samus) {
    constexpr float kHalf = kSize * 0.5f, kNothing = 0x1p-23f, kBeside = 1.1f;
    BoxShape box;
    box.m_least = block.m_at;
    box.m_most = {block.m_at.x + kSize, block.m_at.y + kSize};
    if (space.test_shape(kBreakableTileBlocker, box, scale_matrix(1, 1, 1), nullptr)) return false;
    if (!samus) return true;
    const float above = block.m_at.y + kHalf - samus->at.y, aside = block.m_at.x + kHalf - samus->at.x;
    if (above < -kNothing || above > (samus->climbs ? kSize * 2 : kSize) + kNothing) return true;
    if (block.m_at.x < samus->at.x) return aside >= 0 || aside <= kSize * -kBeside;
    return aside <= 0 || aside >= kSize * kBeside;
}

Block* Blocks::find(uint32_t group, uint32_t number) {
    BlockGroup* const its = group - 1 < m_groups.size() ? m_groups[group - 1].get() : nullptr;   // the ids are from 1, in this order
    return its && number < its->m_blocks.size() ? &its->m_blocks[number] : nullptr;
}

void Blocks::put_back(uint32_t group) {
    BlockGroup* const its = group - 1 < m_groups.size() ? m_groups[group - 1].get() : nullptr;
    if (!its || its->m_blocks.empty()) return;
    for (Block& each : its->m_blocks) set_state(each, each.m_cover.empty() ? BlockState::kStanding : BlockState::kCovered, false);
    its->find_walls();
}

BlockGroup* Blocks::group_of(const Collider& collider) {
    if (collider.m_whose != Whose::kBlocks) return nullptr;
    const auto at = std::find_if(m_groups.begin(), m_groups.end(), [&](const auto& group) { return &group->m_collider == &collider; });
    return at == m_groups.end() ? nullptr : at->get();
}

Block* find_block(const Touch& touch, const Vector3* otherwise) {
    const Collider* const collider = touch.m_collider.get();
    BlockGroup* const group = collider && g_level_blocks ? g_level_blocks->group_of(*collider) : nullptr;
    const Contact& contact = touch.m_contact;
    return group ? group->touched(contact.m_at, contact.m_says & Contact::kToward ? &contact.m_toward : otherwise) : nullptr;
}

BlockHit hit_block(Block& block, uint32_t breaks, uint32_t weapon) { return g_level_blocks->hit(block, breaks, weapon); }

}  // namespace msr::game

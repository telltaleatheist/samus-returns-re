// What a block shows when it breaks, is uncovered or comes back. docs/effects.md, "Fired once".
#include "game/graphics/shared_effects.h"
#include "crt/random.h"
#include "game/sound/game_sounds.h"
#include "game/world/blocks.h"

namespace msr::game {

namespace {

constexpr float kColors[kBlockKinds][4] = {          // 0x007C46A0, by BlockKind
    {0, 1, 0.5f, 1}, {0.5f, 0.5f, 0.5f, 1}, {1, 0, 0.75f, 1}, {1, 0.1f, 0, 1}, {0.1f, 1, 0, 1}, {1, 1, 0.25f, 1}, {1, 0.5f, 0.05f, 1}, {0.8f, 0.5f, 0.01f, 1}, {0.05f, 0.5f, 1, 1}};

const StringId& explosion_of(BlockKind kind) {
    static const StringId kAny("maps/blocks/breakable_block_undefined/fx/explosion.bcptl"), kWeights("maps/blocks/breakable_block_weight/fx/explosion.bcptl"),
        kBabys("maps/blocks/breakable_block_baby/fx/explosion.bcptl");
    return kind == BlockKind::kWeight ? kWeights : kind == BlockKind::kBaby ? kBabys : kAny;
}

}  // namespace

// A covered block that breaks at once explodes, one that is only uncovered ruptures, and that has no color.
void show_block_change(const Block& block, BlockState from, bool quiet) {
    static const StringId kRupture("maps/blocks/breakable_block_undefined/fx/rupture.bcptl"), kRespawn("maps/blocks/breakable_block_undefined/fx/respawn.bcptl");
    constexpr float kSpeed = 0.4f;
    const BlockState to = block.m_state;
    if (quiet || to == BlockState::kCovered || (from == BlockState::kBroken && to != BlockState::kStanding)) return;
    const bool ruptures = from == BlockState::kCovered && to != BlockState::kBroken;
    const StringId& name = from == BlockState::kBroken ? kRespawn : ruptures ? kRupture : explosion_of(block.m_kind);
    // The angles are the original's: a scale of 1 where they belong, so each is turned by one radian about each axis.
    HeldEffect* const effect = shared_effects().fire(name, {block.m_at.x + 50.0f, block.m_at.y + 50.0f, 100.0f}, {1, 1, 1}, kSpeed, {1, 1, 1});
    if (!ruptures) tint(effect, kColors[uint32_t(block.m_kind)]);
    static const StringId kBreaks[] = {StringId("generic/tile_break_01.wav"), StringId("generic/tile_break_02.wav"), StringId("generic/tile_break_03.wav"), StringId("generic/tile_break_04.wav")};
    static const StringId kComesBack[] = {StringId("generic/kaerb_elit_01.wav"), StringId("generic/kaerb_elit_02.wav")};
    const bool comes_back = from == BlockState::kBroken;
    const int32_t which = crt::random() % (comes_back ? 2 : 4);
    begin_sound_at({.file = comes_back ? kComesBack[which] : kBreaks[which], .volume = 0.8f, .pitch = which % 2 ? 1.3f : 1.2f}, {block.m_at.x + 50.0f, block.m_at.y + 50.0f, 100.0f}, comes_back ? 100.0f : 400.0f, comes_back ? 1100.0f : 1200.0f);
}

}  // namespace msr::game

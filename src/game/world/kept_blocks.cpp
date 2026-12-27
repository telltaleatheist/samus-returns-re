// What a save keeps of a level's blocks. docs/blocks.md, "Saves".
#include "game/engine/blackboard.h"
#include "game/world/blocks.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

constexpr uint32_t kAll = 0xFFFFFFFF;                // none is broken

// Each the first of four (0x00756F58, 0x00756F68). One number is enough for what is remembered.
const StringId kBlocks("PB_AND_SM_0"), kCovers("VIGNETTE_0");

}  // namespace

void Blocks::take_back(Blackboard& from, uint32_t section) {
    uint32_t whole = kAll, there = kAll;
    from.get_bits(section, kBlocks, &whole);
    for (uint32_t i = 0; i < m_for_good.size() && i < kRemembered; ++i)
        if (!(whole >> i & 1)) set_state(*m_for_good[i], BlockState::kBroken, false);
    from.get_bits(section, kCovers, &there);
    for (uint32_t i = 0; i < m_covers.size(); ++i) {
        m_covers[i].is_gone = i < kRemembered && !(there >> i & 1);
        while (!turn_scenery_group(m_covers[i].name, !m_covers[i].is_gone, nullptr)) {}
    }
}

void Blocks::keep(Blackboard& to, uint32_t section) const {
    uint32_t whole = kAll, there = kAll;
    for (uint32_t i = 0; i < m_for_good.size() && i < kRemembered; ++i)
        if (m_for_good[i]->m_state == BlockState::kBroken) whole &= ~(1u << i);
    for (uint32_t i = 0; i < m_covers.size() && i < kRemembered; ++i)
        if (m_covers[i].is_gone) there &= ~(1u << i);
    to.set_bits(section, kBlocks, whole);
    to.set_bits(section, kCovers, there);
}

void keep_level_blocks(Blackboard& to, uint32_t section) {
    if (g_level_blocks) return g_level_blocks->keep(to, section);
    to.set_bits(section, kBlocks, kAll);
    to.set_bits(section, kCovers, kAll);
}

}  // namespace msr::game

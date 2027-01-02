// When a Metroid's death is known to the place where it was made, to its arena, to the detector and to the map, in steps since it was killed. For the tests in play.
#pragma once
#include <cstdint>
#include <cstdio>

#include "game/engine/game_object.h"
#include "game/menus/metroid_radar.h"
#include "game/world/arenas.h"
#include "game/world/dna_taking.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

namespace {

struct DeathTold {
    enum { kDNA, kPlace, kArena, kDetectorEnds, kCount };
    int32_t at[kCount] = {-1, -1, -1, -1};
    const msr::game::CSpawnGroupComponent* group = nullptr;

    void killed(const msr::game::CEntity& creature) {
        const msr::game::CSpawnPointComponent* const point = msr::game::point_of(creature);
        group = point ? point->spawn_group() : nullptr;
        now = 0;
    }
    // Each step from then on.
    void look() {
        using namespace msr::game;
        if (!group) return;
        auto* const level = static_cast<Scenario*>(game_entities().m_scenario);
        const Arena* const arena = *group->arena() ? level->m_arenas.find(msr::StringId(group->arena())) : nullptr;
        const CADNScannerUserComponent* const takes = dna_taking_of(*game_entities().m_first_player.get());
        const MetroidRadar* const detector = metroid_radar();
        const bool is[kCount] = {takes && takes->m_dna.get(), group->m_there == 0, arena && arena->m_all_dead, detector && detector->shows() == MetroidRadar::kNone};
        static const char* const kNames[kCount] = {"its DNA is out", "the place where it was made knows", "its arena is over", "the detector shows none"};
        for (int i = 0; i < kCount; ++i)
            if (is[i] && at[i] < 0) at[i] = now, std::printf("  %d steps after the kill: %s\n", now, kNames[i]);
        ++now;
    }
    bool with_dna_alone() const { return at[kDNA] > 0 && at[kPlace] >= at[kDNA] && at[kPlace] <= at[kDNA] + 1 && at[kDetectorEnds] > at[kDNA]; }

 private:
    int32_t now = 0;
};

}  // namespace

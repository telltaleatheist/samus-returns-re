// The game itself, without a window, and the sounds of a level's surroundings: which files the player of streams has open for them as Samus comes from one sub-area to another.
// By an argument the first level, that of Area 1 or that of Area 2, begun anew. She is put from one of its places to the next; at each the sound is the one that the level's files name for the
// sub-area with its setup there, alone once it has crossed. With MSR_TRACE each change is told.
#include <set>

#include "../world/alpha_in_play.h"

#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/world/sub_areas.h"
#include "game/world/surrounding_sounds.h"

namespace {

constexpr uint32_t kFirst = 240, kStay = 180, kVisits = 14;
const char* scenario = "s000_surface";
std::vector<CEntity*> places;
std::set<std::string> heard;
int crossed = 0;
bool both = false;

uint32_t open_now() { return g_sounds->streams().count(1u << sound::kSurroundings); }

std::string wrong_here() {
    const SubAreaState* const area = g_sub_areas->now();
    const SubAreaSetup* const setup = area ? area->setup() : nullptr;
    const SurroundingSound* const now = g_surrounding_sounds.now;
    const auto& all = g_surrounding_sounds.all;
    const bool has = setup && std::ranges::any_of(all, [&](const SurroundingSound& each) { return each.m_name == setup->m_sound; });
    if (has != (now != nullptr) || (now && !(now->m_name == setup->m_sound))) return "another sound is chosen than the setup names";
    if (!now || !*now->m_file.c_str()) return open_now() ? "one is open where there is none" : "";
    heard.insert(now->m_file.c_str());
    if (open_now() != 1) return std::to_string(open_now()) + " are open";
    return g_sounds->streams().is_there(now->m_file) ? "" : "it isn't open";
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(scenario), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    CEntity* const samus = game_entities().m_player.get();
    if (frame < kFirst || !samus) return;
    if (CLifeComponent* const life = life_of(*samus)) life->set_life(99, true);   // some places are in lava
    if (std::getenv("MSR_TRACE")) {
        static std::string before;
        const auto* const now = g_surrounding_sounds.now;
        const SubAreaState* const area = g_sub_areas->now();
        const std::string said = std::string(area ? area->m_area->m_name.c_str() : "-") + " " + (now ? now->m_name.c_str() : "none") + " open " + std::to_string(open_now());
        if (said != before) std::printf("  %u: %s\n", frame, said.c_str()), before = said;
    }
    if (frame == kFirst) {
        for (const EntityHandle& each : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors)
            if (CEntity* const one = each.get(); one && std::string_view(one->name.c_str()).starts_with("ST_")) places.push_back(one);
    }
    const uint32_t at = (frame - kFirst) % kStay, visit = (frame - kFirst) / kStay;
    both |= open_now() == 2;
    if (visit < kVisits && at == kStay - 1) {
        const std::string what = wrong_here();
        if (!what.empty()) check(false, "place " + std::to_string(visit) + ": " + what);
        crossed += both, both = false;
        if (visit < places.size()) samus->put_at(ground_under(*samus, places[visit]->place.place()));
    }
    if (frame == kFirst + kVisits * kStay) check(heard.size() >= 4 && crossed >= 5, "at each place the sound is its own; there were " + std::to_string(heard.size()) + ", which crossed " + std::to_string(crossed) + " times");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) scenario = argv[1];
    return play(kFirst + kVisits * kStay + 10, 2);
}

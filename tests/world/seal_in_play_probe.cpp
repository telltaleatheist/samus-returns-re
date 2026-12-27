// The game itself, without a window: the pool of acid above the first elevator. In it Samus loses energy each half second, from 1 to 14. It is drained, goes down and is gone, with the rooms around it as they are without it; then she can stand where it was.
// A checkpoint is kept, and a save goes on without it.
#include "used_in_play.h"

#include "game/world/hazardous_pool.h"
#include "game/world/player_info.h"
#include "game/world/sub_areas.h"
#include "game/world/trigger_component.h"

namespace {

CHazarousPoolComponent* pool() {
    const CEntity* const its = one_called("LE_HazarousPool");
    return its ? dynamic_cast<CHazarousPoolComponent*>(its->part(StringId("HAZAROUSPOOL"))) : nullptr;
}
// Beside the elevator, on the ground that the pool covers.
void put_below() {
    const Vector3 there = one_called("LE_Platform_Elevator_FromArea01")->place.place();
    put({there.x + 250, there.y + 100, 0}, -1);
}
std::string setup_of(const char* room) {
    String setup("");
    g_game->m_board.get(section_of_level(), StringId((std::string(room) + "_CurrentSetupId").c_str()), &setup);
    return setup.c_str();
}
bool camera_trigger_is_on() {
    const CEntity* const its = one_called("TG_Camera_Teleporter_001");
    return its && its->way(Way::kTrigger)->is_enabled;
}
// For that long she loses nothing.
bool is_unhurt(uint32_t since, uint32_t steps, const std::string& what) {
    static float energy = 0;
    if (since == 5) energy = life().m_life;
    if (since < steps) return false;
    check(life().m_life == energy && energy > 0 && player_info().m_hazards == 0, what);
    return true;
}

const std::vector<Part> kParts = {
    {"in the pool", 220, [](uint32_t since) {
        static float energy = 0;
        static uint32_t last = 0;
        static std::vector<float> hits;
        static bool even = true;
        if (!since) {
            check(pool() && pool()->m_is_there && pool()->entity->on, "the pool is there");
            life().set_life(99, true);
            put_below();
            energy = life().m_life;
            return false;
        }
        if (const float now = life().m_life; now != energy) {
            even &= hits.empty() || since - last == 15 || since - last == 16;
            hits.push_back(energy - now), last = since, energy = now;
        }
        if (since == 20) save("pool");
        if (hits.size() < 11) return false;
        std::string all;
        bool grows = true;
        for (size_t i = 0; i < hits.size(); ++i) all += " " + std::to_string(hits[i]).substr(0, 5), grows &= !i || hits[i] > hits[i - 1] || hits[i] == 14;
        check(even && grows && hits.front() == 1 && hits.back() == 14, "each half second it takes some of her energy, more and more:" + all);
        check(player_info().m_hazards == 1 && !camera_trigger_is_on(), "the level counts it");
        const Vector3 seal = one_called("LE_Platform_ChozoUnlockAreaDNA")->place.place();
        put({seal.x + 400, seal.y + 200, 0});
        return true;
    }},
    {"out of it", 100, [](uint32_t since) { return is_unhurt(since, 60, "away from it she loses nothing"); }},
    {"it drains", 300, [](uint32_t since) {
        static float from = 0, last = 0;
        static bool only_down = true;
        CHazarousPoolComponent& its = *pool();
        const float y = its.entity->place.place().y;
        if (!since) its.drain(), from = last = y;
        only_down &= y <= last, last = y;
        if (since == 30) save("pool_drains");
        if (!its.m_is_drained) return false;
        std::printf("  it went down by %.0f in %u steps\n", double(from - y), since);
        check(only_down && from - y > 1000 && since >= 119 && since <= 122, "it goes down for four seconds");
        check(!its.entity->on && !its.m_is_there && its.entity->way(Way::kModelUpdater)->drawn_model(), "and is gone");
        check(setup_of("collision_camera_004") == "Hazarous_empty" && setup_of("collision_camera_005") == "Hazarous_empty" && setup_of("collision_camera_006") == "Hazarous_empty" && camera_trigger_is_on(), "the rooms around it are as without it");
        String key("");
        g_game->m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("CheckPointKey"), &key);
        check(std::string(key.c_str()) == "AfterDNAHazardousPoolDrained", "a checkpoint is kept");
        put_below();
        return true;
    }},
    {"where it was", 100, [](uint32_t since) { return is_unhurt(since, 60, "she can stand where it was"); }},
    {"a save", 100, [](uint32_t since) {
        if (!since) check(g_game->save(String("AProbe"), String("[MANTAIN]"), true, {}), "the game is saved");
        if (since < 60) return false;
        check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
        return true;
    }},
    {"after Continue", 400, [](uint32_t since) {
        static uint32_t there = 0;
        if (since < 100 || g_game->m_scenario_is_loading || !pool()) return false;
        if (!there) {
            there = since;
            check(!pool()->m_is_there && !pool()->entity->on && setup_of("collision_camera_005") == "Hazarous_empty" && camera_trigger_is_on(), "the pool isn't there");
            put_below();
        }
        return is_unhurt(since - there, 60, "she can still stand where it was");
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("seal-in-play", 1500, 14); }

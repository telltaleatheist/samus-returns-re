// The game itself, without a window: the pool of acid above the first elevator, and the seal beside it. In the pool Samus loses energy each half second, from 1 to 14. She steps onto the seal's platform and gives it the DNA of the first Metroid, which is put in her inventory here; it takes it, and the
// pool drains, goes down and is gone, with the rooms around it as they are without it. Then she can stand where it was, on the way to the elevator. A checkpoint is kept, and a save goes on with the seal full and without the pool. What leads the player to the seal is called by the test.
// Its pictures: pool, seal_takes, seal_has, pool_drains.
#include "panels_in_play.h"

#include "game/graphics/held_effect.h"
#include "game/graphics/model_object.h"
#include "game/sound/game_sounds.h"
#include "game/world/dna_seal.h"
#include "game/world/fx_component.h"
#include "game/world/hazardous_pool.h"
#include "game/world/player_info.h"
#include "game/world/sub_areas.h"
#include "game/world/trigger_component.h"

namespace {

CHazarousPoolComponent* pool() {
    const CEntity* const its = one_called("LE_HazarousPool");
    return its ? dynamic_cast<CHazarousPoolComponent*>(its->part(StringId("HAZAROUSPOOL"))) : nullptr;
}
constexpr const char *kPlatform = "LE_Platform_ChozoUnlockAreaDNA", *kSeal = "LE_ChozoUnlockAreaDNA";
CMetroidDNAUsableComponent* seal() {
    const CEntity* const its = one_called(kSeal);
    return its ? dynamic_cast<CMetroidDNAUsableComponent*>(its->part(StringId("USABLE"))) : nullptr;
}
const CWeightActivatedPlatformSmartObjectComponent* platform() {
    const CEntity* const its = one_called(kPlatform);
    return its ? dynamic_cast<const CWeightActivatedPlatformSmartObjectComponent*>(its->part(StringId("SMARTOBJECT"))) : nullptr;
}
bool shows(const char* part) {
    const ObjectMeshId* const its = one_called(kSeal)->way(Way::kModelUpdater)->drawn_model()->model()->find_id(StringId(part).hash());
    return its && its->m_shown;
}
int32_t kept_dna() {
    int32_t dna = -1;
    g_game->m_board.get(section_of_level(), StringId("entity_LE_ChozoUnlockAreaDNA_usedDNA"), &dna);
    return dna;
}
void beside_seal() {
    const Vector3 there = one_called(kPlatform)->place.place();
    put({there.x + 400, there.y + 200, 0}, -1);
}
bool walks_onto_seal() {
    const float to = one_called(kPlatform)->place.place().x;
    if (std::fabs(at().x - to) > 40) push(at().x < to ? 1 : -1, 0);
    return std::fabs(at().x - to) <= 40;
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

bool counts_seal() { return menu().m_seal_icon.get() && menu().m_seal_icon.get()->m_own.m_enabled; }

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
        beside_seal();
        return true;
    }},
    {"out of it", 100, [](uint32_t since) { return is_unhurt(since, 60, "away from it she loses nothing"); }},
    {"the seal is found", 300, [](uint32_t since) {
        if (!since) {
            check(seal() && platform() && seal()->m_wants == 1 && !seal()->was_found() && !seal()->may_be_used() && kept_dna() == 0 && !shows("dna01"), "the seal wants one DNA, and is of no use yet");
            const bool was_told = counts_seal();
            check(script::call("Game.OnDNAMechApproached", {kSeal, 1}), "the script that leads her to it finds it");
            check(!was_told && counts_seal() && menu().m_seal_dna.m_wanted == 0, "from then on the HUD counts how much DNA it has");
            MemoryStream none;
            seal()->explained(none);
            return false;
        }
        if (seal()->state() != CUsableComponent::kIdle || since < 60) return false;
        check(seal()->may_be_used() && !seal()->can_be_used() && shows("dna01") && shows("cristal01") && !shows("dna02"), "a place for one DNA lights up; she has none to give");
        static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_ADN"), 1);
        check(seal()->can_be_used() && menu().m_dna.m_wanted == 1, "with the Metroid's she can use it, and the HUD counts it");
        return true;
    }},
    {"it takes the DNA", 900, [](uint32_t since) {
        static uint32_t used = 0;
        static bool held_out = false, inserts = false, orb = false;
        held_out |= static_cast<CFXComponent*>(one_called(kSeal)->way(Way::kFX))->effect(StringId("receive"))->m_object.m_on;
        inserts |= sounds_heard_of(StringId("props/unlockarea/adn_insert_loop.wav")) > 0, orb |= sounds_heard_of(StringId("props/unlockarea/adn_orb.wav")) > 0;
        const bool is_used = seal()->state() == CUsableComponent::kIsUsed;
        if (!used) walks_onto_seal();
        if (is_used && !used) used = since;
        if (used && since == used + 24) save("seal_takes");
        if (used && since == used + 60) save("seal_has");
        if (!pool()->m_drains) return false;
        std::printf("  used after %u steps, it drains after %u\n", used, since - used);
        check(menu().m_dna.m_wanted == 0 && menu().m_seal_dna.m_wanted == 1 && counts_seal(), "the HUD counts it over from hers to the seal's");
        check(held_out && kept_dna() == 1 && has("ITEM_ADN") == 0 && seal()->m_has_all, "it takes hers, and has all that it wants");
        check(life().m_life == life().m_most, "she is filled up");
        check(inserts && orb, "it is heard as it does");
        check(platform()->state() == CWeightActivatedPlatformSmartObjectComponent::kIsFinished, "its platform stays down for good");
        return true;
    }},
    {"it drains", 300, [](uint32_t since) {
        static float from = 0, last = 0;
        static bool only_down = true;
        CHazarousPoolComponent& its = *pool();
        const float y = its.entity->place.place().y;
        if (!since) from = last = y;
        only_down &= y <= last, last = y;
        if (since == 30) save("pool_drains"), check(sounds_heard_of(StringId("generic/drenaje_adn.wav")) > 0, "it is heard");
        if (!its.m_is_drained) return false;
        std::printf("  it went down by %.0f in %u steps\n", double(from - y), since);
        check(only_down && from - y > 1000 && since >= 117 && since <= 122, "it goes down for four seconds");
        check(!its.entity->on && !its.m_is_there && its.entity->way(Way::kModelUpdater)->drawn_model(), "and is gone");
        check(setup_of("collision_camera_004") == "Hazarous_empty" && setup_of("collision_camera_005") == "Hazarous_empty" && setup_of("collision_camera_006") == "Hazarous_empty" && camera_trigger_is_on(), "the rooms around it are as without it");
        String key("");
        g_game->m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("CheckPointKey"), &key);
        check(std::string(key.c_str()) == "AfterDNAHazardousPoolDrained", "a checkpoint is kept");
        check(!counts_seal(), "and the HUD counts for no seal any longer");
        return true;
    }},
    {"she can go", 400, [](uint32_t) {
        if (seal()->state() != CUsableComponent::kIdle || dynamic_cast<CInputComponent*>(who().way(Way::kInput))->is_input_ignored()) return false;
        const float x = at().x;
        static float from = x;
        push(1, 0);
        if (std::fabs(x - from) < 200) return false;
        check(!seal()->can_be_used(), "she walks off, and it takes no more");
        put_below();
        return true;
    }},
    {"the pause menu", 300, [](uint32_t since) {
        if (!since) {
            const std::string seen = locks_seen();
            check(seen == "0100 1001 -", "the seal locked the HUD's panels, and the pool those that it leaves lit: " + seen);
        }
        return comes_out(since, "after the seal");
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
            check(kept_dna() == 1 && shows("dna01") && seal()->was_found() && platform()->state() == CWeightActivatedPlatformSmartObjectComponent::kIsFinished, "the seal has its DNA");
            put_below();
        }
        return is_unhurt(since - there, 60, "she can still stand where it was");
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("seal-in-play", 2600, 31); }

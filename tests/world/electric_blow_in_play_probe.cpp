// The game itself, without a window: Samus's blow with the Lightning Armor on. In Area 1 its trail is another one and it breaks an Alpha's electric mine, through which the plain blow goes. In Area 2 a creature
// that touches her is pushed, and the blow strikes it, for Aeion. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/graphics/held_effect.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/alpha_ai.h"
#include "game/world/enemy_life.h"
#include "game/world/energy_shield.h"
#include "game/world/fx_component.h"
#include "game/world/special_energy_component.h"
#include "platform/system/close_request.h"

namespace {

constexpr const char* kArmor = "ITEM_SPECIAL_ENERGY_ENERGY_SHIELD";
constexpr Vector3 kBeside{600, 4900, 0};             // where the path of Area 1's first drivel doesn't go
constexpr Vector3 kMoto{3100, 5850, 0};              // where Area 2's first moto is made

bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
void go_to(const char* level, const char* start) { g_game->ask_for_scenario(String("c10_samus"), String(level), String(start), StringId("samus"), 0, String(""), String("")); }

void press(const char* control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(control) == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), down);
    SDL_UpdateJoysticks();
}
void tap(const char* control, uint32_t since, uint32_t from) {
    if (since == from || since == from + 4) press(control, since == from);
}

CAbilityComponent& its_abilities() { return *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY"))); }
void give_armor(bool on) {
    script::call("Game.SetItemAmount", {"Samus", kArmor, 1.0f});
    its_abilities().unlock_ability("EnergyShield", true), its_abilities().choose_any();
    on ? lightning_armor_of_player()->turn_on() : lightning_armor_of_player()->turn_off(true);
}
float aeion() { return aeion_of(who())->amount(); }
bool shows(const char* effect) {
    HeldEffect* const its = dynamic_cast<CFXComponent*>(who().way(Way::kFX))->effect(StringId(effect));
    return its && its->m_object.m_on;
}
CEntity* nearest(const char* kind) {
    CEntity* found = nullptr;
    const auto far = [](const CEntity& one) { return std::hypot(one.place.place().x - at().x, one.place.place().y - at().y); };
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one->on && !one->is_going && one->actor_class && one->actor_class->name == StringId(kind) && (!found || far(*one) < far(*found))) found = one;
    return found;
}

CEntity* moto() {
    static CEntity* it = nullptr;
    return it ? it : it = nearest("moto");
}

// Which trails a blow shows, and what it costs.
bool strikes_the_air(uint32_t since, bool electric) {
    static bool plain_trail = false, electric_trail = false;
    static float before = 0;
    if (!since) give_armor(electric), plain_trail = electric_trail = false, put(kBeside);
    if (since == 30) before = aeion();
    tap("x", since, 30);
    plain_trail = plain_trail || shows("meleetrail"), electric_trail = electric_trail || shows("meleetrailelectric");
    if (since == 39) save(electric ? "air_electric" : "air_plain");
    if (since < 90) return false;
    check(electric ? electric_trail && !plain_trail : plain_trail && !electric_trail, electric ? "with the armor on the blow has a trail of lightning" : "a plain blow has its own trail");
    check(!shows("meleetrail") && !shows("meleetrailelectric") && its_abilities().m_blow == 0, "which goes as the blow is over");
    check(aeion() == before - (electric ? 50 * float(its_abilities().m_struck.size()) : 0), "and it costs nothing by itself");   // a drivel may come in its way
    return true;
}

// She strikes at an Alpha's electric mine, which is held ahead of her.
bool strikes_a_mine(uint32_t since, bool electric) {
    static EntityHandle held;
    static const CEntity* mine = nullptr;            // also once it is gone
    static bool broke = false;
    if (!since) give_armor(electric), put(kBeside), broke = false;
    if (since == 10) mine = CBaseAlphaAIComponent::make_mine(StringId("alphaelectricmine")), held = EntityHandle(const_cast<CEntity*>(mine));
    if (since < 10) return false;
    if (!mine) return check(false, "there is a mine"), true;
    CEntity* const its = held.get();
    if (its && !its->is_going) its->put_at({at().x + 140, at().y + 40, 0});
    tap("x", since, 20);
    broke = broke || (since > 20 && std::ranges::find(its_abilities().m_struck, mine) != its_abilities().m_struck.end());
    if (since == 29) save(electric ? "mine_electric" : "mine_plain");
    if (since < 50) return false;
    const bool lives = its && !its->is_going && life_of(*its) && !life_of(*its)->is_dead();
    check(electric ? broke && !lives : !broke && lives, electric ? "an electric one breaks it" : "a plain blow goes through an Alpha's electric mine");
    if (its) game_entities().delete_later(*its);
    return true;
}

const std::vector<Part> kParts = {
    {"Area 1", 900, [](uint32_t since) {
        if (!since) go_to("s010_area1", "StartPoint0");
        if (since < 60 || !is_in("s010_area1")) return false;
        if (since < 90) push(1, 0);                  // or she stands as the game begins, and doesn't strike
        return since > 130;
    }},
    {"a mine and a plain blow", 200, [](uint32_t since) { return strikes_a_mine(since, false); }},
    {"a mine and an electric one", 200, [](uint32_t since) { return strikes_a_mine(since, true); }},
    {"a plain blow", 200, [](uint32_t since) { return strikes_the_air(since, false); }},
    {"an electric one", 200, [](uint32_t since) { return strikes_the_air(since, true); }},
    {"Area 2", 900, [](uint32_t since) {
        if (!since) go_to("s020_area2", "ST_CheckPoint_007");
        if (since < 90 || !is_in("s020_area2")) return false;
        give_armor(true), put({kMoto.x - 300, kMoto.y + 300, 0});
        return true;
    }},
    {"it touches her", 400, [](uint32_t since) {
        static float energy = 0;
        CEntity* const it = moto();
        if (since < 60 || !it) return aeion_of(who())->fill(), false;   // the moheek there rams her, too
        if (since == 60) aeion_of(who())->fill(), energy = life().m_life, put({it->place.place().x + 60, it->place.place().y + 60, 0});
        if (since == 66) save("moto_pushed");
        if (since < 90) return false;
        check(actions_of(*it).starts_with("push") && it->place.place().x > kMoto.x + 100, "a moto that touches her with the armor on is pushed away");
        check(life().m_life == energy && aeion() < 1000, "which costs her Aeion and no energy");
        return true;
    }},
    {"she strikes it", 400, [](uint32_t since) {
        static uint32_t struck = 0;
        CEntity& it = *moto();
        const float far = it.place.place().x - at().x;
        if (!struck && (!since || actions_of(it) != "pushend" || far < 140)) return aeion_of(who())->fill(), false;   // it comes to itself, away from her
        if (!struck) struck = since, who().place.take_angles({0, far > 0 ? 1.5707964f : -1.5707964f, 0});
        tap("x", since, struck);
        if (since == struck + 6 || since == struck + 9) save("moto_struck_" + std::to_string(since - struck));
        if (std::getenv("MSR_TRACE")) std::printf("  %u: \"%s\" %.0f off, she \"%s\", %.0f Aeion\n", since - struck, actions_of(it).c_str(), double(far), actions_of(who()).c_str(), double(aeion()));
        if (since < struck + 12) return false;
        const auto& all = its_abilities().m_struck;  // a moheek on the wall there, too
        check(actions_of(it) == "push" && !all.empty() && aeion() == 1000 - 50 * float(all.size()), "her blow pushes it, too, for 50 Aeion for each that it strikes");
        return true;
    }},
};

void each_step() {
    if (wrong && !std::getenv("MSR_TRACE")) request_close();   // what follows would only go wrong too
}

const std::vector<Part>& parts() { return kParts; }

}  // namespace

int main() { return play("electric-blow-in-play", 2600, 12); }

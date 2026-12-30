// The game itself, without a window, with the Queen of Area 10. The scene in which she comes plays as Samus falls into her room, and with its end the fight begins: she walks ahead and back and plays the combos of her script, in each of her three stages.
// What the attacks do isn't here yet, but each of them ends. Only what hurts her in the original does, and Samus shoots at her mouth by the buttons. She staggers into each stage, and once more near her end, and from then on a Power Bomb kills her.
// Samus dies in her room and tries again. The argument is what the random numbers begin with, and moves where Samus stands and which beam she has.
#include "by_keys.h"

#include <cstring>
#include <set>

#include "crt/random.h"
#include "game/menus/ingame_menu.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/cutscene.h"
#include "game/world/inventory_component.h"
#include "game/world/queen_ai.h"
#include "game/world/samus_model.h"

namespace {

const char* const kLevel = "s100_area10";
const std::vector<SDL_Scancode> kNone;
uint32_t first_number = 1;

struct Queen {
    CEntity* own = nullptr;
    CQueenAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life; }
    Vector3 at() const { return own->place.place(); }
};

Queen queen() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId("SP_Queen"))
                if (CEntity* const one = each->m_last.get())
                    if (auto* const ai = dynamic_cast<CQueenAIComponent*>(one->way(Way::kAI))) return {one, ai, life_of(*one)};
    return {};
}

std::string plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}
bool plays(const Queen& it, const char* begins) { return plays(*it.own).rfind(begins, 0) == 0; }

void tells(const char* what) {
    std::printf("  %s: she %.0f %.0f %s", what, double(here().x), double(here().y), plays(her()).c_str());
    if (const Queen it = queen()) std::printf(", the Queen %.0f %.0f %s life %.0f stage %d ahead %d", double(it.at().x), double(it.at().y), plays(*it.own).c_str(), double(it.life->life()), it.ai->m_preset, it.ai->m_ahead);
    std::printf("\n");
}
void keeps_her_well() { life_of(her())->m_most = 1099, life_of(her())->set_life(1099, false); }
CIngameMenu& menu() { return *static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()); }
bool camera_is_on() { return queen() && fight_camera() && fight_camera()->boss() == queen().own; }
bool is_at(const Queen& it, float ahead) { return std::fabs(it.at().x - it.ai->m_place.x - ahead) < 2; }

HitResult hits(const Queen& it, uint32_t kinds, float damage, const char* part) {
    Hit hit;
    hit.m_damage = damage, hit.m_kinds = kinds, hit.m_by = &her();
    hit.m_touched = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId(part));
    if (!hit.m_touched) check(false, std::string("she has a ") + part);
    return it.life->hit(hit);
}

// What she does for so many steps, told once each, and whether she goes on after everything.
struct Watch {
    std::set<std::string> seen;
    std::string now;
    uint32_t since = 0, longest = 0, both = 0;
    void look(const Queen& it, uint32_t step) {
        const std::string plays_now = plays(*it.own);
        if (plays_now != now) now = plays_now, since = step, seen.insert(now);
        longest = std::max(longest, step - since);
        if (now != "relax" || step - since < 2) return;   // the first of it puts her where she belongs
        both |= is_at(it, 0) ? 1 : is_at(it, 700) ? 2 : 4;
    }
    int attacks() const { return int(std::ranges::count_if(seen, [](const std::string& each) { return each.rfind("attack", 0) == 0; })); }
    void tell() const {
        std::printf(" ");
        for (const std::string& each : seen) std::printf(" %s", each.c_str());
        std::printf("; the longest %u steps, places %u\n", longest, both);
    }
};
Watch watch;

bool plays_combos(uint32_t since, const char* stage) {
    const Queen it = queen();
    keeps_her_well(), press(kNone);
    if (since == 0) watch = {};
    if (since % 400 == 0) stands_at(her(), 600 + 250 * float((since / 400 + first_number) % 4), 11330);
    watch.look(it, since);
    if (since % 100 == 0) save(std::string(stage) + "_" + std::to_string(10000 + since));
    if (since < 3600) return false;
    watch.tell();
    // In her later stages chance may keep her at the back for as long.
    const bool goes = watch.both == 3 && watch.seen.contains("attackwalkfront") + watch.seen.contains("attackshortassault") && watch.seen.contains("attackwalkback");
    check(goes || (!(watch.both & 4) && queen().ai->m_preset > 0), std::string(stage) + ": she goes ahead and back, and rests at her two places alone");
    check(watch.attacks() >= 5 && watch.longest < 700, std::string(stage) + ": one attack follows the other, and none goes on for ever");
    return true;
}

bool shuts_mouth(const Queen& it) { return action_has(*it.own, "Queen Ignore Mouth Damage"); }

// A hit in her mouth that takes her below a stage's border, or near her end. She staggers as soon as what she does lets her.
bool staggers(uint32_t since, int stage) {
    static uint32_t hit_at = 0;
    static bool could = false;
    const Queen it = queen();
    keeps_her_well(), press(kNone);
    if (since == 0) hit_at = 0, stands_at(her(), 1000, 11330);
    const bool is_last = stage == 3;
    if (!hit_at) {
        if (shuts_mouth(it) || (is_last && !action_has(*it.own, "Can Be Staggered"))) return false;
        const float border = is_last ? CTunableCharClassQueenAIComponent::s_tunable.final_stagger_life : it.ai->settings().preset_from(stage) * it.life->most();
        it.life->set_life(border + 1, false);
        could = action_has(*it.own, "Can Be Staggered");
        const HitResult result = hits(it, kMissile, 1000, "mouth");
        check(result == HitResult::kHurt && it.life->life() < border && it.ai->m_preset == (is_last ? 2 : stage), is_last ? "a missile takes her below the life at which she staggers for the last time" : "a missile takes her below the border of stage " + std::to_string(stage + 1));
        return hit_at = since + 1, false;
    }
    if (!plays(it, "stagger")) return false;
    std::printf("  after %u steps; at once she %s\n", since + 1 - hit_at, could ? "could" : "couldn't");
    tells("staggers");
    save("stagger_" + std::to_string(stage));
    check(it.ai->m_ahead == 0 && !it.ai->m_combos.m_combo && (is_at(it, 0) || is_at(it, 350)), "she staggers, and is put back");
    check(it.ai->m_staggered_last == is_last, is_last ? "for the last time" : "it isn't the last time");
    return true;
}

const Part kParts[] = {
    {"falls in", 400, [](uint32_t since) {
        if (since == 0) check(!queen(), "she isn't there before the scene");
        press(here().x < 852 && here().y > 12000 ? std::vector{kRight} : kNone);
        return g_cutscenes.plays();
    }},
    {"the scene", 1200, [](uint32_t since) {
        press(kNone);
        if (since == 0) check(std::strstr(g_cutscenes.take().m_name.c_str(), "introqueen") != nullptr, "the Queen's scene plays");
        if (since % 60 == 0) save("scene_" + std::to_string(1000 + since));
        if (g_cutscenes.plays()) return false;
        tells("over");
        const Queen it = queen();
        check(since > 500 && it && camera_is_on() && it.life->life() == it.life->most() && it.ai->m_has_place && it.ai->m_preset == 0, "after it she is there, and the fight's camera with her");
        const CEntity* const inside = it.ai->m_inside.get();
        check(inside && !inside->on, "what is inside her is there, and isn't seen");
        return true;
    }},
    {"her first stage", 4000, [](uint32_t since) { return plays_combos(since, "first"); }},
    {"what hurts her", 900, [](uint32_t since) {
        const Queen it = queen();
        keeps_her_well(), press(kNone);
        if (since == 0) stands_at(her(), 1000, 11330);
        if (shuts_mouth(it) || !plays(it, "attack")) return false;
        const float before = it.life->life();
        bool none = true;
        for (const uint32_t kind : {kPowerBeam, kPlasmaBeam, kBomb, kPowerBomb}) none = none && hits(it, kind, 100, "mouth") != HitResult::kHurt;
        for (const uint32_t kind : {kIceBeam, kMissile, game::kSuperMissile}) none = none && hits(it, kind, 100, "head") == HitResult::kNoHarm;
        check(none && it.life->life() == before, "beams and bombs do nothing to her, nor does anything to her head");
        bool all = true;
        for (const uint32_t kind : {kIceBeam, kMissile, game::kSuperMissile}) {
            const float was = it.life->life();
            all = all && hits(it, kind, 100, "mouth") == HitResult::kHurt && it.life->life() < was;
            std::printf("  of 100 she loses %.1f\n", double(was - it.life->life()));
        }
        check(all, "the Ice Beam, missiles and Super Missiles hurt her mouth");
        return true;
    }},
    {"her mouth is shut", 900, [](uint32_t) {
        const Queen it = queen();
        keeps_her_well();
        if (!plays(it, "relax") || !shuts_mouth(it)) return false;
        const float before = it.life->life();
        check(hits(it, kMissile, 100, "mouth") == HitResult::kNoHarm && it.life->life() == before, "nothing hurts her mouth while it is shut");
        return true;
    }},
    {"her touch", 200, [](uint32_t since) {
        const Queen it = queen();
        keeps_her_well();
        if (since == 0) stands_at(her(), it.at().x + 250, 11330);
        if (plays(her()).rfind("impact", 0) != 0) return false;
        tells("thrown back");
        check(true, "whoever touches her is thrown back");
        return true;
    }},
    {"she shoots", 1500, [](uint32_t since) {
        static float began = 0;
        const Queen it = queen();
        keeps_her_well();
        if (since == 0) it.life->set_life(began = it.life->most(), false);
        if (since % 300 == 0) stands_at(her(), 900 + 60 * float(first_number), 11330);
        const Collider* const mouth = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId("mouth"));
        const Vector3 middle{(mouth->m_bounds.least.x + mouth->m_bounds.most.x) / 2, (mouth->m_bounds.least.y + mouth->m_bounds.most.y) / 2, 0};
        bool is_in_line = false;
        std::vector<SDL_Scancode> keys = aims_at(middle, &is_in_line);
        keys.push_back(kMissiles);
        if (since % 12 < 4) keys.push_back(kFires);
        press(keys);
        if (since % 50 == 0) save("shoots_" + std::to_string(1000 + since));
        if (began - it.life->life() < 500) return false;
        press(kNone);
        std::printf("  she took %.0f\n", double(began - it.life->life()));
        check(it.ai->m_preset == 0, "her missiles hurt her, shot by the buttons");
        return true;
    }},
    {"to the second stage", 900, [](uint32_t since) { return staggers(since, 1); }},
    {"her second stage", 4000, [](uint32_t since) { return plays_combos(since, "second"); }},
    {"to the third stage", 900, [](uint32_t since) { return staggers(since, 2); }},
    {"her third stage", 4000, [](uint32_t since) { return plays_combos(since, "third"); }},
    {"near her end", 1500, [](uint32_t since) { return staggers(since, 3); }},
    {"after it", 700, [](uint32_t since) {
        const Queen it = queen();
        keeps_her_well();
        if (since == 0) watch = {};
        watch.look(it, since);
        if (since % 40 == 0) save("after_" + std::to_string(1000 + since));
        if (since < 600) return false;
        watch.tell();
        check(watch.attacks() > 0, "after it she attacks again");
        return true;
    }},
    {"Samus dies", 1500, [](uint32_t since) {
        press(kNone);
        if (since == 0) {
            life_of(her())->set_life(1, false);
            Hit hit;
            hit.m_damage = 100;
            life_of(her())->hit(hit);
        }
        if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
            WidgetEvent yes;
            menu().on_activated(yes);
        }
        static bool was_dead = false;
        was_dead |= life_of(her())->is_dead();
        if (since < 200 || !was_dead || life_of(her())->is_dead()) return false;
        tells("again");
        return true;
    }},
    {"tries again", 1500, [](uint32_t since) {
        static bool played = false;
        keeps_her_well();
        press(here().x < 852 && here().y > 12000 ? std::vector{kRight} : kNone);
        if (since == 0) played = false, check(!queen() && here().y > 12000, "she goes on before the room, and the Queen isn't there");
        played |= g_cutscenes.plays();
        if (!played || g_cutscenes.plays()) return false;
        const Queen it = queen();
        check(it && camera_is_on() && it.life->life() == it.life->most() && it.ai->m_preset == 0 && !it.ai->m_staggered_last, "the scene plays again, and the Queen is as at first");
        return true;
    }},
    {"her first stage again", 4000, [](uint32_t since) { return plays_combos(since, "again"); }},
    {"a Power Bomb", 100, [](uint32_t) {
        const Queen it = queen();
        it.ai->m_staggered_last = true;
        Hit bomb;
        bomb.m_damage = 1, bomb.m_kinds = kPowerBomb, bomb.m_by = &her();
        it.life->hit(bomb);
        check(it.life->is_dead(), "and a Power Bomb kills her now, however little it does");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        crt::seed_random(first_number);
        game.m_board.set(StringId("DEFEATED_ENEMIES").hash(), StringId("Metroid"), 10);   // as if the ten before her were dead
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(kLevel), String("ST_SG_Queen"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    if (static bool has_all = false; game_entities().m_player.get() && !std::exchange(has_all, true)) {
        for (const auto& [item, how_many] : std::initializer_list<std::pair<const char*, float>>{{"ITEM_WEAPON_MISSILE_MAX", 200.0f}, {"ITEM_WEAPON_MISSILE_CURRENT", 200.0f}, {"ITEM_WEAPON_CHARGE_BEAM", 1.0f}, {"ITEM_WEAPON_ICE_BEAM", 1.0f},
                 {"ITEM_WEAPON_PLASMA_BEAM", 1.0f}, {"ITEM_VARIA_SUIT", 1.0f}, {"ITEM_GRAVITY_SUIT", 1.0f}, {"ITEM_MORPH_BALL", 1.0f}, {"ITEM_WEAPON_BOMB", 1.0f}, {"ITEM_WEAPON_POWER_BOMB_MAX", 5.0f}, {"ITEM_WEAPON_POWER_BOMB_CURRENT", 5.0f}})
            script::call("Game.SetItemAmount", {"Samus", item, how_many});
        dynamic_cast<CSamusModelUpdaterComponent*>(her().way(Way::kModelUpdater))->choose_model();   // an item alone doesn't change what she wears
    }
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long"), tells("late");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    now = std::min(now + 1, parts.size()), began = frame + 1;
}

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(22000, 31);
}

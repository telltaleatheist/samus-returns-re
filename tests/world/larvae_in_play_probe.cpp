// The game itself, without a window, with the ten Metroids of Area 10. The scene in which the first one comes plays, and the count of Metroids goes up by ten. The door shuts behind Samus once the first one wakes. She freezes it with the
// Ice Beam, before which nothing does anything to it, and kills it with missiles. The others die as well, room by room, and only the last one of a room opens its doors. With the tenth the valve before the Queen breaks.
// The game is saved and gone on with from its files after the first room and after the last one, and she dies once with the doors shut. The argument is what the random numbers begin with, and moves when she comes, and where from.
// Where a Metroid could take hold of her she is put away from it.
#include "by_keys.h"

#include <cstring>

#include "crt/random.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/menus/ingame_menu.h"
#include "game/minimap/minimap.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/boss_checkpoints.h"
#include "game/world/cutscene.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/held_player.h"
#include "game/world/larva_ai.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "game/world/ai_steering.h"
#include "game/world/nav_search.h"
#include "game/world/samus_model.h"

struct msr::sound::StreamPlayerLook {
    static bool plays(const StreamPlayer& of, const char* name) {
        for (const auto& each : of.m_streams)
            if (of.goes(each) && std::string(each.name.c_str()).find(name) != std::string::npos) return true;
        return false;
    }
};

namespace {

using Door = CDoorLifeComponent::State;
const char* const kLevel = "s100_area10";
const std::vector<SDL_Scancode> kNone;
uint32_t first_number = 1;

struct Larva {
    CEntity* own = nullptr;
    CMetroidAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life && own->on; }
    Vector3 at() const { return own->place.place(); }
    CFrozenComponent& ice() const { return *frozen_of(*own); }
};

// The one of that number, 1 to 10, as long as it is there.
Larva larva(int number) {
    char name[24];
    std::snprintf(name, sizeof name, "SG_Larva_%03d", number);
    for (const CSpawnGroupComponent* const group : groups())
        if (group->entity->name == StringId(name))
            for (const CSpawnPointComponent* const each : group->m_points)
                if (CEntity* const one = each->m_last.get())
                    if (auto* const ai = dynamic_cast<CMetroidAIComponent*>(one->way(Way::kAI))) return {one, ai, life_of(*one)};
    return {};
}

bool door_is(int number, Door state) {
    char name[16];
    std::snprintf(name, sizeof name, "Door%03d", number);
    const CEntity* const door = thing(name);
    const auto* const life = door ? dynamic_cast<const CDoorLifeComponent*>(door->way(Way::kLife)) : nullptr;
    return life && life->state() == state;
}

bool is_marked(const char* wanted) {
    String its;
    return g_game->m_board.get(StringId("GAME").hash(), StringId("CurrentMetroidID"), &its) && its == wanted;
}

std::string plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}

int still_to_kill() {
    const auto* const items = dynamic_cast<const CInventoryComponent*>(her().way(Way::kInventory));
    return int(items->amount(StringId("ITEM_METROID_TOTAL_COUNT")) - items->amount(StringId("ITEM_METROID_COUNT")));
}
int killed() {
    int32_t all = 0;
    g_game->m_board.get(StringId("DEFEATED_ENEMIES").hash(), StringId("Metroid"), &all);
    return all;
}
void keeps_her_well() { life_of(her())->m_most = 1099, life_of(her())->set_life(1099, false); }
void tells(const char* what, int number) {
    const Larva it = larva(number);
    std::printf("  %s: she %.0f %.0f, killed %d, to kill %d, after her %d", what, double(here().x), double(here().y), killed(), still_to_kill(), g_game->m_metroids_after_her);
    if (it) std::printf(", it %.0f %.0f %s life %.0f ice %d", double(it.at().x), double(it.at().y), plays(*it.own).c_str(), double(it.life->life()), int(it.ice().m_state));
    std::printf("\n");
}

CIngameMenu& menu() { return *static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()); }

bool is_shown(const CEntity& thing, const char* mesh) {
    const auto* const its = dynamic_cast<const CModelUpdaterComponent*>(thing.way(Way::kModelUpdater));
    ModelObject* const model = its && its->m_held ? its->m_held->m_object.m_item->model() : nullptr;
    const ObjectMeshId* const part = model ? model->find_id(StringId(mesh).hash()) : nullptr;
    return part && part->m_shown;
}
// The valve before the Queen: whole, or broken.
bool valve_is(bool whole) {
    const CEntity* const valve = thing("LE_ValveQueen");
    return valve && valve->way(Way::kCollision)->is_enabled == whole && is_shown(*valve, "Valve") == whole && is_shown(*valve, "Valve_Break") != whole;
}

// What comes to the way back once the ten are dead: whether those groups have begun.
bool creatures_have_begun(bool begun) {
    int all = 0;
    for (const CSpawnGroupComponent* const group : groups())
        for (const char* const name : {"SpawnGroup029", "SpawnGroup030", "SpawnGroup031", "SpawnGroup032", "SpawnGroup033", "SpawnGroup070"}) all += group->entity->name == StringId(name) && group->m_on == begun;
    return all == 6;
}
bool said_in_level(const char* what) {
    bool its = false;
    g_game->m_board.get(section_of_level(), StringId(what), &its);
    return its;
}
void sees_valve() {
    const Vector3 at = thing("LE_ValveQueen")->place.place();
    stands_at(her(), at.x + 150, at.y + 200);
}

HitResult hits(const Larva& it, uint32_t kinds, float damage) {
    Hit hit;
    hit.m_damage = damage, hit.m_kinds = kinds, hit.m_by = &her();
    hit.m_touched = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId("damage"));
    return it.life->hit(hit);
}

// With the Ice Beam until it is frozen, and then with missiles. Where it could take hold of her she is put away from it.
void freezes_and_shoots(const Larva& it, uint32_t since) {
    if (!is_frozen(*it.own) && std::hypot(it.at().x - here().x, it.at().y - here().y - 60) < 130) return press(kNone), stands_at(her(), here().x + (here().x > 900 ? -1 : 1) * float(340 + 40 * first_number), 9200);
    bool is_in_line = false;
    std::vector<SDL_Scancode> keys = aims_at(it.at(), &is_in_line);
    if (is_frozen(*it.own)) keys.push_back(kMissiles);
    if (is_in_line && since % 8 < 4) keys.push_back(kFires);
    press(keys);
}

// The other rooms: the ones that are there, and the doors.
struct Room {
    std::vector<int> larvae, doors;
};
const Room kRooms[] = {{{2}, {11, 12}}, {{3, 4}, {12, 13}}, {{5, 6}, {13, 14}}, {{7}, {15, 16}}, {{8, 9, 10}, {16, 17}}};

bool doors_are(const Room& room, bool shut) {
    return std::ranges::all_of(room.doors, [shut](int each) { return door_is(each, Door::kLocked) == shut; });
}

// She is put near it, to one side and to the other, until it has seen her and comes.
bool wakes(int number, uint32_t since) {
    const Larva it = larva(number);
    if (it && it.ai->m_is_after_her) return true;
    char name[16];
    std::snprintf(name, sizeof name, "Larva_%03d", number);
    const Vector3 at = it ? it.at() : thing(name)->place.place();     // its spawn point, which makes it once she is near
    if (since % 100 == 0) stands_at(her(), at.x + (since / 100 % 2 ? 300.0f : -300.0f), at.y);
    return false;
}

// One after the other sees her, comes and dies; the doors go by the last one.
bool clears(const Room& room, uint32_t since) {
    static size_t dead = 0;
    static uint32_t began = 0, killed_at = 0;
    static int before = 0, left = 0;
    static bool stay_shut = true, all_count = true;
    keeps_her_well(), press(kNone);
    if (since == 0) dead = 0, began = 0, killed_at = 0, stay_shut = all_count = true, before = killed(), left = still_to_kill();
    if (killed_at && since < killed_at + 40) return false;
    if (dead == room.larvae.size()) {
        std::printf("  over after %u steps, killed %d, to kill %d, after her %d\n", since, killed(), still_to_kill(), g_game->m_metroids_after_her);
        check(all_count && still_to_kill() == left - int(room.larvae.size()), "all that are in the room of number " + std::to_string(room.larvae.front()) + " come, and each death counts");
        check(stay_shut && doors_are(room, false), "its doors are shut until the last one is dead, and open then");
        return true;
    }
    const int number = room.larvae[dead];
    if (dead && !doors_are(room, true)) stay_shut = false;
    if (!wakes(number, since - began)) return false;
    if (!doors_are(room, true)) return false;
    const Larva it = larva(number);
    if (!it.ai->m_is_counted) return false;
    hits(it, kIceBeam, 10);
    if (!is_frozen(*it.own)) return false;
    save("number_" + std::to_string(number));
    const int after_her = g_game->m_metroids_after_her;
    hits(it, kMissile, 1e4f);
    all_count = all_count && it.life->is_dead() && killed() == before + int(++dead) && g_game->m_metroids_after_her == after_her - 1;
    killed_at = since, began = since + 40;
    return false;
}

// The game is saved, and goes on from its files.
bool goes_on(uint32_t since) {
    press(kNone);
    if (since == 0) check(g_game->save(String("AProbe"), String(""), true, {}), "the game is saved");
    if (since == 60) check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
    return since >= 320;
}

// The way that it follows, which its tree found; null while it follows none that is good.
const FoundWay* way_of(const Larva& it) {
    const auto* const steers = dynamic_cast<const SteeringMode*>(dynamic_cast<const CAINavigationComponent*>(it.own->way(Way::kAINavigation))->mode());
    return steers ? static_cast<const FoundWay*>(steers->path()) : nullptr;
}

// The polygon before hers closes, as one does whose block comes back, and opens again some steps later.
void closes_way(const Larva& it) {
    static uint16_t closed = NavMesh::kNowhere;
    static int steps = 0;
    const FoundWay* const way = way_of(it);
    if (closed == NavMesh::kNowhere) {
        if (!way || way->polygons.empty()) return;
        closed = way->polygons.back();
        g_nav_mesh->m_polygons.begin()[closed].set_open(false);
        check(!way->is_good && !way_of(it), "a polygon closes on its way to her, and that is no longer good");
    } else if (++steps == 3) {
        std::printf("  polygon %u closed: %s\n", closed, way ? "another way" : "no way");
        check(!way || std::ranges::find(way->polygons, closed) == way->polygons.end(), "it has found one around that, or stands still");
        g_nav_mesh->m_polygons.begin()[closed].set_open(true);
    }
}

const Part kParts[] = {
    {"walks in", 900, [](uint32_t since) {
        if (since == 0) crt::seed_random(first_number);
        if (since == 25) check(still_to_kill() == 40 && !door_is(10, Door::kLocked) && !door_is(11, Door::kLocked) && valve_is(true), "before the scene there are ten less to kill, no door is locked, and the valve is whole");
        const uint32_t in = 30 + 11 * first_number;
        if (since == in) stands_at(her(), 60, 9200);    // the door is shut from the other side
        press(since < in ? kNone : std::vector{kRight});
        return g_cutscenes.plays();
    }},
    {"the scene", 1500, [](uint32_t since) {
        press(kNone);
        if (since == 0) check(std::strstr(g_cutscenes.take().m_name.c_str(), "intrometroidboss") != nullptr, "the first one's scene plays");
        if (since % 60 == 0) save("scene_" + std::to_string(1000 + since));
        if (g_cutscenes.plays()) return false;
        tells("over", 1);
        check(since > 200 && still_to_kill() == 50 && larva(1), "after it there are ten more to kill, and the first one is there");
        return true;
    }},
    {"it comes", 600, [](uint32_t since) {
        keeps_her_well();
        press(since < 6 ? std::vector{kSwitchesBeam} : since < 9 * first_number ? std::vector{kRight} : kNone);
        const Larva it = larva(1);
        closes_way(it);
        if (std::hypot(it.at().x - here().x, it.at().y - here().y) > 60) return false;
        tells("there", 1);
        check(it.ai->m_is_after_her && it.ai->m_is_counted && g_game->m_metroids_after_her == 1, "it flies to her, and counts as one that is after her");
        check(door_is(10, Door::kLocked) && door_is(11, Door::kLocked), "the room's doors are shut");
        check(g_minimap->mark_metroid() && is_marked("SG_Larva_001"), "the Metroid finder marks it on the map");
        return true;
    }},
    {"nothing harms it", 60, [](uint32_t since) {
        const Larva it = larva(1);
        if (since == 0) {
            bool none = true;
            for (const uint32_t kind : {kMissile, kPowerBeam, kPlasmaBeam, kBomb}) none = none && hits(it, kind, 500) == HitResult::kNoHarm;
            check(none && it.life->life() == it.life->most() && !is_frozen(*it.own), "missiles, beams and bombs do nothing to it");
            hits(it, game::kSuperMissile, 500);
        }
        if (since < 3) return false;
        tells("pushed", 1);
        check(plays(*it.own).find("push") != std::string::npos && it.life->life() == it.life->most(), "a Super Missile pushes it aside, and does nothing else");
        return true;
    }},
    {"she fights it", 1500, [](uint32_t since) {
        static float life = 0;
        static int times = 0;
        static bool was_ice = false, flashed = false;
        static int hurt = 0, flashes = 0;
        const Larva it = larva(1);
        keeps_her_well();
        if (since == 0) life = it.life->life();
        const auto* const effects = dynamic_cast<const CFXComponent*>(it.own->way(Way::kFX));
        if (const bool does = effects && effects->m_struck_left > 0; !std::exchange(flashed, does) && does) ++flashes;
        if (since % 20 == 0 && since < 400) save("fight_" + std::to_string(1000 + since));
        if (const bool is_ice = is_frozen(*it.own); is_ice && !std::exchange(was_ice, is_ice)) ++times;
        else was_ice = is_ice;
        if (it.life->life() < life) std::printf("  %u: a missile took %.0f\n", since, double(life - it.life->life())), life = it.life->life(), ++hurt;
        if (!it.life->is_dead()) return freezes_and_shoots(it, since), false;
        press(kNone);
        std::printf("  dead after %u steps, frozen %d times\n", since, times);
        check(times > 1 && door_is(10, Door::kLocked) == door_is(11, Door::kLocked), "she freezes it, a missile harms and thaws it, and so on until it is dead");
        check(hurt > 1 && flashes >= hurt - 1 && flashes <= hurt, "it flashes each time that a missile harms it");
        check(killed() == 1 && still_to_kill() == 49 && g_game->m_metroids_after_her == 0, "that is one less");
        check(is_marked(""), "and its mark goes from the map");
        return true;
    }},
    {"it dies", 400, [](uint32_t since) {
        press(kNone);
        if (since % 10 == 0) save("dies_" + std::to_string(1000 + since));
        if (since < 150) return false;
        check(!larva(1) && !door_is(10, Door::kLocked) && !door_is(11, Door::kLocked), "it is gone, and the doors open");
        return true;
    }},
    {"goes on with one killed", 400, [](uint32_t since) {
        if (!goes_on(since)) return false;
        tells("goes on", 1);
        check(!larva(1) && killed() == 1 && still_to_kill() == 49 && !door_is(10, Door::kLocked) && !door_is(11, Door::kLocked) && !g_cutscenes.plays(), "the first one stays dead, and its doors open");
        return true;
    }},
    {"she dies in the third room", 1500, [](uint32_t since) {
        static uint32_t died = 0;
        const Room& room = kRooms[1];
        press(kNone);
        if (!died) {
            keeps_her_well();
            if (!wakes(3, since) || !doors_are(room, true)) return false;
            if (!larva(3).ai->m_is_counted) return false;
            life_of(her())->set_life(1, false);
            Hit hit;
            hit.m_damage = 100;
            life_of(her())->hit(hit);
            return died = since, false;
        }
        if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
            WidgetEvent yes;
            menu().on_activated(yes);
        }
        static bool was_dead = false;
        was_dead |= life_of(her())->is_dead();
        if (!was_dead || life_of(her())->is_dead() || since < died + 170) return false;
        tells("again", 3);
        check(doors_are(room, false) && killed() == 1 && still_to_kill() == 49, "she goes on from the last save, and the doors that were shut are open");
        return true;
    }},
    {"the second room", 1500, [](uint32_t since) { return clears(kRooms[0], since); }},
    {"the third room", 1500, [](uint32_t since) { return clears(kRooms[1], since); }},
    {"the fourth room", 1500, [](uint32_t since) { return clears(kRooms[2], since); }},
    {"the fifth room", 1500, [](uint32_t since) { return clears(kRooms[3], since); }},
    {"the last room", 1500, [](uint32_t since) {
        if (since == 0) check(valve_is(true) && creatures_have_begun(false), "the valve is whole while one of the ten lives, and nothing is on the way back"), sees_valve();
        if (since < 60) return press(kNone), false;
        if (since == 60) save("valve_whole");
        return clears(kRooms[4], since - 60);
    }},
    {"the valve", 200, [](uint32_t since) {
        keeps_her_well();
        static bool is_heard = false, shakes = false;
        if (since == 0) sees_valve();
        is_heard |= sound::StreamPlayerLook::plays(g_sounds->streams(), "queen_eventroar");
        shakes |= !game_camera(game_entities())->m_shakes.empty();
        if (since == 60) save("valve_broken");
        if (since < 120) return false;
        check(is_heard && shakes && said_in_level("QueenRoarLaunched"), "a roar is heard some seconds later, and the picture shakes");
        check(killed() == 10 && still_to_kill() == 40 && valve_is(false), "with the tenth the valve before the Queen breaks");
        return true;
    }},
    {"the way back", 600, [](uint32_t since) {
        keeps_her_well(), press(kNone);
        if (since == 0) check(creatures_have_begun(true), "creatures come to the way back"), stands_at(her(), 2300, 9200);
        if (since % 60 == 59) save("back_" + std::to_string(1000 + since));
        size_t there = 0;
        for (const CSpawnGroupComponent* const group : groups())
            if (group->entity->name == StringId("SpawnGroup029")) there = group->m_made.size();
        if (since < 120 || !there) return false;
        std::printf("  %zu of them are there\n", there);
        check(!holds_player() && g_game->m_metroids_after_her == 0, "she meets them in the first Metroid's room");
        return true;
    }},
    {"goes on with all killed", 400, [](uint32_t since) {
        if (!goes_on(since)) return false;
        tells("goes on", 10);
        bool none = true;
        for (int i = 1; i <= 10; ++i) none = none && !larva(i);
        check(none && killed() == 10 && still_to_kill() == 40 && valve_is(false) && doors_are(kRooms[4], false) && creatures_have_begun(true), "all stay dead, the valve stays broken, no door is shut, and the creatures stay");
        return true;
    }},
};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 14000;
const int kChecks = 38;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(kLevel), String("ST_SG_Larva_001"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    if (static bool has_all = false; game_entities().m_player.get() && !std::exchange(has_all, true)) {
        for (const auto& [item, how_many] : std::initializer_list<std::pair<const char*, float>>{{"ITEM_WEAPON_MISSILE_MAX", 200.0f}, {"ITEM_WEAPON_MISSILE_CURRENT", 200.0f}, {"ITEM_WEAPON_SUPER_MISSILE_MAX", 20.0f},
                 {"ITEM_WEAPON_SUPER_MISSILE_CURRENT", 20.0f}, {"ITEM_WEAPON_CHARGE_BEAM", 1.0f}, {"ITEM_WEAPON_ICE_BEAM", 1.0f}, {"ITEM_WEAPON_PLASMA_BEAM", 1.0f}, {"ITEM_VARIA_SUIT", 1.0f}, {"ITEM_GRAVITY_SUIT", 1.0f}, {"ITEM_MORPH_BALL", 1.0f}, {"ITEM_WEAPON_BOMB", 1.0f}})
            script::call("Game.SetItemAmount", {"Samus", item, how_many});
        dynamic_cast<CSamusModelUpdaterComponent*>(her().way(Way::kModelUpdater))->choose_model();   // an item alone doesn't change what she wears
    }
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) {
        check(false, std::string(part.name) + ": it takes too long");
        tells("late", std::min(killed() + 1, 10));
    }
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    now = std::min(now + 1, parts.size()), began = frame + 1;
}

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(kSteps, kChecks);
}

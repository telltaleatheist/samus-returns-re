// The game itself, without a window, in Area 4, where the Diggernaut chases Samus. The scene comes and the machine goes after her; she stands still, is caught and dies, and goes on where the chase begins, with the
// machine behind her again. Then she gets away three times, by being put ahead of it: at the two safe points it leaves her and the music calms down, and where the next stage begins it comes back, the other way
// round and faster the farther she is. On both ways moheeks walk along what they stand on. The end's scene shows it get stuck and lose a sphere; the level is that of after the chase then, with two tanks elsewhere. She breaks the sphere, takes the Space Jump and jumps
// again in the air. Meanwhile it is written down which music plays. The test keeps her energy while she isn't to be caught. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "../audio/open_music.h"
#include "new_item_page.h"
#include "used_in_play.h"

#include "game/base/named_values.h"
#include "game/camera/camera_component.h"
#include "game/camera/metroid_camera.h"
#include "game/sound/game_music.h"
#include "game/world/collision_component.h"
#include "game/world/cutscene.h"
#include "game/world/diggernaut_chase.h"
#include "game/world/level_music.h"
#include "game/world/moheek_ai.h"
#include "game/world/spawn_point.h"

namespace {

using Machine = CManicMinerBotHiddenMovement;
constexpr uint32_t kWalked = 430;                    // until then the moheeks on the way are looked at
constexpr const char *kLevel = "s050_area5", *kSphere = "LE_PowerUp_SpaceJump";
constexpr const char *kChaseMusic = "m_boss_manic_miner_chase99", *kAreaMusic = "m_area4_5_basic01", *kHerEnd = "samusdeathstream";   // what fades to nothing is in brackets

const CEntity* machine() {
    for (const CEntity* const each : game_entities().m_stepped.m_entities)
        if (each && !each->is_going && dynamic_cast<const Machine*>(each->way(Way::kMovement))) return each;
    return nullptr;
}
const Machine* chase() {
    const CEntity* const it = machine();
    return it ? static_cast<const Machine*>(it->way(Way::kMovement)) : nullptr;
}
bool is_chased(int32_t stage) {
    const Machine* const it = chase();
    return it && it->m_stage == stage && it->m_chases && is_music_of(sound::MusicState::kCombat);
}
bool is_free() {
    const auto* const input = dynamic_cast<const CInputComponent*>(who().way(Way::kInput));
    return menu().m_state == CIngameMenu::kPlay && input && !input->m_ignores_all && !input->m_is_deaf && !cutscene_is_playing() && !menu().m_message.m_is_open;
}
// The collider with which it breaks the rock.
Bounds2 drill() {
    Collider* const its = static_cast<CCollisionComponent*>(machine()->way(Way::kCollision))->find(StringId("Drill"));
    its->find_bounds();
    return its->m_bounds;
}
bool is_in_picture() {
    const auto* const follows = dynamic_cast<const CMetroidCameraCtrl*>(game_camera(game_entities())->controller(StringId("METROID")));
    return follows && follows->m_target_ends.least > -5000 && follows->m_target_ends.most < 5000;
}
void is_well() { life().set_life(life().most(), false); }
void put_down(float x, float y) { who().put_at({x, y, 0}); }
void fire(bool held) {
    static bool is_held = false;
    if (std::exchange(is_held, held) == held) return;
    SDL_Event key{};
    key.type = held ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    key.key.scancode = SDL_SCANCODE_J, key.key.down = held;
    SDL_PushEvent(&key);
}
float from_x = 0;                                    // where the machine was

// A moheek of the way, whose path goes along what it stands on.
struct Walker {
    const char* name;
    float turned = 0, last = 0, least = 20000, most = -20000;
    uint32_t steps = 0, back = 0;

    void step() {
        for (const CEntity* const each : game_entities().m_stepped.m_entities) {
            const CSpawnPointComponent* const point = each && !each->is_going && dynamic_cast<const CMoheekAIComponent*>(each->way(Way::kAI)) ? point_of(*each) : nullptr;
            if (!point || point->entity->name != StringId(name)) continue;
            const GroundPath& path = static_cast<const CMoheekAIComponent*>(each->way(Way::kAI))->m_path;
            if (path.lines() == 0) return;
            const Vector2 a = path.line(0).from, b = path.line(path.lines() / 2).from;
            const Vector3 its = each->place.place();
            const float now = path.m_closed ? std::atan2(its.y - (a.y + b.y) / 2, its.x - (a.x + b.x) / 2) : its.x;
            if (steps++) turned += path.m_closed ? std::remainder(now - last, 6.2831853f) : 0, back += now < last;
            last = now, least = std::min(least, its.x), most = std::max(most, its.x);
        }
    }
};

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("ST_ManicMinerBot_Stage1"), StringId("samus"), 0, String(""), String(""));
        return since > 60 && !g_game->m_scenario_is_loading && std::string(kLevel) == g_game->m_scenario.c_str();
    }},
    {"the scene", 900, [](uint32_t since) {
        if (since == 0) put_down(-2750, -4200);
        static uint32_t taken = 0;
        if (!is_free()) ++taken;
        if (since % 60 == 30 && taken) save("scene_" + std::to_string(since));
        if (taken < 60 || !is_free()) return false;
        check(is_chased(0) && kept_start() == "ST_ManicMinerBot_Stage1", "a scene shows it come, and then it chases her, to other music; the game keeps the place");
        check(music_now() == kChaseMusic, "the music is that of the chase alone");
        from_x = machine()->place.place().x;
        return true;
    }},
    {"it catches her", 900, [](uint32_t since) {
        static uint32_t dead = 0;
        static bool in_picture = false, digs = false;
        if (!dead && since < 32) push(1, 0);
        const Machine* const it = chase();
        in_picture |= is_in_picture(), digs |= it && !it->m_spans.empty() && it->m_shown > 0;
        if (since % 20 == 0 && !dead) save("caught_" + std::to_string(since));
        if (!dead && life().is_dead()) {
            dead = since + 1;
            check(it->m_player_is_dead && drill().most.x > at().x - 300 && drill().least.x < at().x, "it catches her as she stands, and that is her end, with all of her energy");
            check(machine()->place.place().x > from_x + 300 && in_picture && digs, "until then it went after her through the rock, and the camera kept both in view");
        }
        if (dead && since == dead + 20) check(music_now() == kHerEnd, "that of her end alone is heard then");
        press_a(menu().m_state == CIngameMenu::kAfterDeath && since % 8 < 4);
        if (!dead || since < dead + 100 || life().is_dead() || !is_free()) return false;
        press_a(false);
        check(is_chased(0) && std::fabs(at().x + 1877) < 200 && machine()->place.place().x < from_x + 600, "she goes on at the beginning of the chase, and is chased again");
        save("again");
        return true;
    }},
    {"away and back", 900, [](uint32_t since) {
        static uint32_t away = 0, back = 0;
        const auto is_in = [](const char* level) { return !g_game->m_scenario_is_loading && std::string(level) == g_game->m_scenario.c_str() && game_entities().m_player.get(); };
        const auto go_to = [](const char* level, const char* place) { g_game->ask_for_scenario(String("c10_samus"), String(level), String(place), StringId("samus"), 0, String(""), String("")); };
        if (since == 40) check(music_now() == kChaseMusic, "with that music alone"), go_to("s040_area4", "StartPoint0");
        if (!away && since > 45 && is_in("s040_area4")) away = since;
        if (away && since == away + 60) check(music_now() == "t_m2_ancient_chozo_ruins_arr2_lp" && !is_music_of(sound::MusicState::kCombat), "in another level the music is that one's own"), go_to(kLevel, "ST_ManicMinerBot_Stage1");
        if (!back && away && since > away + 65 && is_in(kLevel)) back = since;
        if (!back || since < back + 20) return false;
        check(is_chased(0) && is_heard(kChaseMusic), "and as she comes back it chases her again, to its music");
        return true;
    }},
    {"the first safe point", 1500, [](uint32_t since) {
        static float near = 0, far = 0;
        is_well();
        if (since == 0) put_down(-887, -5300);
        if (since == 5) near = machine()->place.place().x;
        if (since == 15) near = machine()->place.place().x - near, put_down(9000, -5000), far = machine()->place.place().x;
        if (since == 25) far = machine()->place.place().x - far, check(far > near * 1.5f, "it goes the faster the farther she is");
        static Walker walks{"SP_Moheek_004"};
        if (since == 30) put_down(8620, -4980);
        if (since > 30 && since < kWalked) walks.step();
        if (since == 90 || since == 140) save("walks_" + std::to_string(since));
        if (since == kWalked) check(walks.least < 8400 && walks.most > 8700 && walks.back > 50, "a moheek on the way goes to and fro on its ledge");
        if (since == kWalked) put_down(10008, -5700);
        if (since == kWalked + 15) check(chase()->m_player_is_safe && !chase()->m_chases && !is_music_of(sound::MusicState::kCombat) && !is_in_picture(), "at the safe point camera and music are the usual ones again"), check(is_heard(kAreaMusic) && is_heard(std::string("(") + kChaseMusic + ")"), "the area's music comes back while that of the chase fades");
        if (since < kWalked + 30 || chase()->m_stage >= 0) return false;
        check(!life().is_dead() && machine()->place.place().x > 11000, "it goes to its way's end without her");
        check(music_now() == kAreaMusic, "and the area's music is alone");
        save("safe");
        return true;
    }},
    {"the second stage", 1500, [](uint32_t since) {
        is_well();
        if (since == 0) put_down(10998, -6900);
        if (since == 6) {
            check(is_chased(1) && kept_start() == "ST_ManicMinerBot_Stage2" && machine()->place.place().x > 11000, "farther down it comes from the other side, and the game keeps the place");
            from_x = machine()->place.place().x;
            put_down(9000, -7300);
        }
        if (since == 26) check(machine()->place.place().x < from_x - 200 && drill().most.x > at().x, "to the left"), save("second");
        static Walker walks[] = {{"SP_Moheek_002"}, {"SP_Moheek_003"}};
        if (since == 30) put_down(-900, -6300);
        if (since > 30 && since < kWalked)
            for (Walker& each : walks) each.step();
        if (since == 80 || since == 130) save("round_" + std::to_string(since));
        if (since == kWalked) check(std::fabs(walks[0].turned) > 6.2f && std::fabs(walks[1].turned) > 6.2f, "two moheeks on the way go round their blocks"), put_down(-2992, -7400);
        if (since < kWalked + 30 || chase()->m_stage >= 0) return false;
        check(!life().is_dead() && machine()->place.place().x < -2000, "there it leaves her, too");
        return true;
    }},
    {"the third stage", 1500, [](uint32_t since) {
        is_well();
        if (since == 0) put_down(-2743, -8650);
        if (since == 20) check(is_chased(2) && kept_start() == "ST_ManicMinerBot_Stage3", "and it comes a third time"), save("third"), check(is_heard(kChaseMusic), "with its music");
        if (since == 40) put_down(12800, -8500);
        if (since == 100) put_down(14150, -7850);
        if (since > 100 && since % 60 == 0) save("end_" + std::to_string(since));
        if (since < 120 || chase()) return false;
        check(!life().is_dead() && !is_free(), "at the end of it a scene takes over, without the machine that chased her");
        return true;
    }},
    {"the scene of its end", 1500, [](uint32_t since) {
        if (since % 60 == 0) save("over_" + std::to_string(since));
        if (since < 60 || !is_free()) return false;
        bool over = false;
        g_game->kept(GameObject::Kept::kNow).get(section_of_level(), StringId("ChaseFinished"), &over);
        check(over && !machine() && !is_music_of(sound::MusicState::kCombat), "the level knows that it is over");
        check(music_now() == kAreaMusic, "and the area's music is back");
        const auto stands_at = [](const char* tank, const char* point) {
            const CEntity* const its = one_called(tank);
            const LevelPoint* const there = point_of_level(point);
            return its && there && std::hypot(its->place.place().x - there->at.x, its->place.place().y - there->at.y) < 1;
        };
        check(stands_at("LE_Item_003", "LM_TankPosition_AfterChase") && stands_at("LE_Item_010", "LM_TankPosition_AfterChase001"), "two tanks are where the rooms of after the chase have them");
        const CEntity* const sphere = one_called(kSphere);
        check(sphere && sphere->on && std::fabs(sphere->place.place().x - 13623) < 5 && has("ITEM_SPACE_JUMP") == 0, "and it has lost a sphere");
        return true;
    }},
    {"the sphere", 900, [](uint32_t since) {
        static uint32_t by_it = 0;
        is_well();
        if (!by_it) {
            push(-1, 0);
            if (at().x < 13712) by_it = since;
            return false;
        }
        const uint32_t now = since - by_it;
        if (now > 10 && now <= 14) push(0, 1);       // out of the ball
        if (now > 40 && now <= 44) push(-1, 0);
        if (now > 56 && now <= 59) push(0, -1);      // on her knee
        fire((now > 72 && now <= 74) || (now > 86 && now <= 88));
        if (now == 140) save("open");
        if (now > 150 && has("ITEM_SPACE_JUMP") == 0) push(-1, 0);
        static bool told = false, read = false;
        told |= menu().m_message.m_is_open, read |= told && new_page_is_read(menu());
        press_a(told && !read && since % 8 < 4);
        press_b(read && !is_free() && since % 8 < 4);
        if (!read || !is_free()) return false;
        check(has("ITEM_SPACE_JUMP") > 0, "she breaks it and has the Space Jump, as a message says");
        return true;
    }},
    {"her jump", 400, [](uint32_t since) {
        static int again = 0;
        static float before = 0;
        static bool fell = false;
        is_well();
        if (since == 30) put_down(12700, -8500);
        if (since > 60) push(1, 0);
        const bool in_air = static_cast<const CMovementComponent*>(who().way(Way::kMovement))->in_air, falls = in_air && at().y < before;
        if (in_air && fell && at().y > before) ++again, save("jump_" + std::to_string(since));
        press_b(since > 75 && (since < 80 || (falls && at().y < -8230 && since % 4 < 2)));
        fell = falls, before = at().y;
        if (since < 160) return false;
        press_b(false);
        std::printf("  she rose %d times out of a fall\n", again);
        check(again >= 2, "she jumps again in the air");
        return true;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() { tell_music(); }

}  // namespace

int main() { return play("diggernaut-chase", 7600, 29); }

// The game itself, without a window, with the ball inside the Queen of Area 10: its bombs do nothing in her throat, hurt her at her heart until she spits it out or gets angry, and a Power Bomb hurts her wherever it is, and she spits the ball out at once,
// with a scene of its own. Near her end one kills her. In both scenes the bomb's flash goes by. All with the keys; only that she staggers, after which she bites, and how much life she has are asked for. The argument is what the random numbers begin with, and moves where Samus stands.
#include "queen_in_mouth.h"

#include "game/engine/fades.h"
#include "game/graphics/model_object.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/fx_component.h"
#include "game/world/model_component.h"
#include "game/world/queen_inside.h"
#include "game/world/scenario_entities.h"

namespace {

std::vector<const CBombMovement*> bombs() {
    std::vector<const CBombMovement*> all;
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (const auto* const its = each.get() ? dynamic_cast<const CBombMovement*>(each.get()->way(Way::kMovement)) : nullptr; its && !each.get()->is_going) all.push_back(its);
    return all;
}
int frame_of_ball() { return animation_of(her())->frame_in("FullBody"); }
float power_bombs() { return items_for(her())->amount(StringId("ITEM_WEAPON_POWER_BOMB_CURRENT")); }
const char* scene() { return g_cutscenes.plays() ? g_cutscenes.take().m_name.c_str() : ""; }

float most_inside() { return CTunableCharClassQueenAIComponent::s_tunable.inside_max_damage; }

bool is_ready(uint32_t since) {
    if (since == 0) static_cast<CInventoryComponent*>(her().way(Way::kInventory))->set(StringId("ITEM_WEAPON_GRAPPLE_BEAM"), 1), stands_at(her(), standing(), 11330);
    keeps_her_well(), press(kNone);
    return since > 30;
}

// Rolls to a frame of the ball's action, and says once it is there.
bool rolls_to(int frame) {
    const int now = frame_of_ball();
    if (!inside.deep || (now < frame ? (press({kLeft}), true) : false)) return false;
    return true;
}

// What her life was before each blow, and how often she was hurt.
struct Hurt {
    float life = 0, least = 0, most = 0;
    int times = 0;
    void look() {
        const float now = queen().life->life();
        if (now < life - 0.5f) ++times, most = std::max(most, life - now), least = least > 0 ? std::min(least, life - now) : life - now;
        life = now;
    }
    void begin() { *this = {}, life = queen().life->life(); }
} hurt;

bool in_her_throat(uint32_t since) {
    static bool laid = false, is_hers = false;
    static uint32_t gone = 0;
    if (since == 0) laid = is_hers = false, gone = 0, hurt.begin(), std::printf("  she has %.0f of %.0f, and %.0f is enough; a bomb %.1f times %.1f, a Power Bomb %.1f times %.1f\n", double(queen().life->life()), double(queen().life->most()), double(most_inside()), double(CTunableBomb::s_tunable.damage), double(CTunableCharClassQueenAIComponent::s_tunable.bomb), double(CTunablePowerBomb::s_tunable.damage), double(CTunableCharClassQueenAIComponent::s_tunable.power_bomb));
    if (!inside.goes(since)) return false;
    hurt.look();
    if (!inside.deep) return press(kNone), false;
    const auto all = bombs();
    if (!laid) press((inside.at - inside.deep) % 6 < 3 ? std::vector{kFires} : kNone);
    else press(kNone);
    if (!laid && !all.empty()) {
        laid = true, is_hers = dynamic_cast<const CBombQueenMovement*>(all[0]);
        const Vector3 at = all[0]->entity->place.place();
        std::printf("  a bomb at %.0f %.0f, the ball at %.0f %.0f in frame %d\n", double(at.x), double(at.y), double(here().x), double(here().y), frame_of_ball());
        check(is_hers && std::fabs(at.x - here().x) < 90 && std::fabs(at.y - here().y) < 90, "the ball lays a bomb of its own kind in there, beside it");
        return false;
    }
    if (laid && all.empty() && !gone) gone = inside.at;
    if (laid && inside.at % 5 == 0) save("throat_" + std::to_string(1000 + inside.at));
    if (!gone) return false;
    check(hurt.times == 0 && ball()->is_inside_queen(), "one that was laid before her heart goes off, and doesn't hurt her");
    return true;
}

// Whether someone in the scene has her colors, as they are by her life.
bool looks_like_her() {
    const auto& own = queen().own->way(Way::kModelUpdater)->drawn_model()->model()->m_materials;
    return std::ranges::any_of(g_cutscenes.take().m_actors, [&](const auto& each) {
        CComponent* const updater = each.m_plays ? each.m_plays->m_entity->way(Way::kModelUpdater) : nullptr;
        const DrawnModel* const drawn = updater ? updater->drawn_model() : nullptr;
        return drawn && drawn->model() && drawn->model()->m_materials.size() == own.size() && !queen().ai->m_life_colors.empty() && std::ranges::all_of(queen().ai->m_life_colors, [&](const auto& its) {
            return std::equal(own[its.m_material].m_mix[2], own[its.m_material].m_mix[2] + 4, drawn->model()->m_materials[its.m_material].m_mix[2]);
        });
    });
}

// A Power Bomb goes on in the scene that begins as it goes off: its flash comes and goes, and then it is no more.
struct Flash {
    bool was_lit = false, was_there = false;
    uint32_t gone = 0;                               // the scene's step
    void look(uint32_t at) {
        const ScreenFade& fade = g_game->m_second_fade;
        was_there |= !bombs().empty(), was_lit |= fade.m_is_out;
        if (!gone && was_lit && bombs().empty() && !fade.m_is_out && !fade.m_rectangle->m_is_fading) gone = at;
    }
    void tell(const char* what) const {
        std::printf("  the flash is over in step %u of the scene\n", gone);
        check(was_there && was_lit && gone > 30 && gone < 70, what);
    }
} flash;

// Until she lets go of it. `power`: with one Power Bomb.
struct Fight {
    uint32_t laid = 0;                               // the ball's frame then
    uint32_t scene_at = 0, over = 0, flashes = 0, most_at_once = 0;
    size_t left = 0;                                 // bombs, as the scene has begun
    float harm = 0;
    bool as_she_is = false;                          // in the scene she has the colors of her life
    float red = 0, green = 0;                        // the first of them then
    std::string scene;
    bool goes(uint32_t since, bool power, const char* picture) {
        if (since == 0) *this = {}, hurt.begin(), flash = {};
        hurt.look();
        const Queen it = queen();
        if (!scene_at) {
            inside.goes(since + 1);
            if (::scene()[0]) {
                scene_at = since, scene = ::scene(), left = bombs().size(), harm = it.ai->m_damage_inside, save(std::string(picture) + "_scene");
                return false;
            }
            if (const auto* const effects = dynamic_cast<const CFXComponent*>(it.ai->m_inside.get()->way(Way::kFX)); effects && effects->m_hurt_left > 0) ++flashes;
            const auto all = bombs();
            most_at_once = std::max(most_at_once, uint32_t(all.size()));
            if (since % 5 == 0) save(std::string(picture) + "_" + std::to_string(1000 + since));
            if (!rolls_to(power ? 100 : 120)) return false;
            if (power && all.empty() && !laid) press((inside.at - inside.deep) % 6 < 3 ? std::vector{kMissiles, kFires} : std::vector{kMissiles});
            else if (!power) press(since % 6 < 3 ? std::vector{kFires} : kNone);
            else press(kNone);
            if (!laid && !all.empty()) laid = uint32_t(frame_of_ball());
            return false;
        }
        if (since == scene_at + 20 && g_cutscenes.plays()) {
            const float* const color = queen().own->way(Way::kModelUpdater)->drawn_model()->model()->m_materials[queen().ai->m_life_colors.front().m_material].m_mix[2];
            as_she_is = looks_like_her(), red = color[0], green = color[1];
        }
        press(kNone), keeps_her_well();
        flash.look(since - scene_at);
        if ((since - scene_at) % 12 == 0) save(std::string(picture) + "_spit_" + std::to_string(1000 + since - scene_at));
        if (g_cutscenes.plays()) return false;
        if (!over) over = since;
        if (since < over + 40) return false;
        std::printf("  hurt %d times, by %.0f to %.0f, %.0f in all, %u bombs at once, %u steps of flashes; the scene '%s' after %u steps\n", hurt.times, double(hurt.least), double(hurt.most), double(harm), most_at_once, flashes, scene.c_str(), scene_at), std::printf("  the first in frame %u of the ball\n", laid);
        std::printf("  in the scene: red %.3f, green %.3f\n", double(red), double(green));
        check(as_she_is, "in the scene she has the colors that go with her life");
        tells("after it");
        return true;
    }
} fight;

void is_out(const char* what) {
    check(is_ball() && !ball()->is_inside_queen() && !is_ignored() && here().x > 0 && is_solid() && !queen().ai->m_inside.get()->on && !her_camera(), what);
}

bool bombs_at_her_heart(uint32_t since) {
    const Queen it = queen();
    if (since == 0) it.life->set_life(it.life->most(), false);
    if (!fight.goes(since, false, "heart")) return false;
    check(hurt.times > 3 && fight.flashes > 10, "at her heart each one hurts her, and her inside flashes");
    check(fight.harm >= most_inside() && fight.harm - hurt.most < most_inside() && fight.scene.starts_with("cutscenes/metroidqueenspit/"), "until it is enough, and she spits the ball out");
    check(fight.left > 0, "the other bombs are still there as that scene begins");
    is_out("then the ball is before her, and she is as before");
    return true;
}
bool a_power_bomb(uint32_t since) {
    static float had = 0;
    const Queen it = queen();
    if (since == 0) it.life->set_life(it.life->most(), false), had = power_bombs();
    if (!fight.goes(since, true, "power")) return false;
    check(hurt.times == 1 && power_bombs() == had - 1 && fight.laid > 0 && fight.laid < 115, "a single Power Bomb hurts her, though it isn't at her heart");
    check(fight.scene.starts_with("cutscenes/metroidqueenspitpowerbomb/"), "and she spits the ball out at once, in a scene of its own");
    flash.tell("over which the bomb's flash doesn't stay");
    is_out("after which the ball is before her");
    return true;
}
bool gets_angry(uint32_t since) {
    static int32_t stage = 0;
    static bool staggers = false;
    const Queen it = queen();
    if (since == 0) stage = it.ai->m_preset, staggers = false, it.life->set_life(it.life->most() * CTunableCharClassQueenAIComponent::s_tunable.stage_2_life_share + 15, false);
    if (!fight.scene_at) g_game->m_first_fade.m_is_out = true;     // as if the picture was dark
    staggers |= fight.scene_at && plays(it, "stagger");
    if (!fight.goes(since, false, "angry")) return false;
    std::printf("  stage %d, then %d\n", stage, it.ai->m_preset);
    check(hurt.times <= 2 && fight.harm < most_inside() && it.ai->m_preset == stage + 1, "a bomb that brings her to her next stage makes her spit it out before that");
    check(fight.red > fight.green, "and by then she is red");
    check(fight.most_at_once > 1 && fight.left == 0, "a scene that begins in the dark takes all bombs away");
    check(staggers, "and she staggers for it once the ball is out");
    return true;
}

// Near her end a Power Bomb inside her kills her.
bool kills_her(uint32_t since) {
    static uint32_t scene_at = 0;
    if (since == 0) scene_at = 0, flash = {}, queen().ai->m_staggered_last = true;
    if (!scene_at) {
        if (scene()[0]) return scene_at = since, check(!queen() && std::string_view(scene()).starts_with("cutscenes/metroidqueendeath/"), "near her end a Power Bomb inside her kills her, and her last scene begins"), false;
        inside.goes(since + 1);
        if (!rolls_to(100)) return false;
        press(bombs().empty() && (inside.at - inside.deep) % 6 < 3 ? std::vector{kMissiles, kFires} : std::vector{kMissiles});
        return false;
    }
    press(kNone);
    const uint32_t at = since - scene_at;
    if (at % 20 == 0) save("death_" + std::to_string(1000 + at));
    flash.look(at);
    if (at < 120) return false;
    flash.tell("the bomb's flash doesn't stay over the scene of her death");
    check(g_cutscenes.plays(), "which goes on");
    return true;
}

#define OPEN {"she rests", 900, goes_back}, {"struck back", 600, opens}, {"pulled", 300, pulls}
const Part kParts[] = {
    {"falls in", 400, [](uint32_t) { return press(here().x < 852 && here().y > 12000 ? std::vector{kRight} : kNone), g_cutscenes.plays(); }},
    {"the scene", 1200, [](uint32_t) { return press(kNone), !g_cutscenes.plays(); }},
    {"she rests", 900, goes_back}, {"ready", 60, is_ready},
    OPEN, {"in her throat", 400, in_her_throat}, {"at her heart", 900, bombs_at_her_heart},
    OPEN, {"rolls in", 200, [](uint32_t since) { return inside.goes(since); }}, {"a Power Bomb", 900, a_power_bomb},
    OPEN, {"rolls in", 200, [](uint32_t since) { return inside.goes(since); }}, {"to her next stage", 900, gets_angry},
    OPEN, {"rolls in", 200, [](uint32_t since) { return inside.goes(since); }}, {"to her death", 300, kills_her},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on), void(&strike);  // of the first Metroid's
    return play(12000, 29);
}

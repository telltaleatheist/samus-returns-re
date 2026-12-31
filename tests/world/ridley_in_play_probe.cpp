// The game itself, without a window, with Ridley on the surface. Samus walks into his room, the scene in which he comes plays, and he has the Baby in his hand. He flies as far from her as he wants to be, back or on as she runs, in his room only, and higher up when she is; he does nothing else yet.
// Only what hurts him in the original does, at his head and chest; his touch throws her back, she shoots him by the buttons, he gets redder with his life, and Samus dies there and tries again. The argument is what the random numbers begin with, and moves where Samus stands.
#include "ridley_in_play.h"

#include "game/combat/guns.h"
#include "game/world/gun_component.h"

#include "game/graphics/drawer.h"
#include "game/graphics/flat_objects.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/scene.h"
#include "game/graphics/surroundings.h"
#include "game/menus/ingame_menu.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/model_component.h"
#include "game/world/ridley_room.h"

namespace {

CIngameMenu& menu() { return *static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()); }
float ahead(const Ridley& it) { return (it.turned() > 0 ? 1.0f : -1.0f) * (here().x - it.at().x); }   // how far before him she is

bool holds_baby(const Ridley& it) {
    CEntity* const one = baby();
    auto* const its = one ? dynamic_cast<CModelUpdaterComponent*>(one->way(Way::kModelUpdater)) : nullptr;
    if (!its || !its->m_held || !its->m_hangs_on.get()) return false;
    const Vector3 at = its->m_held->m_object.m_place.place();
    return std::hypot(at.x - it.at().x, at.y - it.at().y) < 700 && !its->m_held->m_object.m_unseen;
}

// How many things of the scenery the scene has left out of the picture.
size_t left_out() {
    size_t found = 0;
    const auto& objects = static_cast<const WorldObjects&>(*g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects);
    for (uint32_t i = 0; i < objects.m_count; ++i) found += objects.m_all[i]->m_left_out;
    return found;
}

bool comes(uint32_t since, const char* when) {
    static size_t at_first = 0, most = 0, last = 0;
    press(kNone);
    last = left_out();
    if (since == 0) at_first = most = last;
    most = std::max(most, last);
    if (since == 0) check(std::strstr(g_cutscenes.take().m_name.c_str(), "ridley1") != nullptr, std::string(when) + "his scene plays");
    if (since % 60 == 0) save("scene_" + std::to_string(1000 + since));
    if (g_cutscenes.plays()) return false;
    tells("over");
    const Ridley it = ridley_now();
    if (it) it.ai->m_forced_attack = StringId("none of them");   // he attacks in ridley_strikes_in_play
    check(since > 500 && it && fight_camera() && fight_camera()->boss() == it.own && it.life->life() == it.life->most() && it.ai->m_preset == 0 && it.ai->m_shown_loss == 0,
          std::string(when) + "after it he is there, and the fight's camera with him");
    const std::optional<Bounds2> room = ridleys_room();
    check(most == at_first + 2 && last + 2 == at_first, std::string(when) + "his scene hides two things more for a while, and shows the two of the storm");
    check(it && room && room->least.x < it.at().x && it.at().x < room->most.x && room->least.y < it.at().y && it.at().y < room->most.y, std::string(when) + "he knows his room");
    return true;
}

// She runs to and fro and then stands.
bool flies(uint32_t since) {
    static float nearest = 0, farthest = 0;
    static uint32_t looks_away = 0, longest = 0;
    static bool is_in_room = true, was_back = false, was_on = false;
    static Vector3 before{0, 0, 0};
    const Ridley it = ridley_now();
    const Bounds2& room = it.ai->m_room;
    it.ai->m810 = 0;                                 // the turns after which he stomps all the same
    keeps_her_well();
    if (since == 0) nearest = 1e9f, before = it.at();
    const uint32_t runs = 230 + 20 * first_number;
    press(since > 1200 ? kNone : since / runs % 2 ? std::vector{kLeft} : std::vector{kRight});
    is_in_room &= room.least.x < it.at().x && it.at().x < room.most.x && room.least.y + it.ai->settings().m_flies_at / 2 < it.at().y && it.at().y < room.most.y;
    looks_away = ahead(it) < 0 ? looks_away + 1 : 0, longest = std::max(longest, looks_away);
    const float goes = (it.at().x - before.x) * (it.turned() > 0 ? 1.0f : -1.0f);
    was_back |= goes < -5, was_on |= goes > 5, before = it.at();
    if (since > 1300) nearest = std::min(nearest, std::fabs(ahead(it))), farthest = std::max(farthest, std::fabs(ahead(it)));
    if (since % 60 == 0) tells("flies"), save("flies_" + std::to_string(10000 + since));
    if (since < 1500) return false;
    std::printf("  from %.0f to %.0f far, looks away for %u steps\n", double(nearest), double(farthest), longest);
    const auto& its = it.ai->settings();
    check(is_in_room && was_back && was_on, "he flies on and back, in his room only");
    check(longest < 90, "he turns after her");
    check(nearest > its.m_least_flying - 30 && farthest < its.m_most_flying + 30 && std::fabs(it.at().y - room.least.y - its.m_flies_at) < 30, "while she stands he is as far from her and as high as he wants to be");
    check(holds_baby(it) && baby()->place.scale().x == 1, "the Baby is in his hand");
    return true;
}

bool flies_high(uint32_t since) {
    const Ridley it = ridley_now();
    const auto& its = it.ai->settings();
    const float high = it.ai->m_room.least.y + its.m_high_from + 300;
    keeps_her_well(), press(kNone);
    stands_at(her(), -8500 + 100 * float(first_number), high);   // she falls from there in each step
    if (since % 60 == 0) tells("high"), save("high_" + std::to_string(1000 + since));
    if (since < 240) return false;
    check(std::fabs(ahead(it)) > its.m_least_flying_high - 30 && std::fabs(ahead(it)) < its.m_most_flying_high + 30 && std::fabs(it.at().y - high) < 100, "high up she has him farther away, and as high as she is");
    return true;
}

bool hurt_by(const Ridley& it, uint32_t kinds, const char* part, HitResult wanted) {
    it.life->set_life(it.life->most(), false);
    const HitResult answer = hits(it, kinds, 100, part);
    const float lost = it.life->most() - it.life->life();
    if (answer == HitResult::kHurt) std::printf("  kinds %x at his %s: of 100 he loses %.1f\n", kinds, part, double(lost));
    return answer == wanted && (lost > 0) == (wanted == HitResult::kHurt);
}

const Part kParts[] = {
    {"goes in", 400, [](uint32_t since) {
        if (since == 0) check(!ridley_now() && !ridleys_room() && baby(), "he isn't there before the scene, and the Baby is with her");
        if (since == 1) {
            const CGun* const gun = dynamic_cast<CGunComponent*>(her().way(Way::kGun))->m_gun;
            check(gun && gun->m_colors_cannon && gun->m_color[1] > gun->m_color[0] && gun->m_color[1] > gun->m_color[2], "the Plasma Beam is in her hand, and her cannon green");
        }
        press(std::vector{kRight});
        return g_cutscenes.plays();
    }},
    {"the scene", 1200, [](uint32_t since) { return comes(since, ""); }},
    {"he flies", 1600, flies},
    {"she is high up", 400, flies_high},
    {"what hurts him", 100, [](uint32_t since) {
        const Ridley it = ridley_now();
        keeps_her_well(), press(kNone);
        if (since == 0) {
            bool all = true, none = true;
            for (const char* const part : {"head", "chest"})
                for (const uint32_t kind : {uint32_t(kPlasmaBeam), uint32_t(kPlasmaBeam | kChargeBeam), uint32_t(kIceBeam), uint32_t(game::kSuperMissile)}) all = hurt_by(it, kind, part, HitResult::kHurt) && all;
            check(all, "beams and Super Missiles hurt him at his head and his chest");
            check(it.ai->m_flashes_for > 0 && it.ai->m_cries_again_in > 0, "he flashes and cries");
            for (const uint32_t kind : {kMissile, kGrappleBeam}) none = hurt_by(it, kind, "head", HitResult::kNoHarm) && none;
            for (const uint32_t kind : {kBomb, kPowerBomb, kScrewAttack}) none = hurt_by(it, kind, "head", HitResult::kCannotBeHurt) && none;
            check(none, "missiles, the Grapple Beam, bombs and the Screw Attack don't");
            save("flash");
        }
        if (it.ai->m_flashes_for > 0) return false;
        check(it.ai->m_flashed_for == 0, "the flash ends");
        return true;
    }},
    {"his touch", 300, [](uint32_t since) {
        const Ridley it = ridley_now();
        keeps_her_well();
        press(kNone);
        if (since % 30 == 0) stands_at(her(), it.at().x, it.at().y);
        if (plays(her()).rfind("impact", 0) != 0) return false;
        tells("thrown back");
        check(true, "whoever touches him is thrown back");
        return true;
    }},
    {"she shoots", 1500, [](uint32_t since) {
        const Ridley it = ridley_now();
        keeps_her_well();
        if (since == 0) it.life->set_life(it.life->most(), false), stands_at(her(), -8500 + 100 * float(first_number), 2060);
        const Collider* const head = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId("head"));
        const Vector3 middle{(head->m_bounds.least.x + head->m_bounds.most.x) / 2, (head->m_bounds.least.y + head->m_bounds.most.y) / 2, 0};
        bool is_in_line = false;
        std::vector<SDL_Scancode> keys = aims_at(middle, &is_in_line);
        if (since % 12 < 4) keys.push_back(kFires);
        press(keys);
        if (since % 30 == 0) save("shoots_" + std::to_string(1000 + since));
        const float lost = it.life->most() - it.life->life();
        if (lost < 200) return false;
        press(kNone);
        std::printf("  he lost %.0f\n", double(lost));
        check(true, "her beam hurts him, shot by the buttons");
        return true;
    }},
    {"his colors", 400, [](uint32_t since) {
        static float last = 0;
        const Ridley it = ridley_now();
        keeps_her_well(), press(kNone);
        const float border = it.ai->settings().preset_from(1) * it.life->most(), most = it.life->most();
        if (since == 0) stands_at(her(), it.at().x + ahead(it) * (it.turned() > 0 ? 1 : -1), 2060);
        if (since % 60 == 0) it.life->set_life(most - (most - border) * float(since / 60) / 4, false);
        if (since % 60 != 59) return false;
        save("colors_" + std::to_string(since / 60));
        const float shown = it.ai->m_shown_loss;
        std::printf("  life %.0f, shown %.2f, green %.2f of %.2f\n", double(it.life->life()), double(shown), double(it.ai->m_colors[0][1]), double(it.ai->m_unhurt[0][1]));
        if (since / 60 == 0) last = -1;
        check(shown > last && it.ai->m_preset == 0, "the less life, the more his colors change");
        last = shown;
        return since / 60 == 3;
    }},
    {"his next stage", 2000, [](uint32_t since) {
        const Ridley it = ridley_now();
        keeps_her_well(), press(kNone);
        if (since == 0) {
            it.life->set_life(it.ai->settings().preset_from(1) * it.life->most() + 1, false);
            hits(it, kPlasmaBeam, 1000, "head");
            check(it.ai->m_preset == 1 && it.ai->m_shown_loss < 0.1f, "below a border of his life he is in his next stage, and begins it unhurt");
        }
        static uint32_t over = 0;
        if (g_cutscenes.plays()) over = since;       // the scene of that stage: ridley_beaten_in_play
        if (!over || since < over + 60) return false;
        save("second_stage");
        tells("down");
        check(it.ai->m_wants == CEnemyMovement::State::kWalking && it.at().y < it.ai->m_room.least.y + 350, "then he comes down");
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
    {"goes in again", 1500, [](uint32_t since) {
        keeps_her_well();
        press(std::vector{kRight});
        if (since == 0) check(!ridley_now() && here().y > 9000 && baby(), "she goes on before his room, he isn't there, and the Baby is with her");
        return g_cutscenes.plays();
    }},
    {"the scene again", 1200, [](uint32_t since) { return comes(since, "again: "); }},
    {"he flies again", 1600, flies},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(11000, 33);
}

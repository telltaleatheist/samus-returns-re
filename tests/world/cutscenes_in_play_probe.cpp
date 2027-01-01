// The game itself, without a window: the cutscene of the first level's seal plays from its beginning to its end. An actor stands for Samus, who isn't seen meanwhile; a file moves the camera, at once, and at the end it eases back; the
// level stands still, but for the seal; in its 308th frame the actor finds the seal. Afterwards Samus stands where the actor ended, turned as it was, and can be moved. With takes switched off the same one is passed over.
// With "skips": the same scene is played through without and with START pressed once, then skipped by START pressed twice, early, in the middle and in its last frame. What is left then is as after the whole scene.
// Its pictures: cutscene_seal_before, cutscene_seal_60, _150, _250, _350, _450, _500 and _after.
#include "used_in_play.h"

#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/input/inputs.h"
#include "game/math/matrix.h"
#include "game/menus/label.h"
#include "game/text/button_signs.h"
#include "game/world/cutscene.h"
#include "game/world/player_life.h"
#include "game/world/sound_there.h"
#include "game/world/sub_areas.h"
#include "game/world/usable_component.h"
#include "upgrades/one_view.h"

namespace {

constexpr const char *kTake = "cutscenes/introdnastatue/takes/01/introdnastatue01.bmscu", *kSeal = "LE_ChozoUnlockAreaDNA";
const CUsableComponent& seal() { return *dynamic_cast<const CUsableComponent*>(one_called(kSeal)->part(StringId("USABLE"))); }
CPlayerLifeComponent& her_life() { return dynamic_cast<CPlayerLifeComponent&>(*who().way(Way::kLife)); }
const CCameraComponent& camera() { return *game_camera(game_entities()); }
CEntity* actor() {
    const Take& take = g_cutscenes.take();
    return take.has_cast() ? take.m_actors.front().m_plays->m_entity : nullptr;
}
float far_off(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }
std::string text(const Vector3& v) { return std::to_string(v.x) + " " + std::to_string(v.y) + " " + std::to_string(v.z); }
bool is_seen(const CEntity& one) { return static_cast<const CModelUpdaterComponent*>(one.way(Way::kModelUpdater))->m_visible; }

// Where that joint of what it plays is in the world at the end of it, or now.
Vector3 joint_of(CEntity& one, bool at_end) {
    const CAnimationComponent& plays = *animation_of(one);
    const Action* const action = plays.action_in("FullBody");
    Matrix joint = scale_matrix(1, 1, 1);
    if (!action || !plays.joint_in(at_end ? action->seconds : plays.seconds_in("FullBody"), action, StringId("C01_Master_SKN"), &joint)) check(false, "the joint is there");
    return {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
}

bool has_its_pack() {
    const List<StringId>& packs = g_sub_areas->loaded().m_packs;
    return std::any_of(packs.begin(), packs.end(), [](const StringId& each) { return std::string_view(each.c_str()).find("introdnastatue") != std::string_view::npos; });
}
bool in_one_room() { return g_sub_areas->crossing() == SubAreas::Crossing::kNone && !g_game->m_first_fade.m_is_out; }
constexpr const char* kPool = "LE_HazarousPool";
Vector3 before, camera_before, ends, last_camera;
float most_at_once = 0;
uint32_t steps_before = 0, pool_before = 0;

const std::vector<Part> kParts = {
    {"to the seal", 400, [](uint32_t since) {
        if (!since) put({10249, -5000, 0}, -1);
        if (since < 60) return false;
        if (g_cutscenes.plays()) return true;
        if (since == 60) check(!seal().was_found(), "the seal isn't found yet");
        before = at(), camera_before = camera().position();
        save("cutscene_seal_before");
        her_life().m_not_hurt_for = 30, her_life().flash(CPlayerLifeComponent::Flash::kUnhurt, 30);   // as one who was just hit
        push(-1, 0);
        return false;
    }},
    {"it plays", 560, [](uint32_t since) {
        if (!since) {
            check(!her_life().cannot_be_hurt() && her_life().m_flash_left == 0, "she doesn't flash any more, and can be hurt again");
            check(actor(), "as she comes to the seal the cutscene begins, and has its cast");
            check(!is_seen(who()) && is_seen(*actor()), "the actor is there, and Samus isn't");
            ends = joint_of(*actor(), true);
            steps_before = one_called(kSeal)->steps_taken, pool_before = one_called(kPool)->steps_taken;
            last_camera = camera().position();
            std::printf("  the camera was at %s and is at %s\n", text(camera_before).c_str(), text(last_camera).c_str());
        }
        if (g_cutscenes.plays()) {
            const Vector3 now = camera().position();
            most_at_once = std::max(most_at_once, far_off(now, last_camera));
            last_camera = now;
            if (since % 50 == 0) std::printf("  %u: actor %s, camera %s, ear %s\n", since, text(joint_of(*actor(), false)).c_str(), text(now).c_str(), text(g_ear).c_str());
            if (since == 300) check(!seal().was_found(), "after 300 frames it isn't found");
            if (since == 312) check(seal().was_found(), "after 312 it is");
            if (since == 400) check(one_called(kSeal)->steps_taken >= steps_before + 398 && one_called(kPool)->steps_taken == pool_before, "the seal goes on, as the script asks, and the pool stands still"), check(g_drawer->m_in_cutscene, "the drawer knows of the cutscene");
            for (const uint32_t each : {60, 150, 250, 350, 450, 500})
                if (since == each) save("cutscene_seal_" + std::to_string(each));
            return false;
        }
        std::printf("  over after %u steps; the camera's longest way in one was %.1f\n", since, double(most_at_once));
        check(since >= 508 && since <= 511, "it takes its 510 frames");
        check(most_at_once < 200, "the camera never jumps");
        const Vector3 joint = joint_of(who(), false);
        std::printf("  before %s; now %s, turned %.3f; its joint %s, the actor's %s\n", text(before).c_str(), text(at()).c_str(), double(who().place.angles().y), text(joint).c_str(), text(ends).c_str());
        check(is_seen(who()) && !actor() && !g_drawer->m_in_cutscene, "Samus is there again, and the actor is gone");
        check(std::fabs(joint.x - ends.x) < 1 && std::fabs(joint.y - ends.y) < 5, "she stands where the actor did");
        bool kept = false;
        check(g_game->m_board.get(StringId("PlayedCutscenes").hash(), StringId(kTake), &kept) && kept, "it is kept that it was played");
        return true;
    }},
    {"she walks", 60, [](uint32_t since) {
        static float from = 0;
        if (since == 5) save("cutscene_seal_after"), from = at().x;
        if (since >= 5) push(1, 0);
        if (since < 50) return false;
        check(at().x > from + 100, "she can be moved: " + std::to_string(at().x - from));
        check(camera().first() && camera().first()->m_name != StringId("ANIMATED"), "the level's camera has her again");
        return true;
    }},
    // Its files go with the seal's sub-area. If one stayed open they would be told to go at every edge from then on, and each would be a faded crossing.
    {"to another room", 300, [](uint32_t since) {
        if (!since) check(has_its_pack(), "the scene's pack is there with the seal's room"), put({-1455, -8200, 0}, -1);
        if (since < 5 || !in_one_room()) return false;
        check(!has_its_pack(), "and is gone in a room far from it");
        return true;
    }},
    {"over an edge", 200, [](uint32_t since) {
        static const SubAreaState* first = nullptr;
        static bool faded = false;
        if (!since) first = g_sub_areas->now();
        faded |= g_sub_areas->crossing() == SubAreas::Crossing::kFaded;
        push(-1, 0);
        if (g_sub_areas->now() == first) return false;
        check(!faded, "where no files change the next room comes without a black picture");
        return true;
    }},
    {"passed over", 10, [](uint32_t since) {
        if (!since) {
            g_plays_takes = false;
            script::call("Game.LaunchCutscene", {kTake});
            check(!actor(), "switched off it has no cast");
        }
        if (since < 3) return false;
        check(!g_cutscenes.plays() && is_seen(who()), "and is passed over");
        return true;
    }},
};
// What is left once it is over and the picture is there again.
struct Left {
    Vector3 place, turned, seen_from;
    float nearest, farthest;
    std::string who_steers, does;
    bool found, marked, marked_in_checkpoint, dark, fades, in_cutscene, slanted, seen, hears;
    int32_t menu_state;
};
Left left_now() {
    const auto marked = [](Blackboard& board) {
        bool kept = false;
        return board.get(StringId("PlayedCutscenes").hash(), StringId(kTake), &kept) && kept;
    };
    const auto* const input = dynamic_cast<const CInputComponent*>(who().way(Way::kInput));
    return {at(), who().place.angles(), camera().position(), camera().m_nearest, camera().m_farthest, camera().first() ? camera().first()->m_name.c_str() : "", actions_of(who()), seal().was_found(),
            marked(g_game->m_board), marked(g_game->m_checkpoint_board), g_game->m_first_fade.m_is_out, g_game->m_first_fade.m_rectangle->m_is_fading, g_drawer->m_in_cutscene, g_drawer->m_slanted_view < 0,
            is_seen(who()), !input->is_input_ignored(), menu().m_state};
}
std::string differs(const Left& a, const Left& b) {
    std::string all;
    const auto say = [&all](const char* what, bool same) { if (!same) all += std::string(" ") + what; };
    say("place", far_off(a.place, b.place) < 0.5f), say("turned", far_off(a.turned, b.turned) < 0.01f), say("camera", far_off(a.seen_from, b.seen_from) < 5);
    say("range", a.nearest == b.nearest && a.farthest == b.farthest), say("steers", a.who_steers == b.who_steers), say("action", a.does == b.does), say("found", a.found == b.found);
    say("marks", a.marked == b.marked && a.marked_in_checkpoint == b.marked_in_checkpoint), say("dark", a.dark == b.dark && a.fades == b.fades), say("drawer", a.in_cutscene == b.in_cutscene && a.slanted == b.slanted);
    say("seen", a.seen == b.seen && a.hears == b.hears), say("menu", a.menu_state == b.menu_state);
    return all;
}

// One run of it: START is pressed in these of its frames, and it lasts so long.
struct Run { const char* name; int first, second; uint32_t least, most; };
constexpr Run kRuns[] = {{"not seen before", 20, 28, 508, 512}, {"once", 100, -1, 508, 512}, {"early", 12, 20, 38, 42}, {"in the middle", 250, 258, 276, 280}, {"in the last frame", 480, 508, 525, 530}};
std::optional<Left> whole;

void press_start(bool on) {
    SDL_SetJoystickVirtualButton(pad, SDL_GAMEPAD_BUTTON_START, on);
    SDL_UpdateJoysticks();
}
bool pauses(uint32_t since) {
    static bool opened = false;
    if (!since) opened = false;
    press_start(since == 2 || since == 3 || since == 62 || since == 63);
    opened |= menu().m_state == CIngameMenu::kPause && g_game->is_paused();
    if (since < 130) return false;
    check(opened && menu().m_state == CIngameMenu::kPlay && !g_game->is_paused(), "START opens the pause menu, and closes it");
    return true;
}
template <size_t kRun>
bool runs(uint32_t since) {
    constexpr Run run = kRuns[kRun];
    static uint32_t began = 0, over = 0;
    static bool told = false, renamed = false;
    if (!since) {
        Blackboard empty;
        const_cast<CUsableComponent&>(seal()).player_is_reset(empty);
        put({10100, -5000, 0}, -1);
    }
    if (since == 90) {
        check(!seal().was_found() && menu().m_state == CIngameMenu::kPlay, std::string(run.name) + ": the seal isn't found, and she plays");
        script::call("Game.AddEntityToUpdateInCutscene", {kSeal}), script::call("Game.LaunchCutscene", {kTake});
        began = since;
    }
    if (!began) return false;
    const int now = int(since - began);
    press_start(now == run.first || now == run.first + 1 || (run.second >= 0 && (now == run.second || now == run.second + 1)));
    if (g_cutscenes.plays()) {
        told |= menu().m_tells_of_skip;
        if (now == run.first + 30 && run.second < 0) save("cutscene_seal_start_once");
        if (run.second < 0) {                        // it is there after half a second, stays for 2, and goes in another half
            const Placement& text = menu().m_skip_text.get()->m_own;
            const std::vector<TouchPart> over = g_one_view->parts({0, 0, 1920, 1080});
            const bool in_view = std::any_of(over.begin(), over.end(), [](const TouchPart& each) { return each.part.y == 90 && each.part.height == 60 && each.to.x == 330 && each.to.width == 1260 && each.to.y == 1080 - 270; });
            if (now == run.first + 30 || now == run.first + 90) check(in_view == (now == run.first + 30), in_view ? "it lies over the view" : "nor is it over the view");
            if (now == run.first + 30) check(menu().m_tells_of_skip && text.m_enabled && text.m_visible && text.m_color.a >= 1, "a text says that START skips it");
            if (now == run.first + 30) {
                auto& line = *const_cast<CLabel*>(menu().m_skip_text.get());
                const auto with = [&line](const char16_t* name) {
                    text::g_button_name = [name](uint64_t input) { return std::u16string(input == kInputStart ? name : u""); };
                    line.buttons_changed();
                };
                with(u"Return");
                renamed = true;
            }
            if (now == run.first + 32) check(renamed && menu().m_skip_text.get()->laid_out().find(u"Return") != std::u16string::npos, "it names the player's own button"), text::g_button_name = nullptr;
            if (now == run.first + 90) check(!menu().m_tells_of_skip && !text.m_enabled, "and is gone after 2 seconds and a half");
        }
        return false;
    }
    if (!over) {
        over = since;
        std::printf("  %s: over after %d steps\n", run.name, now);
        check(uint32_t(now) >= run.least && uint32_t(now) <= run.most, std::string(run.name) + ": it takes as long as it should");
        check(told == (kRun != 0), std::string(run.name) + ": what was seen before can be skipped, and nothing else");
    }
    if (since < over + 90) return false;
    const Left left = left_now();
    if (!whole) {
        whole = left;
        check(left.found && left.marked && left.marked_in_checkpoint && !left.dark && !left.fades && left.seen && left.hears && left.menu_state == CIngameMenu::kPlay, "all is as it should be after the whole scene");
        return true;
    }
    const std::string what = differs(left, *whole);
    std::printf("  at %s, camera %s\n", text(left.place).c_str(), text(left.seen_from).c_str());
    check(what.empty(), std::string(run.name) + ": all is as after the whole scene" + (what.empty() ? "" : ", but not" + what));
    return true;
}
const std::vector<Part> kSkips = {
    {"not seen before", 800, runs<0>}, {"once", 800, runs<1>}, {"early", 400, runs<2>}, {"and pause", 200, pauses}, {"in the middle", 600, runs<3>}, {"in the last frame", 800, runs<4>}, {"and pause again", 200, pauses},
};
bool skips = false;
const std::vector<Part>& parts() { return skips ? kSkips : kParts; }
void each_step() {}

}  // namespace

int main(int count, char** given) {
    skips = count > 1 && std::string(given[1]) == "skips";
    if (skips) return play("cutscene-skips", 4200, 28);
    return play("cutscenes-in-play", 1800, 21);
}

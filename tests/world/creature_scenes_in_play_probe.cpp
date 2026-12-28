// The game itself, without a window: the cutscenes of the first level in which creatures act with Samus. Each begins by the level's script and plays from its beginning to its end. While it plays each actor is seen when the scene's files say,
// and whom one stands for isn't; then the level's camera has her where the scene ends, and she can be moved. Where that is was worked out as in scene_ends_in_play_probe.cpp.
#include <map>

#include "used_in_play.h"

#include "game/camera/camera_component.h"
#include "game/math/matrix.h"
#include "game/menus/tutorial_window.h"
#include "game/text/button_signs.h"
#include "game/world/aim_component.h"
#include "game/world/cutscene.h"
#include "game/world/gun_component.h"
#include "game/world/player_change.h"
#include "game/world/spawn_point.h"
#include "platform/input/button_names.h"
#include "upgrades/one_view.h"

namespace { uint64_t now_ns = 0; }                   // one step after another, without a wait
extern "C" uint64_t msr_test_ticks() { return now_ns; }
extern "C" void msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

bool is_seen(const CEntity& one) { return static_cast<const CModelUpdaterComponent*>(one.way(Way::kModelUpdater))->m_visible; }
bool camera_plays() { const auto* const first = game_camera(game_entities())->first(); return !first || first->m_name == StringId("ANIMATED"); }
void press(int button, bool on) { SDL_SetJoystickVirtualButton(pad, button, on), SDL_UpdateJoysticks(); }

// Of one scene: how long its takes were, and in which steps of which take each actor was seen: "02 samus 0-97".
struct Watch {
    uint32_t began = 0, over = 0, take_began = 0, both_seen = 0, darkest = 0;
    std::string take;
    std::vector<uint32_t> frames;
    std::vector<std::string> seen;
    std::map<std::string, uint32_t> from;

    void leaves(const std::string& who, uint32_t now) {
        const auto at = from.find(who);
        if (at == from.end()) return;
        seen.push_back(take + " " + who + " " + std::to_string(at->second) + "-" + std::to_string(now));
        from.erase(at);
    }
    void take_ends(uint32_t since) {
        while (!from.empty()) leaves(from.begin()->first, since - take_began);
        frames.push_back(since - take_began);
    }
    void look(uint32_t since) {
        const std::string file = g_cutscenes.take().m_name.c_str(), number = file.substr(file.rfind('.') - 2, 2);
        if (number != take) {
            if (!take.empty()) take_ends(since);
            take = number, take_began = since;
        }
        const uint32_t now = since - take_began;
        for (const TakeActor& each : g_cutscenes.take().m_actors) {
            const std::string name = each.m_plays->m_entity->name.c_str(), who = name.substr(0, name.find('_'));
            const bool is = is_seen(*each.m_plays->m_entity);
            if (is && !from.contains(who)) from[who] = now;
            else if (!is) leaves(who, now);
            both_seen += is && each.m_stands_for.get() && is_seen(*each.m_stands_for.get());
        }
        const FadeRectangle& dark = *g_game->m_first_fade.m_rectangle;
        if (g_game->m_first_fade.m_is_out && !dark.m_is_fading) darkest = now;
    }
    bool is(const std::string& name, const std::vector<uint32_t>& frames_said, std::vector<std::string> seen_said) {
        std::sort(seen.begin(), seen.end()), std::sort(seen_said.begin(), seen_said.end());
        for (const std::string& each : seen) std::printf("  %s: take %s\n", name.c_str(), each.c_str());
        for (const uint32_t each : frames) std::printf("  %s: %u steps\n", name.c_str(), each);
        std::printf("  %s: %u with an actor and whom it stands for both seen; dark until %u; she does %s at %.1f %.1f\n", name.c_str(), both_seen, darkest, actions_of(who()).c_str(), double(at().x), double(at().y));
        return frames == frames_said && seen == seen_said && !both_seen;
    }
};

bool stands_at(float x, float y) {
    const Action* const does = animation_of(who())->action_in("FullBody");
    Matrix joint = scale_matrix(1, 1, 1);
    return does && animation_of(who())->joint_in(0, does, StringId("C01_Master_SKN"), &joint) && is_seen(who()) && std::fabs(joint.rows[0][3] - x) < 1 && joint.rows[1][3] > y - 1 && joint.rows[1][3] < y + 20;
}

bool larva(uint32_t since) {
    static Watch watch;
    static float from = 0;
    if (!since) put({-1200, -5630, 0});
    if (since < 60) return false;
    if (since == 60) check(script::call("CurrentScenario.LaunchIntroMetroidLarvaSurfacePresentation") && g_cutscenes.plays(), "the first larva: it begins");
    if (!watch.over && g_cutscenes.plays()) return watch.look(since), false;
    if (!watch.over) {
        watch.over = since, watch.take_ends(since);
        check(watch.is("the first larva", {775}, {"01 hornoad 0-775", "01 metroid 0-1", "01 metroid 310-775", "01 samus 0-775"}), "the first larva: it takes its 775 frames; the larva is hidden from its frame 1 to 310, its prey is there all the while, and so is she");
        check(watch.darkest > 660 && watch.darkest < 700, "the first larva: the picture is dark before she is seen again");
        check(stands_at(-1200.3f, -5689.5f), "the first larva: she stands where it ends");
        return false;
    }
    const uint32_t now = since - watch.over;
    if (now == 60) check(!camera_plays() && !g_drawer->m_in_cutscene && !g_game->m_first_fade.m_is_out, "the first larva: the level's camera has her again");
    press(SDL_GAMEPAD_BUTTON_EAST, now > 60 && now < 200 && now % 8 < 4);   // the messages after it
    if (now == 240) from = at().x;
    push(now > 240 ? 1 : 0, 0);
    if (now < 262) return false;
    return check(at().x - from > 100, "the first larva: and she can be moved: " + std::to_string(at().x - from)), true;
}

CEntity* made_by(const char* point) {
    const CEntity* const its = one_called(point);
    return its ? static_cast<const CSpawnPointComponent*>(its->part(StringId("SPAWNPOINT")))->m_last.get() : nullptr;
}

// She rolls into it as the ball, by the passage from the left. From there to its end the picture is never dark.
bool alpha(uint32_t since) {
    static Watch watch;
    static bool begun = false, was_dark = false, was_ball = false;
    if (!since) {
        const Vector3 trigger = one_called("TG_Intro_Alpha")->place.place();
        put({trigger.x - 130, trigger.y, 0});
        script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f}), ask_for_ball(*g_game, true, true);
    }
    was_dark |= g_game->m_first_fade.m_is_out;
    if (!begun) {
        push(1, 0);
        if (!g_cutscenes.plays()) return was_ball = game_entities().m_second_player.get() == &who(), false;
        push(0, 0), begun = true, watch.began = since;
        check(was_ball, "the first Alpha: it begins as she rolls in");
    }
    if (!watch.over && g_cutscenes.plays()) return watch.look(since), false;
    if (!watch.over) {
        watch.over = since, watch.take_ends(since);
        check(watch.is("the first Alpha", {175, 97, 225}, {"01 metroid 0-175", "01 samus 0-175", "02 samus 0-97", "03 alpha 0-225", "03 larvacocoon 0-165", "03 samus 0-225"}), "the first Alpha: its three takes are 175, 97 and 225 frames; the larva is seen in the first, what is around it and the Alpha in the third, and she in all");
        check(stands_at(-3281.9f, -10191.5f), "the first Alpha: she stands where it ends, and is no ball");
        CEntity* const its = made_by("SP_Alpha_001");
        check(its && is_seen(*its) && std::fabs(its->place.place().x + 2703) < 60, "the first Alpha: and so is the creature");
        return false;
    }
    if (since - watch.over < 45) return false;
    return check(!camera_plays() && !g_drawer->m_in_cutscene && !was_dark, "the first Alpha: the level's camera has her again, and the picture was never dark"), true;
}

void strike_key(bool down) {
    static bool was = false;
    if (std::exchange(was, down) == down) return;
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = SDL_SCANCODE_I, event.key.down = down;
    SDL_PushEvent(&event);
}

// The lesson about the melee counter. Its second take, of 108 frames, begins again and again until the player strikes: first by the gamepad, late, and after another button that does nothing; then by the keyboard.
template <bool kOnKeyboard> bool lesson(uint32_t since) {
    static const std::string name = std::string("the lesson, by ") + (kOnKeyboard ? "the keyboard" : "the gamepad");
    constexpr uint32_t kStrikesAt = kOnKeyboard ? 40 : 150;
    static Watch watch;
    static bool named = false, over_scene = false;
    if (!since) put({1420, 1247, 0}), script::call("CurrentScenario.OnEndMeleeReminderTutoTrigger");   // what the first lesson has yet to say
    if (since < 60) return false;
    if (since == 60) check(script::call("CurrentScenario.LaunchMeleeTutoCutscene") && g_cutscenes.plays(), name + ": it begins");
    if (!watch.over && g_cutscenes.plays()) {
        watch.look(since);
        const uint32_t now = since - watch.take_began;
        const auto is_down = [&](uint32_t at) { return watch.take == "02" && now >= at && now < at + 4; };
        if (kOnKeyboard) strike_key(is_down(kStrikesAt));
        else press(SDL_GAMEPAD_BUTTON_EAST, is_down(40)), press(SDL_GAMEPAD_BUTTON_NORTH, is_down(kStrikesAt));
        const TutorialWindow& window = menu().m_tutorial;
        if (watch.take == "02" && now == 30) {
            const std::u16string text = window.m_text.get()->laid_out();
            named = window.m_message == TutorialMessage::kMelee && window.m_window.get()->m_own.m_enabled && window.m_window.get()->m_own.m_color.a == 1 && text.find(text::g_button_name(kInputX)) != text.npos;
        }
        over_scene |= since > 61 && g_one_view && g_one_view->shown() == OneView::Shown::kHud;
        return false;
    }
    if (!watch.over) {
        const std::string waited = std::to_string(kStrikesAt + 2);
        watch.over = since, watch.take_ends(since);
        check(watch.is(name, {178, kStrikesAt + 2, 5}, {"01 gullugg 0-178", "01 samus 0-178", "02 gullugg 0-" + waited, "02 samus 0-" + waited, "03 gullugg 0-5", "03 samus 0-5"}), name + ": it goes on at the blow and at nothing else, and both actors are seen all the while");
        check(named && !over_scene, name + ": the message names the player's button for a blow, and the HUD doesn't lie over the scene");
        check(stands_at(1568.8f, 1187), name + ": she stands where it ends");
        const auto* const aim = static_cast<const CAimComponent*>(who().way(Way::kAim));
        check(aim->m_locked_on.get() == made_by("Gullugg_002") && static_cast<const CGunComponent*>(who().way(Way::kGun))->m_charge_given, name + ": she aims at the creature with a full charge");
        return false;
    }
    if (since - watch.over < 60) return false;
    return check(!camera_plays() && menu().m_tutorial.m_message != TutorialMessage::kMelee, name + ": the level's camera has her again, and the message is gone"), true;
}

const std::vector<Part> kParts = {{"larva", 1300, larva}, {"alpha", 800, alpha}, {"by the gamepad", 600, lesson<false>}, {"by the keyboard", 500, lesson<true>}};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main(int count, char** arguments) {
    Strings strings;
    if (count < 2 || !strings.load(arguments[1])) return std::fprintf(stderr, "the table of texts can't be read\n"), 1;
    text::g_button_name = [&strings](uint64_t button) {
        const std::string name = button_name(button, ControlSettings{}, nullptr, strings);
        return std::u16string(name.begin(), name.end());
    };
    const int failed = play("creature-scenes-in-play", 3800, 1 + 6 + 5 + 2 * 6);
    text::g_button_name = {};
    return failed;
}

// The game itself, without a window, in the first level: Samus strikes when its button is pressed, standing, running and in a jump, and not again before the original lets her. Then her gun's
// charge, held by the button and given at once as a good blow gives it. At last she strikes at a hornoad,
// which is only pushed; then against its jump: so late that the jump hits her in the blow, too early, and in time, which throws it back and gives her the charge that kills it. Meanwhile the
// camera is near, and what shakes it is looked at, at last by a hard hit. With "dies" or "leaves" that is cut short, by her end or by another level.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "app/run_game.h"
#include "check.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/combat/hit.h"
#include "game/combat/shots.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/math/directions.h"
#include "game/menus/ingame_menu.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/character_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 2600;
constexpr int kAcross = gfx::SettingsRenderer::kAcross, kLength = gfx::SettingsRenderer::kTopLength;
const char* const pictures = std::getenv("MSR_PICTURES");
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

struct Told {
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({settings, draw}); }
} keeper;

// The level alone.
void save(const std::string& name) {
    if (!pictures) return;
    keeper.told.clear();
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    g_frame_drawing->m_scene->m_passes[kPassWorld]->draw();
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(kAcross, kLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0.2f, 0.25f, 0.35f, 1}, 1});
        for (Told one : keeper.told) {
            one.settings.changed = ~0u;
            renderer.draw(one.settings, one.draw);
        }
    }
    gfx::Image out;
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
}

std::string actions_of(const CEntity& of) {
    std::string all;
    if (const auto* const its = dynamic_cast<const CAnimationComponent*>(of.way(Way::kAnimation)); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

// What a player's button does: pressed, held, released.
void press(CEntity& samus, uint64_t key, uint32_t since, uint32_t last = 2) {
    if (auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput)); input && since <= last)
        input->m_listener.take({key, since == 0 ? InputEvent::kPressed : since == last ? InputEvent::kReleased : InputEvent::kHeld, 0.0f, 1.0f});
}

enum class Leg { kStands, kRuns, kJumps, kCharges, kHits, kKeepsOff, kTooEarly, kThrowsBack, kIsHurt, kDone } leg = Leg::kStands;
uint32_t began = kPut;

void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }

// The button again and again: how long one blow keeps her from the next.
void stands(uint32_t frame, CEntity& samus, const CAbilityComponent& melee) {
    static std::vector<float> blows;
    const uint32_t step = frame - began;
    constexpr uint32_t kFirst = 20, kEvery = 4;
    if (step < kFirst) return;
    press(samus, kInputX, (step - kFirst) % kEvery);
    if (step == kFirst + 1) check(plays_action(samus, "melee") && melee.m_begun && melee.m_blow == 1, "standing she strikes when the button is pressed"), save("stands");
    if (step == kFirst + 8) save("stands_8");
    if (melee.m_struck_at > 0 && (blows.empty() || melee.m_struck_at != blows.back())) blows.push_back(melee.m_struck_at), std::printf("  %u: a blow at %.3f, \"%s\"\n", frame, double(blows.back()), actions_of(samus).c_str());
    if (blows.size() < 3 && step < 300) return;
    const float least = CTunableAbilityComponent::s_tunable.min_time_between_melee;
    bool apart = blows.size() == 3;
    for (size_t i = 1; i < blows.size(); ++i) apart = apart && blows[i] - blows[i - 1] >= least - 0.001f && blows[i] - blows[i - 1] < least + 0.3f;
    check(apart, "and with the button pressed again and again only once the original's time between blows is over");
    next(frame);
}

void runs(uint32_t frame, CEntity& samus, const CAbilityComponent& melee) {
    static float from = 0;
    const uint32_t step = frame - began;
    constexpr uint32_t kStrikes = 90;
    if (step >= 60 && step < kStrikes + 4)
        for (const uint64_t key : {kInputStickX, kInputStickXFull}) dynamic_cast<CInputComponent*>(samus.way(Way::kInput))->m_listener.take({key, InputEvent::kHeld, 0.0f, 1.0f});
    if (step == kStrikes - 1) from = samus.place.place().x, std::printf("  before: \"%s\"\n", actions_of(samus).c_str());
    if (step >= kStrikes) press(samus, kInputX, step - kStrikes);
    if (step == kStrikes + 1) check(plays_action(samus, "melee") && melee.m_begun, "running she strikes too"), save("runs"), std::printf("  \"%s\", %.1f on\n", actions_of(samus).c_str(), double(samus.place.place().x - from));
    if (step > kStrikes + 1 && !melee.m_begun) std::printf("  over after %u steps, %.1f on, \"%s\"\n", step - kStrikes, double(samus.place.place().x - from), actions_of(samus).c_str()), check(melee.m_blow == 0, "and the blow ends with its action"), next(frame);
}

void jumps(uint32_t frame, CEntity& samus, const CAbilityComponent& melee) {
    const uint32_t step = frame - began;
    constexpr uint32_t kJumps = 60, kStrikes = kJumps + 12;
    if (step >= kJumps) press(samus, kInputB, step - kJumps, 14);
    if (step >= kStrikes) press(samus, kInputX, step - kStrikes);
    if (step == kStrikes - 1) std::printf("  before: \"%s\"\n", actions_of(samus).c_str());
    if (step == kStrikes + 1) check(plays_action(samus, "meleefall") && melee.m_begun, "and in a jump, with the action of the air"), save("jumps"), std::printf("  \"%s\"\n", actions_of(samus).c_str());
    if (step > kStrikes + 40) next(frame);
}

int flying(bool charged) {
    return int(std::ranges::count_if(g_shots.m_shots, [charged](const Shot& each) { return each.m_flies && ((each.m_bits & Shot::kCharged) != 0) == charged; }));
}

// With the Charge Beam the button is held for two seconds and let go; then a charge that nobody holds is fired by the button.
void charges(uint32_t frame, CEntity& samus) {
    const uint32_t step = frame - began;
    auto& gun = *static_cast<CGunComponent*>(samus.way(Way::kGun));
    constexpr uint32_t kHolds = 60, kLetsGo = kHolds + 60, kGiven = kLetsGo + 60, kFires = kGiven + 60;
    if (step == 0) static_cast<CInventoryComponent*>(samus.way(Way::kInventory))->set(StringId("ITEM_WEAPON_CHARGE_BEAM"), 1);
    if (step >= kHolds) press(samus, kInputY, step - kHolds, kLetsGo - kHolds);
    if (step >= kFires) press(samus, kInputY, step - kFires);
    if (step == kLetsGo - 1) check(gun.mC8 && gun.m_charge == gun.m_charge_full_at, "with the Charge Beam and the button held her gun is charged");
    static int charged = 0;
    if (step > kLetsGo && step < kLetsGo + 6) charged = std::max(charged, flying(true));
    if (step == kLetsGo + 6) check(charged == 1 && !gun.mC8 && gun.m_charge == 0, "let go it fires one charged shot, and the charge is over"), charged = 0;
    if (step == kGiven) check(gun.fill_charge(), "a charge is given her");
    if (step == kFires - 1) check(gun.mC8 && gun.m_charge_stays, "which stays without the button");
    if (step >= kFires && step < kFires + 6) charged = std::max(charged, flying(true));
    if (step == kFires + 6) check(charged == 1 && !gun.mC8 && !gun.m_charge_stays, "until it is fired"), next(frame);
}

// Whom the point of this name in the level made.
CEntity* made_by(const char* point) {
    const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario);
    if (!level) return nullptr;
    for (const EntityHandle& each : level->m_actors)
        if (const auto* const group = each.get() ? dynamic_cast<const CSpawnGroupComponent*>(each.get()->part(StringId("SPAWNGROUP"))) : nullptr)
            for (const CSpawnPointComponent* const one : group->m_points)
                if (one->entity->name == StringId(point)) return one->m_last.get();
    return nullptr;
}

void print_new_actions(uint32_t step, const CEntity& samus, const CEntity& it) {
    static std::string last;
    const std::string now = actions_of(it) + "\" and hers \"" + actions_of(samus);
    if (now != last) std::printf("  %u: its \"%s\", %.1f from her\n", step, now.c_str(), double(it.place.place().x - samus.place.place().x));
    last = now;
}

// One blow too far from it, then one beside it. It is awake only once it was in the picture.
void hits(uint32_t frame, CEntity& samus, const CAbilityComponent& melee) {
    const uint32_t step = frame - began;
    constexpr uint32_t kGoes = 32, kFar = kGoes + 6, kNear = kFar + 60, kEnds = kNear + 14;
    static float to = 0, from = 0;
    if (step == 0) return samus.put_at(ground_under(samus, {-750, 2100, 0}));
    CEntity* const it = step >= kGoes ? made_by("Hornoad_003") : nullptr;
    if (step >= kGoes && !it) return check(false, "there is a hornoad"), next(frame);
    if (step == kGoes || step == kNear) to = step == kGoes ? 420 : 110, samus.put_at(ground_under(samus, {it->place.place().x - to, 2100, 0})), samus.place.take_angles({0, 1.5707964f, 0});
    if (step >= kFar) press(samus, kInputX, step - (step >= kNear ? kNear : kFar));
    if (step == kFar + 14) check(melee.m_struck_at > 0 && melee.m_struck.empty(), "a blow far from a hornoad strikes nobody");
    static bool seen = false;
    if (step > kNear && !seen && !melee.m_struck.empty()) {
        seen = true;
        const auto* const gun = static_cast<const CGunComponent*>(samus.way(Way::kGun));
        std::printf("  struck %u steps after the button, \"%s\" against \"%s\"\n", step - kNear, actions_of(samus).c_str(), actions_of(*it).c_str());
        const bool in_time = action_has(*it, "Allow Crazy");
        check(melee.m_struck.size() == 1 && melee.m_struck[0] == it, "one beside it strikes it, once"), save("hits");
        check(!in_time && melee.m_struck_at != CAbilityComponent::kAgainAtOnce && !gun->mC8, "and out of time it gives her no charge");
        from = it->place.place().x;
    }
    if (step > kNear && step < kEnds + 30) print_new_actions(step - kNear, samus, *it);
    if (step == kNear + 8) save("pushed");
    if (step < kEnds + 30) return;
    if (!seen) check(false, "one beside it strikes it");
    std::printf("  pushed %.1f, life %.0f of %.0f\n", double(it->place.place().x - from), double(life_of(*it)->m_life), double(life_of(*it)->m_most));
    check(it->place.place().x - from > 100 && !action_has(*it, "Crazy") && life_of(*it)->m_life == life_of(*it)->m_most, "but it only pushes it away");
    next(frame);
}

// She stands where it jumps at her, as long as it looks there and walks. Whether she has by now.
bool waits_for_it(CEntity& samus, CEntity& it) {
    static uint32_t put_in = 0;
    if (life_of(samus)->m_not_hurt_for > 0 || it.place.angles().y > -1.5f || action_has(it, "Crazy") || !(plays_action(it, "walk") || plays_action(it, "relax"))) return put_in == began;
    if (std::abs(it.place.place().x - samus.place.place().x - 376) > 30) samus.put_at(ground_under(samus, {it.place.place().x - 376, 2100, 0})), samus.place.take_angles({0, 1.5707964f, 0});
    return put_in = began, true;
}

// The button is pressed when it is so near in its jump. The steps since then, the first is 1; before it 0.
uint32_t strikes_at(uint32_t step, float near, CEntity& samus, CEntity& it) {
    static uint32_t last = 0, pressed = 0;
    if (last != began) last = began, pressed = 0;
    if (!waits_for_it(samus, it)) return 0;
    if (!pressed && action_has(it, "Allow Crazy") && std::abs(it.place.place().x - samus.place.place().x) < near) pressed = step;
    if (!pressed) return 0;
    press(samus, kInputX, step - pressed);
    return step - pressed + 1;
}

// Its jump hits her in the middle of the blow, or after one that began too soon.
void meets_jump(uint32_t frame, CEntity& samus, const CAbilityComponent& melee, bool in_time) {
    const uint32_t step = frame - began;
    CEntity* const it = made_by("Hornoad_003");
    if (!it || step > 700) return check(false, "the hornoad jumps at her"), next(frame);
    static float life = 0;
    print_new_actions(step, samus, *it);
    if (!in_time && (step == 40 || step == 150)) {   // from the blow before this one
        const bool shows = static_cast<CFXComponent*>(it->way(Way::kFX))->effect(StringId("crazy"));
        check(shows == (step == 40) && shows == plays_action(*it, "crazy"), step == 40 ? "it is stunned from the blow before, and that is seen around it" : "which goes with that action");
    }
    const uint32_t since = strikes_at(step, in_time ? 155 : 999, samus, *it);
    if (since == 1) life = life_of(samus)->m_life;
    if (since == 7 && in_time) save("kept_off");
    if (since < 30) return;
    const bool hurt = life_of(samus)->m_life < life, thrown = melee.m_struck_at == CAbilityComponent::kAgainAtOnce;
    std::printf("  %.0f of %.0f left\n", double(life_of(samus)->m_life), double(life));
    if (in_time) check(!hurt && thrown && melee.m_struck.empty(), "a jump that hits her in the blow doesn't hurt her, and is thrown back");
    else check(hurt && !thrown, "a blow too early strikes nobody, and the jump hurts her");
    next(frame);
}

// Where the camera is from her, and who has it.
struct Eye {
    std::string whose;
    Vector3 from_her;
};
Eye eye_on(const CEntity& samus) {
    const CCameraComponent* const camera = game_camera(game_entities());
    if (!camera || !camera->first()) return {"nobody", {0, 0, 0}};
    const Vector3 eye = camera->position(), her = samus.place.place();
    return {camera->first()->m_name.c_str(), {eye.x - her.x, eye.y - her.y, eye.z}};
}
bool near(const Vector3& a, const Vector3& b, float most) { return std::abs(a.x - b.x) < most && std::abs(a.y - b.y) < most && std::abs(a.z - b.z) < most; }
void print(const char* when, const Eye& eye) { std::printf("  %s %s has the camera, %.1f %.1f %.1f from her, time goes at %.3f\n", when, eye.whose.c_str(), double(eye.from_her.x), double(eye.from_her.y), double(eye.from_her.z), double(g_game->m_speed)); }

// After her end the pause menu asks whether to go on: A says so.
PcInput* keys = nullptr;
void goes_on(uint32_t frame) {
    const auto& menu = *static_cast<const CIngameMenu*>(static_cast<const IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get());
    static bool was = false;
    const bool down = menu.m_state == CIngameMenu::kAfterDeath && !menu.m_is_changing && frame % 16 < 4;
    if (down == std::exchange(was, down)) return;
    SDL_Event event{};
    event.key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = SDL_GetScancodeFromName(ControlSettings{}.keys[kA][0].c_str()), event.key.down = down;
    keys->handle_event(event);
}

// While the camera is near after a blow, what ends that: she dies, or another level comes. Whether it has.
enum class Cut { kNothing, kDies, kLeaves } cut = Cut::kNothing;
bool cut_short(uint32_t frame, uint32_t since, CEntity& samus, const Eye& before) {
    static bool dead = false;
    static uint32_t back = 0;
    const Eye eye = eye_on(samus);
    if (since == 5) {
        print("just before,", eye);
        check(eye.whose == "MELEE" && g_game->m_speed < 0.5f, "the camera is near and time is slow");
        if (cut == Cut::kDies) life_of(samus)->die(true, false);
        else g_game->ask_for_scenario(String("c10_samus"), String("s010_area1"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    }
    if (since > 5 && !dead && (dead = cut == Cut::kDies && eye.whose == "death")) print("as she dies", eye), check(g_game->m_speed == 1, "her end takes the camera, and time goes on");
    const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario);
    if (dead) goes_on(frame);
    if (since > 30 && !back && eye.whose == "METROID" && level && samus.group == level) back = since;
    if (!back && since < 900) return true;
    if (back && since < back + 90) return true;
    print("later", eye);
    check(eye.whose == "METROID" && g_game->m_speed == 1 && g_game->m_ai_is_on, "and later the camera follows her again, at the game's own speed");
    check(std::abs(eye.from_her.z - before.from_her.z) < 5, "as far away as before");
    next(frame);
    return true;
}

// Its jump is met by a blow, and what is thrown back is shot at.
void throws_back(uint32_t frame, CEntity& samus, const CAbilityComponent& melee) {
    const uint32_t step = frame - began;
    static uint32_t strikes = 0, struck = 0, dies = 0, over = 0;
    static float from = 0, nearest = 1e9f, slowest = 1;
    static Eye before;
    if (step == 0 && cut == Cut::kDies) script::call("Game.SaveGame", {"checkpoint", "AProbe", "StartPoint0", false});   // where she comes back
    if (struck && cut != Cut::kNothing) return cut_short(frame, step - struck, samus, before), void();
    CEntity* const it = made_by("Hornoad_003");
    const bool dead = !it || life_of(*it)->m_life <= 0;
    if (it) print_new_actions(step, samus, *it);
    if (const uint32_t since = !struck && it ? strikes_at(step, 200, samus, *it) : 0; since == 1) strikes = step, save("jump"), before = eye_on(samus), print("before,", before);
    const auto* const gun = static_cast<const CGunComponent*>(samus.way(Way::kGun));
    if (strikes && step > strikes + 1 && !struck && it && !melee.m_struck.empty()) {
        struck = step, from = it->place.place().x;
        std::printf("  struck %u steps after the button, \"%s\" against \"%s\"\n", step - strikes, actions_of(samus).c_str(), actions_of(*it).c_str());
        check(melee.m_struck_at == CAbilityComponent::kAgainAtOnce && gun->mC8 && gun->m_charge_stays, "a blow against its jump is in time and fills her charge"), save("in_time");
    }
    if (struck && step == struck + 4) save("thrown");
    const Eye eye = eye_on(samus);
    if (struck && eye.whose == "MELEE" && eye.from_her.z < nearest - 0.01f) nearest = eye.from_her.z;
    if (struck) slowest = std::min(slowest, g_game->m_speed);
    if (struck && step == struck + 1) check(eye.whose == "MELEE", "the camera draws near for it");
    if (struck && step == struck + 16) print("near,", eye), check(std::abs(eye.from_her.z - 1400) < 0.5f && slowest < 0.02f && g_game->m_speed == 1, "as near as the hornoad's file says, and time nearly stood still"), save("near");
    if (struck && !over && eye.whose == "METROID") over = step, print("over,", eye);
    static uint32_t locked = 0;
    const auto* const aim = static_cast<const CAimComponent*>(samus.way(Way::kAim));
    if (struck && it && !locked && aim->m_state == AimState::kLocked) {
        locked = step;
        std::printf("  locked on it %u steps after the blow, at %.2f, \"%s\"\n", step - struck, double(aim->m_free_angle), actions_of(samus).c_str());
        check(aim->m_locked_on.get() == it, "without L she aims at what she threw back"), save("locked");
    }
    if (struck && step == struck + 10) {
        std::printf("  thrown %.1f\n", double(it ? it->place.place().x - from : 0));
        check(it && it->place.place().x - from > 100 && action_has(*it, "Crazy"), "and throws it back");
    }
    if (struck && step >= struck + 12) press(samus, kInputY, step - struck - 12);
    if (struck && !dies && dead) dies = step, check(step > struck + 12, "the charged shot kills it"), save("dies"), std::printf("  dead %u steps after the blow\n", step - struck);
    if (step < 900 && !(dies && over && step > over + 150)) return;
    print("after,", eye), save("after");
    check(over && dies && over > dies && near(eye.from_her, before.from_her, 5), "the camera goes back to where it was from her");
    check(locked && locked < dies, "she aims at it before it dies");
    if (!dies) check(false, "the charged shot kills it");
    next(frame);
}

// What shakes the picture, from its start to its end. Meanwhile the picture is seen from elsewhere than where the camera follows her, before and after from there.
struct Shaken {
    std::string by;
    uint32_t steps = 0;
    float most = 0, most_turned = 0;
};
std::vector<Shaken> shaken;
bool still_is_there = true;
void look_at_shakes(uint32_t frame) {
    const CCameraComponent* const camera = game_camera(game_entities());
    if (!camera || !camera->first() || !camera->m_camera) return;
    static std::string last;
    std::string now;
    for (const CCameraFX* const each : camera->m_shakes) now += (now.empty() ? "" : " ") + std::string(each->id.c_str());
    const Vector3 its = camera->position(), drawn = camera->m_camera->m_object.m_view->m_eye;
    const Vector3 way = one_long(camera->direction()), ahead = one_long(camera->m_camera->m_object.m_view->m_ahead);
    const auto apart = [](const Vector3& a, const Vector3& b) { return std::max({std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.z - b.z)}); };
    const float off = apart(drawn, its), turned = apart(ahead, way);
    if (now != last && !now.empty()) shaken.push_back({now}), std::printf("  %u: \"%s\" shakes the camera\n", frame, now.c_str());
    if (now.empty() && last.empty()) still_is_there = still_is_there && off < 0.002f && turned < 0.00001f;   // roundings
    if (!now.empty()) ++shaken.back().steps, shaken.back().most = std::max(shaken.back().most, off), shaken.back().most_turned = std::max(shaken.back().most_turned, turned);
    if (now.empty() && !last.empty()) std::printf("  %u: still again after %u steps, %.2f off and %.4f turned at most\n", frame, shaken.back().steps, double(shaken.back().most), double(shaken.back().most_turned));
    last = now;
}

// A hard hit out of nowhere.
void is_hurt(uint32_t frame, CEntity& samus) {
    const uint32_t step = frame - began;
    if (cut != Cut::kNothing) return leg = Leg::kDone, void();
    if (step == 30) {
        const auto by = [](const char* name) {
            const auto one = std::ranges::find_if(shaken, [name](const Shaken& each) { return each.by == name; });
            return one != shaken.end() && one->steps > 5 && one->steps < 30 && one->most > 1;
        };
        check(by("MELEE") && by("MELEE_COUNTER"), "the blow in time shakes the picture, and so does the shot after it, each for a moment");
        shaken.clear();
        Hit hit;
        hit.m_damage = 5, hit.m_whatever = hit.m_always_reacts = true, hit.m_strength = 2;
        life_of(samus)->hit(hit);
    }
    if (step < 100) return;
    check(shaken.size() == 1 && shaken[0].by == "DAMAGE_STRENGTH_HARD" && shaken[0].steps > 5 && shaken[0].steps < 60 && shaken[0].most_turned > 0.001f, "a hard hit shakes it too, by turning it");
    check(still_is_there, "and when nothing shakes it the picture is seen from where the camera follows her");
    leg = Leg::kDone;
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (frame == kPut) g_renderer = &keeper, start_action(*samus, "relax", kOnlyAfter);   // at this start the level's script has her wait as one who uses the ship: so she can't jump, fire or strike
    look_at_shakes(frame);
    const auto* const melee = dynamic_cast<const CAbilityComponent*>(samus->part(StringId("ABILITY")));
    if (!melee) return check(false, "she has the part"), leg = Leg::kDone, void();
    if (leg == Leg::kStands) stands(frame, *samus, *melee);
    else if (leg == Leg::kRuns) runs(frame, *samus, *melee);
    else if (leg == Leg::kJumps) jumps(frame, *samus, *melee);
    else if (leg == Leg::kCharges) charges(frame, *samus);
    else if (leg == Leg::kHits) hits(frame, *samus, *melee);
    else if (leg == Leg::kKeepsOff || leg == Leg::kTooEarly) meets_jump(frame, *samus, *melee, leg == Leg::kKeepsOff);
    else if (leg == Leg::kThrowsBack) throws_back(frame, *samus, *melee);
    else if (leg == Leg::kIsHurt) is_hurt(frame, *samus);
    keeper.told.clear();
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput& input) { keys = &input, at_step(frame); }

int main(int argc, char** argv) {
    const std::string how = argc > 1 ? argv[1] : "";
    if (how == "dies") cut = Cut::kDies;
    if (how == "leaves") cut = Cut::kLeaves;
    const int all = cut == Cut::kNothing ? 30 : cut == Cut::kDies ? 24 : 23;
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-melee-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(kSteps, input, *files, nullptr, &looks);
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != all || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == all && !wrong ? 0 : 1;
}

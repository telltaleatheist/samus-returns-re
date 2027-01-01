// The game itself, without a window: the first level's script shows Samus the seal, as when she comes there without DNA. The camera goes from her to the seal and past it, and back to her; meanwhile she can't act. The same with
// the file for one who has DNA, during which it is the scanner's part that holds her. Then she gives the seal a DNA, which is put in her inventory here, and the camera goes around her.
#include "alpha_in_play.h"

#include "game/camera/animated_camera.h"
#include "game/base/memory_stream.h"
#include "game/graphics/camera_animation.h"
#include "game/world/dna_seal.h"
#include "game/world/inventory_component.h"
#include "game/world/sound_there.h"

namespace {

constexpr const char* kSeal = "LE_ChozoUnlockAreaDNA";

const CAnimatedCameraCtrl* around(const CEntity* whom) {
    const CCameraComponent* const camera = game_camera(game_entities());
    const auto* const its = camera ? dynamic_cast<const CAnimatedCameraCtrl*>(camera->first()) : nullptr;
    return its && its->m_around.get() == whom ? its : nullptr;
}
float away(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }
// How far beside what the camera looks at a place is.
float beside(const CameraStand& camera, const Vector3& at) {
    const Vector3& way = camera.direction;
    const Vector3 to{at.x - camera.position.x, at.y - camera.position.y, at.z - camera.position.z};
    const float ahead = to.x * way.x + to.y * way.y + to.z * way.z;
    return ahead > 0 ? away(to, {way.x * ahead, way.y * ahead, way.z * ahead}) / ahead : 100;
}

struct {
    uint32_t steps = 0, held = 0, in_view = 0, heard_there = 0;
    float nearest = 1e9f, first_jump = 0;
    Vector3 last{0, 0, 0}, ear{0, 0, 0};             // the ear before
} seen;

// From when that function of the script is called until the camera is hers again.
bool shows_seal(uint32_t since, const char* function, const std::string& when, bool is_held) {
    CEntity& her = *game_entities().m_player.get();
    const CEntity& seal = *thing(kSeal);
    if (since == 0) her.put_at(ground_under(her, {seal.place.place().x - 350, seal.place.place().y + 100, her.place.place().z}));
    if (since < 60) return false;
    const CameraStand& stand = game_camera(game_entities())->first()->m_now;
    if (since == 60) {
        seen = {};
        check(!around(&seal) && script::call(function), when + ": the script's function is called");
        check(around(&seal), when + ": the camera is played around the seal");
        seen.last = stand.position, seen.ear = g_ear;
        return false;
    }
    const CAnimatedCameraCtrl* const its = around(&seal);
    if (its) {
        const Vector3 at = seal.place.place();
        ++seen.steps, seen.heard_there += away(g_ear, stand.position) == 0;
        seen.held += dynamic_cast<const CInputComponent*>(her.way(Way::kInput))->is_input_ignored();
        seen.first_jump = std::max(seen.first_jump, away(stand.position, seen.last));
        seen.last = stand.position;
        seen.in_view += beside(stand, at) < 0.6f;
        if (its->m_since > its->m_enter_time && its->m_file_time < its->m_animation->m_seconds - its->m_exit_time) seen.nearest = std::min(seen.nearest, away(stand.position, at));
        if (seen.steps == 60)
            std::printf("  camera %u of the file, turned by %.2f, from %.0f %.0f %.0f beside the seal, for %.1f s\n", its->m_which, double(its->m_turn.y), double(its->m_ground.x - at.x), double(its->m_ground.y - at.y),
                        double(its->m_ground.z - at.z), double(its->m_animation->m_seconds));
        if (seen.steps % 30 == 0) save(when + "_" + std::to_string(seen.steps));
        return false;
    }
    if (since < 90) return false;
    std::printf("  %u steps, she is held in %u, the seal is in view in %u, as near as %.0f, %.0f in one step at most\n", seen.steps, seen.held, seen.in_view, double(seen.nearest), double(seen.first_jump));
    check(is_held ? seen.held * 10 > seen.steps * 9 : !seen.held, when + (is_held ? ": meanwhile she can't act" : ": the script itself doesn't hold her"));
    std::printf("  heard from the camera in %u steps; the ear was at %.1f %.1f %.1f and is at %.1f %.1f %.1f\n", seen.heard_there, double(seen.ear.x), double(seen.ear.y), double(seen.ear.z), double(g_ear.x), double(g_ear.y),
                double(g_ear.z));
    check(seen.heard_there == seen.steps, when + ": meanwhile the level is heard from where the file has the camera");
    const Vector3 from = stand.position, to = her.place.place();
    const float part = g_game->m_ear_distance;
    check(away(g_ear, {from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part, from.z + (to.z - from.z) * part}) < 1, when + ": then the ear is between the camera and her again");
    if (is_held) check(away(g_ear, seen.ear) < 1, when + ": where it was before");   // the other time the camera itself is elsewhere
    check(seen.steps > 180 && seen.nearest < 1500 && seen.in_view * 2 > seen.steps, when + ": it is near the seal and looks at it");
    check(!dynamic_cast<const CInputComponent*>(her.way(Way::kInput))->is_input_ignored(), when + ": then she can act again");
    return true;
}

// She stands on its platform, and gives it one.
bool gives(uint32_t since) {
    static uint32_t steps = 0, other = 0;
    static float farthest = 0, push = 0, most_changed = 0;
    CEntity& her = *game_entities().m_player.get();
    auto* const its = dynamic_cast<CMetroidDNAUsableComponent*>(thing(kSeal)->part(StringId("USABLE")));
    const Vector3 to = thing("LE_Platform_ChozoUnlockAreaDNA")->place.place();
    if (since == 0) {
        check(approach_seal(kSeal, 1), "the seal is found");
        MemoryStream none;
        its->explained(none);
        static_cast<CInventoryComponent*>(her.way(Way::kInventory))->set(StringId("ITEM_ADN"), 1);
    }
    if (since == 90) her.put_at({to.x, to.y + 300, her.place.place().z});
    if (const CAnimatedCameraCtrl* const file = around(&her)) {
        const CameraStand& stand = file->m_now;
        const Vector3 at = her.place.place();
        ++steps, other += beside(stand, at) > 0.8f;
        farthest = std::max(farthest, away(stand.position, at));
        if (steps > 1) most_changed = std::max(most_changed, std::fabs(file->m_push.y - push));
        push = file->m_push.y;
        if (steps == 5) std::printf("  camera %u of the file, turned by %.2f, for %.1f s\n", file->m_which, double(file->m_turn.y), double(file->m_animation->m_seconds));
        if (steps % 30 == 0) save("gives_" + std::to_string(steps));
        return false;
    }
    if (!steps || its->state() != CUsableComponent::kIdle) return false;
    std::printf("  %u steps, she is out of view in %u, at most %.0f away; what keeps it in the region changes by %.1f in one step at most\n", steps, other, double(farthest), double(most_changed));
    check(its->m_has_all && steps > 60, "as the seal has what it wants the camera goes around Samus");
    check(farthest < 2500 && other * 4 < steps, "it stays near her and looks at her");
    check(most_changed > 1 && most_changed < 40, "at the region's edge it doesn't jump");
    return true;
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static uint32_t began = kPut, now = 0;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == 3) return;
    constexpr const char* kFunctions[][2] = {{"FirstTimeDNAStatueHint.OnEnterWithoutDNA", "without"}, {"FirstTimeDNAStatueHint.OnEnterWithDNA", "with"}};
    if (now == 2 ? gives(frame - began) : shows_seal(frame - began, kFunctions[now][0], kFunctions[now][1], now == 0)) ++now, began = frame + 1;
}

}  // namespace

int main() { return play(2200, 20); }

// The game itself, without a window: the cutscene of the first level's seal plays from its beginning to its end. An actor stands for Samus, who isn't seen meanwhile; a file moves the camera, at once, and at the end it eases back; the
// level stands still, but for the seal; in its 308th frame the actor finds the seal. Afterwards Samus stands where the actor ended, turned as it was, and can be moved. With takes switched off the same one is passed over.
// Its pictures: cutscene_seal_before, cutscene_seal_60, _150, _250, _350, _450, _500 and _after.
#include "used_in_play.h"

#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/math/matrix.h"
#include "game/world/cutscene.h"
#include "game/world/sound_there.h"
#include "game/world/usable_component.h"

namespace {

constexpr const char *kTake = "cutscenes/introdnastatue/takes/01/introdnastatue01.bmscu", *kSeal = "LE_ChozoUnlockAreaDNA";
const CUsableComponent& seal() { return *dynamic_cast<const CUsableComponent*>(one_called(kSeal)->part(StringId("USABLE"))); }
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
        push(-1, 0);
        return false;
    }},
    {"it plays", 560, [](uint32_t since) {
        if (!since) {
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
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() {
    g_plays_takes = true;
    return play("cutscenes-in-play", 1300, 17);
}

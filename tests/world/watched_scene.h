// A cutscene that a test of the game itself looks at while it plays: how long its takes are and who is seen when, and where Samus stands after it. What the tests of played cutscenes share.
#pragma once
#include <map>

#include "used_in_play.h"

#include "game/camera/camera_component.h"
#include "game/math/matrix.h"
#include "game/world/cutscene.h"

namespace {

[[maybe_unused]] bool is_seen(const CEntity& one) { return static_cast<const CModelUpdaterComponent*>(one.way(Way::kModelUpdater))->m_visible; }
[[maybe_unused]] bool camera_plays() { const auto* const first = game_camera(game_entities())->first(); return !first || first->m_name == StringId("ANIMATED"); }
[[maybe_unused]] void press(int button, bool on) { SDL_SetJoystickVirtualButton(pad, button, on), SDL_UpdateJoysticks(); }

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

[[maybe_unused]] bool stands_at(float x, float y) {
    const Action* const does = animation_of(who())->action_in("FullBody");
    Matrix joint = scale_matrix(1, 1, 1);
    return does && animation_of(who())->joint_in(0, does, StringId("C01_Master_SKN"), &joint) && is_seen(who()) && std::fabs(joint.rows[0][3] - x) < 1 && joint.rows[1][3] > y - 1 && joint.rows[1][3] < y + 20;
}

}  // namespace

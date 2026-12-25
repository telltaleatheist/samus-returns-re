// Our side of tests/world/boundary_camera.py. stdin: "regions", a .bmscc file and how the camera stands, then steps; stdout: a line for each step.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/camera/boundary_camera.h"
#include "game/camera/camera_component.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/sub_areas.h"

using namespace msr;
using namespace msr::game;

namespace {

std::string said;

template <class... Ts> void say(Ts... numbers) {
    char text[16];
    ((std::snprintf(text, sizeof text, "%08x ", std::bit_cast<uint32_t>(numbers)), said += text), ...);
}
void say(const Vector3& v) { say(v.x, v.y, v.z); }

// Says of itself what the test gives.
class Given : public CCameraBoundaryCtrl {
 public:
    Vector3 target_offset() const override { return target; }
    Vector3 eye_offset() const override { return eye; }
    float lift() const override { return lift_now; }
    void take_lift(float to, float now) override {
        lifts += " lift", std::swap(lifts, said), said += ' ', say(to, now), said.pop_back(), std::swap(lifts, said);
    }
    float most_lift() const override { return most; }
    bool changes_region_fast() const override { return fast; }
    bool find_region(const Vector3&, bool& is_outside) override {
        m_part->m_region = region;
        is_outside = outside;
        return changed;
    }

    Vector3 target{}, eye{};
    float lift_now = 0, most = 0;
    bool fast = false, outside = false, changed = false;
    Collider* region = nullptr;
    std::string lifts;
};

}  // namespace

int main() {
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));   // its fade and its lists
    auto* const rectangle = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));
    g_game->m_first_fade.m_rectangle = rectangle;
    g_sub_areas = new SubAreas;
    CEntity player;
    game_entities().m_player = &player;
    CameraObject camera;
    if (!camera.m_object.m_view) camera.m_object.m_view = new CameraView;
    std::vector<ColliderRow> rows;
    std::unique_ptr<CCameraComponent> part;
    std::unique_ptr<Given> one;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what;
        const auto number = [&] { return words >> text, std::bit_cast<float>(uint32_t(std::stoul(text, nullptr, 16))); };
        const auto whole = [&] { int value = 0; return words >> value, value; };
        const auto vector = [&] {
            const float x = number(), y = number(), z = number();
            return Vector3{x, y, z};
        };
        if (what == "regions") {
            words >> text;
            std::vector<uint8_t> file;
            for (size_t i = 0; i < text.size(); i += 2) file.push_back(uint8_t(std::stoul(text.substr(i, 2), nullptr, 16)));
            one = std::make_unique<Given>();
            part = std::make_unique<CCameraComponent>();
            rows.clear();
            if (!read_colliders(file, true, rows)) return 1;
            part->m_current_interp = part->m_interp_change = 0;
            one->m_part = part.get();
            one->m_now.position = vector(), one->m_now.direction = vector();
            continue;
        }
        one->m_followed = vector();
        one->target = vector(), one->eye = vector();
        one->lift_now = number(), one->most = number();
        const float y = number();
        player.place.put_at({0, y, 0});
        player.mCC.y = number();
        camera.m_object.m_view->m_field = number();
        const float delta = number();
        one->fast = whole();
        const int region = whole();
        one->region = region < 0 ? nullptr : rows[size_t(region)].m_collider.get();
        one->outside = whole(), one->changed = whole();
        const bool jumps = whole();
        one->m_keeps_to_region = whole(), one->m_stands_still = whole();
        g_sub_areas->m_camera_is_held = whole();
        rectangle->m_is_fading = whole(), g_game->m_first_fade.m_fade_in_waits = whole();
        one->m_camera = whole() ? &camera : nullptr;
        one->lifts.clear();
        one->aim(delta, jumps);

        said.clear();
        say(one->m_seen_field), say(one->m_now.position), say(one->m_now.direction), say(one->m_wanted.position), say(one->m_wanted.direction), say(one->m_interp);
        for (const Vector3& corner : one->m_corners) say(corner);
        say(one->m_last_wanted), say(one->m_last_push.x, one->m_last_push.y, one->m_push.x, one->m_push.y);
        say(part->m_current_interp, part->m_interp_change, part->m_wait);
        int last = -1;
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i].m_collider.get() == one->m_last_region) last = int(i);
        std::printf("%s%d %d %d %d %d %d %d%s\n", said.c_str(), one->m_was_held, one->m_region_changed, one->m_change_waits, one->m_holds_x, one->m_holds_y,
                    part->m_waits_for == one.get(), last, one->lifts.c_str());
        std::fflush(stdout);
    }
}

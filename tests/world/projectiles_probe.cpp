// Our missiles in the air on the requests of tests/world/projectiles.py, which has the original's side. stdin: a command to a line, numbers as their bits; stdout: after
// each what the movement keeps and where it is.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/scene.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/projectile_movement.h"
#include "no_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

bool stays;                                          // its action has the tag "Ignore Movement"

struct Model : CComponent {
    bool unseen = false;
    bool is_out_of_view() const override { return unseen; }
};

struct Flying {
    CEntity entity, shooter;
    CCharClassProjectileMovement settings;
    Model model;
    CComponent plays;                                // that the shooter is a player
    CProjectileMovement* moves;
    explicit Flying(bool missile) {
        settings.name = StringId("MOVEMENT");
        settings.m_kinds = 0x5A;
        std::unique_ptr<CProjectileMovement> its;
        if (missile) its = std::make_unique<CMissileMovement>(); else its = std::make_unique<CProjectileMovement>();
        moves = its.get();
        its->take_settings(&settings, false);
        entity.add(std::move(its));
        entity.ways[static_cast<size_t>(Way::kModelUpdater)] = &model;
        entity.on = true, entity.waits_for_group = false;
    }
};

void say(const char* what, std::initializer_list<uint32_t> all) {
    std::printf("%s", what);
    for (const uint32_t each : all) std::printf(" %x", each);
    std::printf("\n");
}
uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }
void say(const char* what, const Vector3& v) { say(what, {bits(v.x), bits(v.y), bits(v.z)}); }

void show(Flying& all) {
    const CProjectileMovement& m = *all.moves;
    say("way", m.way), say("asked", {bits(m.how_much), bits(m.last_how_much)}), say("was", m.origin), say("angles were", m.origin_angles);
    say("added", m.m_added_speed), say("velocity", m.m_velocity), say("shooter was", m.m_shooter_was_at);
    say("left", {bits(m.m_left), bits(m.m_push_speed), bits(m.seconds_in_air), bits(m.seconds_on_ground)});
    say("hits", {bits(m.m_hit.m_damage), m.m_hit.m_kinds, bits(m.m_hit.m6C), bits(m.m_hit.m70), m.m_hit.m_by == &all.entity, m.m_breaks, m.m_layers, bool(m.m_shooter)});
    if (const auto* const its = dynamic_cast<const CMissileMovement*>(&m))
        say("missile", {its->m_is_at_full_speed, bits(its->m_flown), its->m_has_ended, bits(its->m_slow), bits(its->m_slow_until), bits(its->m_full_from), its->m_stands_still});
    say("at", all.entity.place.place()), say("angles", all.entity.place.angles());
    say("going", {all.entity.is_going});
    std::printf(".\n");
    std::fflush(stdout);
}

}  // namespace

bool msr::game::action_has(const CEntity&, const char* tag) { return stays && std::string(tag) == "Ignore Movement"; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    auto* const drawing = static_cast<FrameDrawing*>(std::calloc(1, sizeof(FrameDrawing)));
    drawing->m_scene = new Scene;
    g_frame_drawing = drawing;
    SceneCamera camera;
    camera.m_view->make_matrices();
    drawing->m_scene->m_passes[0]->m_camera = &camera;
    std::unique_ptr<Flying> all;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        if (what == "side") {                        // names as the bytes of their text
            CFactionComponent part;
            for (std::string name; words >> name;) {
                MemoryStream stream;
                for (size_t i = 0; name != "-" && i < name.size(); i += 2) {
                    const auto each = static_cast<char>(std::stoi(name.substr(i, 2), nullptr, 16));
                    stream.write(&each, 1);
                }
                stream.write("", 1);
                part.set_params(stream);
            }
            std::printf("side %x %s\n", static_cast<unsigned>(part.m_side), part.m_name.c_str());
            std::fflush(stdout);
            continue;
        }
        std::vector<uint32_t> given;
        for (uint32_t each; words >> each;) given.push_back(each);
        const auto number = [&](size_t i) { return std::bit_cast<float>(given.at(i)); };
        const auto place = [&](size_t i) { return Vector3{number(i), number(i + 1), number(i + 2)}; };
        const auto missile = [&] { return dynamic_cast<CMissileMovement*>(all->moves); };
        if (what == "camera") {
            drawing->m_on = given[0] != 0;
            camera.m_view->m_field = number(1);
            for (int row = 0; row < 4; ++row)
                for (int column = 0; column < 4; ++column) camera.m_view->m_matrices->m_view.rows[row][column] = number(size_t(2 + 4 * row + column));
            continue;
        }
        if (what == "new") {
            stays = false;
            game_entities().m_going.clear();         // the one before is of the test, not of the lists
            all = std::make_unique<Flying>(given[0] != 0);
        } else if (what == "numbers") {               // what its actor file says
            CProjectileMovement& m = *all->moves;
            m.m_farthest = number(0), m.m_seconds = number(1), m.m_falls_by = number(2), m.has_gravity = given[3] != 0, m.m_follows_shooter = given[4] != 0, m.m_faces_way = given[5] != 0;
        } else if (what == "speeds") {
            MemoryStream stream;
            stream.write(given.data(), static_cast<uint32_t>(4 * given.size()));
            all->moves->set_speed_params(stream);
        } else if (what == "start") {
            all->moves->start();
        } else if (what == "renew") {
            all->moves->renew();
        } else if (what == "begin") {
            all->moves->begin_play();
        } else if (what == "way") {
            all->moves->way = place(0), all->moves->m_added_speed = place(3);
        } else if (what == "push") {
            all->moves->m_push = place(0), all->moves->m_push_speed = number(3), all->moves->m_push_lost = number(4);
        } else if (what == "shooter") {               // 0: none, 1, 2: one who is a player
            all->shooter.ways[static_cast<size_t>(Way::kPlayerMovement)] = given[0] == 2 ? &all->plays : nullptr;
            all->moves->set_shooter(given[0] ? &all->shooter : nullptr);
        } else if (what == "walks") {
            all->shooter.place.put_at(place(0));
        } else if (what == "gone") {
            all->shooter.m_link.renew();
        } else if (what == "put") {
            all->entity.put_at(place(0)), all->entity.face(all->moves->angles_along(place(3)));
        } else if (what == "says") {                  // of its action, of its model, and what only a hit does
            stays = given[0] != 0, all->model.unseen = given[1] != 0;
            if (auto* const its = missile()) its->m_has_ended = given[2] != 0, its->m_stands_still = given[3] != 0;
        } else {
            all->moves->step(number(0));
        }
        show(*all);
    }
}

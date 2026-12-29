// Our part that lets what is seen of a thing go to where it is, on the requests of tests/world/interpolation.py, which has the original's side. stdin: a request to a line, numbers as their bits;
// stdout: all that it keeps, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/reflection/class_table.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/interpolation_component.h"
#include "game/world/movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const char* what, const Vector3& of) { std::printf("%s %x %x %x", what, bits(of.x), bits(of.y), bits(of.z)); }

const AnimationTreeFile no_file{StringId("made up")};

struct Thing {
    CEntity entity;
    CMovementComponent moves;
    CInterpolationComponent its;
    CAnimationComponent animation;
    CCharClassComponent settings;
    AnimationTreeFile::Part of_node;
    CAnimatedNode node;
    ActionGroup group{StringId("Default")};
    ActionSet set{StringId("FullBody"), 1, &group};
    Action action{1};

    explicit Thing(bool animated) {
        its.settings = &settings;
        its.entity = moves.entity = animation.entity = &entity;
        entity.on = its.is_enabled = true, entity.waits_for_group = false;
        action.set = &set;
        entity.ways[size_t(Way::kMovement)] = &moves, entity.ways[size_t(Way::kInterpolation)] = &its;
        if (!animated) return;
        entity.ways[size_t(Way::kAnimation)] = &animation;
        animation.m_tree = new AnimationTree(no_file);
        node.m_part = &of_node, node.m_runs = true, node.m_playing.m28 = &action;
        animation.m_tree->m_animated.push_back(&node);
    }
    ~Thing() {
        if (animation.m_tree) animation.m_tree->m_animated.clear();
        entity.ways = {};
    }

    void show() const {
        say("place", its.m_place), say("", its.m_angles);
        std::printf("\ntimes %x %x %x %x %x %x %x %x\n", bits(its.m_place_seconds), bits(its.m_turn_seconds), uint32_t(its.m_how), uint32_t(its.m_how_after), bits(its.m_speed), uint32_t(its.m_how_turned),
                    uint32_t(its.m_how_turned_after), bits(its.m_turn_speed));
        std::printf("since %x", uint32_t(its.m_turns_since)), say("", its.m_turns_from);
        std::printf(" %x %x %d\n.\n", bits(its.m_depth_seconds), bits(its.m_depth), its.m_has_stepped);
        std::fflush(stdout);
    }
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    GameObject game;
    g_game = &game;
    std::unique_ptr<Thing> thing;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        const auto values = [&] {
            auto its = std::make_unique<NamedValues>();
            int count = 0;
            for (words >> count; count-- > 0;) {
                std::string name, letter;
                words >> name >> letter;
                std::ranges::replace(name, '_', ' ');
                if (letter == "i") its->set(name_hash(name.c_str()), int32_t(next()));
                else its->set(name_hash(name.c_str()), real());
            }
            return its;
        };
        if (what == "new") {
            thing = std::make_unique<Thing>(next() != 0);
        } else if (what == "is") {
            CEntity& entity = thing->entity;
            const Vector3 at = three();
            entity.place.put_at(at), entity.place.take_angles(three());
            thing->moves.origin = three(), thing->moves.origin_angles = three();
            thing->moves.interval = real(), thing->moves.stepped_at = real();
            game.m_game_time = real(), g_time_speed = real(), entity.drift_factor = real();
        } else if (what == "depth") {
            thing->its.m_depth_seconds = real(), thing->its.m_depth = real();
        } else if (what == "tag") {
            static const char* const kTags[] = {"Interpolate Position", "Interpolate Rotation", "Interpolate Rotation in Action"};
            thing->action.calls.clear();
            uint32_t which;
            if (words >> which) {
                ActionCall& call = thing->action.calls.emplace_back();
                call.name = StringId(kTags[which]), call.whole = true;
                ActionCall::Span& span = call.spans.emplace_back();
                span.first = int32_t(next()), span.last = int32_t(next()), thing->node.m_playing.m14 = int32_t(next());
                span.arguments = values();
            }
        } else if (what == "event") {
            const auto kind = int16_t(next());
            thing->its.happened(kind, *values());
        } else if (what == "step") {
            thing->its.step(real());
        } else if (what == "renew") {
            thing->its.renew();
        } else if (what == "seen") {
            CEntity& entity = thing->entity;
            entity.on = next(), entity.waits_for_group = next(), thing->its.is_enabled = next();
            if (!next()) entity.ways[size_t(Way::kInterpolation)] = nullptr;
            say("seen", seen_place(entity)), say("\nshown", shown_place(entity)), say("\nshown", shown_angles(entity)), std::puts("");
            entity.ways[size_t(Way::kInterpolation)] = &thing->its;
            entity.on = thing->its.is_enabled = true, entity.waits_for_group = false;
        }
        thing->show();
    }
}

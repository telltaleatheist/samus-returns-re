// For the probes of Arachnus: one who can play a list of actions, and says which begins; and the words of a request.
#pragma once
#include <bit>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <memory>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "game/base/string_id.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/shared_animations.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    Matrix matrix() {
        Matrix its;
        for (auto& row : its.rows)
            for (float& each : row) each = real();
        return its;
    }
    std::string text() { std::string its; return line >> its, its; }
};

// An animation of 30 frames in which its first joint goes that far.
KeptAnimation* moving_by(const Vector3& way) {
    std::vector<uint32_t> file(5 + 10);
    file[3] = bits(30), file[4] = 1, file[5] = name_hash("DC_RootMotion");
    const float far[] = {way.x, way.y, way.z};
    for (uint32_t axis = 0; axis < 3; ++axis) {
        file[6 + axis] = uint32_t(file.size() * 4);
        file.push_back(2);
        for (const float value : {0.0f, 0.0f, far[axis] / 30, far[axis] / 30, 30.0f, far[axis], far[axis] / 30, far[axis] / 30}) file.push_back(bits(value));
    }
    static std::deque<std::vector<uint32_t>> kept;   // these stay to the end
    kept.push_back(std::move(file));
    auto* const made = new KeptAnimation;
    made->m_animation.m_object = std::make_unique<AnimationObject>();
    made->m_animation.m_object->m_animation = new resource::AnimationFile({reinterpret_cast<const uint8_t*>(kept.back().data()), kept.back().size() * 4});
    return made;
}

// One who can play all of the actions, and says which begins.
struct Player {
    struct Node : CAnimatedNode {
        const char* m_whose = "";
        void play(float seconds, const Action& action, uint32_t flags) override { std::printf("%s plays '%s' %x %u\n", m_whose, action.name.c_str(), bits(seconds), flags); }
    };

    Player(CEntity& of, const char* whose, ActionGroup& actions) : tree(file()) {
        static AnimationTreeFile::Part kPart;
        kPart.name = StringId("FullBody");
        node.m_whose = whose, node.m_part = &kPart, node.m_tree = &tree, node.m_runs = true, node.m_playing.m30 = &node;
        tree.m_animated.push_back(&node);
        auto whole = std::make_unique<AnimationTree::Named>();
        whole->nodes.push_back(&node), whole->name = StringId("FullBody");
        tree.m_named.push_back(std::move(whole));
        component.entity = &of, component.m_actions = &actions, component.m_tree = &tree;
        of.ways[size_t(Way::kAnimation)] = &component;
        tree.belong_to(of);
    }
    static const AnimationTreeFile& file() {
        static const AnimationTreeFile kNone{StringId("made up")};
        return kNone;
    }
    void now(const char* action, bool busy) {
        const Action* const its = component.find_action(StringId("FullBody"), StringId(action), false);
        const_cast<Action*>(its)->m08 = busy;
        node.m_playing.m28 = its, node.m94 = StringId();
    }

    AnimationTree tree;
    Node node;
    CAnimationComponent component;
};

// All of these in one set for the whole body, each of a second. It stays to the end.
ActionSet* fill(ActionGroup& to, std::span<const char* const> names) {
    auto* const set = new ActionSet(StringId("FullBody"), 16, &to);
    to.sets.add(set->name, set);
    for (const char* const name : names) {
        auto* const action = new Action(1);
        action->set = set, action->name = StringId(name), action->seconds = 1, action->frames = 30, action->m04 = Action::kStays, action->m14 = -1;
        action->events.resize(31);
        set->actions.add(action->name, action);
    }
    return set;
}

}  // namespace

// An animation part for a test without a file: it has the actions that are asked for, all of its body plays the one that `now_plays` says, and what it is told to begin is said.
#pragma once
#include <cstdio>
#include <bit>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>

#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"

struct MadeUpActions {                               // it stays to the test's end
    struct Node : msr::game::CAnimatedNode {
        void play(float seconds, const msr::game::Action& action, uint32_t flags) override { std::printf("%splays %s %x %x\n", m_who, action.name.c_str(), std::bit_cast<uint32_t>(seconds), flags); }
        const char* m_who = "";
    };

    MadeUpActions(msr::game::CEntity& entity, std::initializer_list<const char*> names) {
        using namespace msr::game;
        m_body.name = m_set->name;
        m_group.sets.add(m_set->name, m_set);
        for (const char* const name : names) {
            auto* const its = new Action(1);
            its->name = msr::StringId(name), its->set = m_set, its->seconds = 1, its->frames = 30, its->m04 = Action::kStays, its->m14 = -1;
            m_set->actions.add(its->name, its);
        }
        m_node.m_part = &m_body, m_node.m_tree = &m_tree, m_node.m_runs = true, m_node.m_playing.m30 = &m_node;
        m_tree.m_entity = &entity, m_tree.m_animated.push_back(&m_node), m_tree.m144 = &m_node;
        auto named = std::make_unique<AnimationTree::Named>();
        named->nodes.push_back(&m_node), named->name = m_set->name;
        m_tree.m_named.push_back(std::move(named));
        m_part.entity = &entity, m_part.m_tree = &m_tree, m_part.m_actions = &m_group;
    }
    void now_plays(const std::string& name) { m_node.m94 = msr::StringId(name.c_str()), m_node.m_playing.m28 = m_set->find(m_node.m94, 0); }

    const msr::game::AnimationTreeFile m_file{msr::StringId("made up")};
    msr::game::AnimationTreeFile::Part m_body;
    msr::game::ActionGroup m_group{msr::StringId("Default")};
    msr::game::ActionSet* const m_set = new msr::game::ActionSet(msr::StringId("FullBody"), 1, &m_group);
    msr::game::AnimationTree& m_tree = *new msr::game::AnimationTree(m_file);
    Node& m_node = *new Node;
    msr::game::CAnimationComponent& m_part = *new msr::game::CAnimationComponent;
};

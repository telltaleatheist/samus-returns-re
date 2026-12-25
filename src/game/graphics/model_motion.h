// What a thing of the scene moves its model with. docs/models.md, "Animations at play".
#pragma once
#include <memory>

#include "game/graphics/animation.h"

namespace msr::game {

struct ModelMotion {
    ~ModelMotion() {
        if (m_player) m_player->m_motion = nullptr;
    }

    std::unique_ptr<LoadedAnimation> m_animation;   // the thing's +0xA8, null: its file has none
    AnimationPlayer* m_player = nullptr;            // its +0xAC, null while it never had an animation
    std::unique_ptr<AnimationPlayer> m_own;         // ours alone: the same, unless it is a tree's (docs/animation-trees.md)
    Pose m_pose;                                    // its +0xB0
};

}  // namespace msr::game

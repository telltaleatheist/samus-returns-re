// What the hatchling in Samus's ship does next, on the requests of tests/world/menu_animation.py, which has the original's side. stdin: a request to a line; stdout: what came of it, and a line with a dot.
// What plays and what is begun comes to the functions here: the component's own file is taken in at the end, with other names for them.
#define plays asked_plays
#define play asked_play
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/world/menu_animation.cpp"

using namespace msr;
using namespace msr::game;

static int exits = 0;
bool AnimationTree::asked_plays(const char* part, bool unless_over) const { return StringId(part) != StringId("exit") || unless_over || exits; }
bool CAnimationComponent::asked_play(const StringId& name, float seconds, uint32_t flags, int32_t frame, const CAnimatedNode* from) {
    std::printf("plays %s %x %u %d %d\n", name.c_str(), std::bit_cast<uint32_t>(seconds), flags, frame, from != nullptr);
    return true;
}

int main() {
    crt::set_game_float_mode();
    CMenuAnimationChangeComponent::s_class.build();
    CAnimationComponent::s_class.build();
    CEntity& baby = *new CEntity;
    auto& part = *new CMenuAnimationChangeComponent;
    part.entity = &baby;
    auto* const tree = static_cast<AnimationTree*>(std::calloc(1, sizeof(AnimationTree)));
    const auto& ended = *static_cast<const Action*>(std::calloc(1, sizeof(Action)));
    int has = 0, has_tree = 0;
    for (uint32_t seed; std::cin >> has >> has_tree >> exits >> seed;) {
        auto& animation = *new CAnimationComponent;
        animation.m_tree = has_tree ? tree : nullptr;
        baby.ways[size_t(Way::kAnimation)] = has ? &animation : nullptr;
        crt::seed_random(seed);
        part.begin_play();
        std::printf("told %zu\n", animation.m_ends_told.size());
        const bool stays = part.action_ended(ended);
        std::printf("stays %d\nrandom %d\n.\n", stays, crt::random());
        std::fflush(stdout);
    }
    std::_Exit(0);
}

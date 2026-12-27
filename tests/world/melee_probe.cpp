// Samus's ability part on the requests of tests/world/melee.py, which has the original's side. stdin: a command to a line; stdout: what happened, the part, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/class_table.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/player_change.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t tags = 0, scene = 0;                    // as the script's TAGS and SCENE have them
CEntity entity;
struct Moves : CSamusMovement {
    void colliders_are_new() override { std::puts("colliders as in their file"); }
} hers;
CMorphBallMovement balls;
float number(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
enum Scene { kBall = 1, kRoom = 2, kBecomesSamus = 4, kStarts = 8, kPlaysIt = 16, kFromBall = 32, kNoAnimation = 64, kNoBall = 128, kHolds = 256, kSlides = 512 };

void plays_samus(bool on) {
    entity.ways[size_t(Way::kPlayerMovement)] = on ? static_cast<CComponent*>(&hers) : &balls;
}

}  // namespace

// In place of the game's, which would need actions, a level and both players.
bool msr::game::action_has(const CEntity&, const char* tag) {
    static const char* const kTags[] = {"Ignore Melee", "Turn", "Hang", "Force Melee Action", "Melee", "Ignore Priority Of Fall On Change Dir"};
    for (int i = 0; i < 6; ++i)
        if (std::string(tag) == kTags[i]) return !(scene & kNoAnimation) && tags >> i & 1;
    return false;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char* name) { return std::printf("asks %s\n", name), scene & kPlaysIt; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %s %x %d\n", name, flags, frame), scene & kStarts; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
void msr::game::ask_for_samus(GameObject&, bool to_place, bool forced, StandsUp how, const StringId& action, bool both) {
    std::printf("asks for Samus %d %d %d '%s' %d\n", to_place, forced, int(how), action.c_str(), both);
    if (scene & kBecomesSamus) plays_samus(true);
}
bool msr::game::find_room_for_samus(EntityLists&, RoomForSamus&, bool both) { return std::printf("looks for room %d\n", both), scene & kRoom; }
void msr::game::ask_for_ball(GameObject&, bool, bool) {}
bool msr::game::may_become_ball(const EntityLists&) { return false; }
void msr::game::change_player(GameObject&, EntityLists&) {}
Vector3 msr::game::from_samus_to_ball(const EntityLists&, CPlayerMovement&) { return {}; }
Vector3 msr::game::from_ball_to_samus(const EntityLists&, CPlayerMovement&, bool) { return {}; }
const StringId& msr::game::stands_up_with(StandsUp, bool, const StringId& action) { return action; }
void msr::game::become_ball(EntityLists&) {}
void msr::game::become_samus(EntityLists&, const RoomForSamus*, StandsUp, const StringId&) {}

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    CTunableAbilityComponent::s_tunable.min_time_between_melee = 0.83f;
    game_entities().m_player = EntityHandle(&entity);
    CCharClassComponent settings;
    CAnimationComponent animation;
    CCollisionComponent colliders;
    AnimationTreeFile file{StringId("")};
    AnimationTree tree(file);
    CAnimatedNode node;
    Action action{1};
    action.name = StringId("mb2relax");
    node.m_playing.m28 = &action;
    tree.m_animated.push_back(&node);
    animation.m_tree = &tree;
    CInputComponent input;
    for (CComponent* const each : std::initializer_list<CComponent*>{&hers, &balls, &animation, &colliders, &input}) each->entity = &entity;
    for (const Way way : {Way::kMovement, Way::kSamusMovement}) entity.ways[size_t(way)] = &hers;
    entity.ways[size_t(Way::kCollision)] = &colliders, entity.ways[size_t(Way::kInput)] = &input;
    std::unique_ptr<CAbilityComponent> part;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return number(next()); };
        if (what == "new") {
            part = std::make_unique<CAbilityComponent>();
            entity.place.take_angles({0, 0, 0});
            part->entity = &entity, part->settings = &settings;
            part->prepare();
        } else if (what == "poke") {
            CAbilityComponent& p = *part;
            p.is_enabled = next(), p.m_is_allowed = next(), p.m_begun = next(), p.m_seconds = real(), p.m_blow = next(), p.m_struck_at = real(), p.m_struck_angle = real(), p.m_waits = next();
        } else if (what == "step") {
            scene = next(), tags = next();
            const uint32_t is = next();
            entity.on = is & 1, entity.waits_for_group = false, input.m_is_deaf = is & 2, g_game->m13CC = is & 4, hers.in_air = is & 8, node.m_runs = scene & kFromBall;
            entity.ways[size_t(Way::kAnimation)] = scene & kNoAnimation ? nullptr : &animation;
            entity.ways[size_t(Way::kMorphBallMovement)] = scene & kNoBall ? nullptr : &balls;
            balls.moves_as = scene & kHolds ? BallWay::kHolds : scene & kSlides ? BallWay::kSlides : BallWay::kRolls;
            plays_samus(!(scene & kBall));
            g_game->m_game_time = real();
            entity.place.take_angles({0, real(), 0});
            hers.look.x = real();
            const float delta = real();
            part->m_hears.m_messages.clear();
            for (uint32_t left = next(); left; --left) {
                PlayerActionMessage message{};
                message.action = PlayerAction(next()), message.event = InputEvent(next());
                part->m_hears.m_messages.push_back(message);
            }
            part->step(delta);
        }
        const CAbilityComponent& p = *part;
        std::printf("part %d %d %x %x %x %x %d %x %x\n.\n", p.m_is_allowed, p.m_begun, bits(p.m_seconds), p.m_blow, bits(p.m_struck_at), bits(p.m_struck_angle), p.m_waits,
                    uint32_t(p.m_hears.m_messages.size()), bits(entity.place.angles().y));
        std::fflush(stdout);
    }
    std::_Exit(0);
}

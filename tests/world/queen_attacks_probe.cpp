// What the Metroid Queen attacks with and when each may come, on the requests of tests/world/queen_attacks.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class_table.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/queen_ai.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
};

bool spins = false;

struct Settings : CCharClassQueenAIComponent {
    using CCharClassQueenAIComponent::m_presets;
};

void show(const CCharClassAttack& its) {
    std::printf("'%s' '%s' %d %d %d %d", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target);
    for (const float each : {its.m_on_screen_for, its.m_after_begin, std::bit_cast<float>(its.m_target_is), its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                             its.m_least_distance, its.m_most_distance, its.m_after_hold})
        std::printf(" %x", bits(each));
    std::puts("");
    if (const auto* const queens = dynamic_cast<const CCharClassQueenAttack*>(&its)) std::printf("from %d\n", int(queens->m_from));
    if (const auto* const roar = dynamic_cast<const CCharClassQueenRoarAttack*>(&its)) std::printf("ends '%s'\n", roar->m_ends.c_str());
    if (const auto* const jump = dynamic_cast<const CCharClassQueenShakingJumpAttack*>(&its)) std::printf("jumps %x %d\n", bits(jump->m88), jump->m_ceiling);
    if (const auto* const arc = dynamic_cast<const CCharClassQueenPlasmaArcAttack*>(&its))
        std::printf("arc '%s' '%s' %x %x %x %x goes %d '%s' %d %d\n", arc->m_actor.c_str(), arc->m_effect.c_str(), bits(arc->m_length), bits(arc->m_lasts), bits(arc->m_goes_at), bits(arc->m_reached_for), int(arc->m_goes), arc->m_ends.c_str(), arc->m_is_single, arc->m_first_part_goes);
    for (const CAttackPreset* const each : its.m_presets) {
        const auto& one = dynamic_cast<const CAttackPreset_Default&>(*each);
        std::printf("preset");
        for (const float value : {one.m_least_pause, one.m_most_pause, one.m_again_after, one.m_abuse_time, one.m_near, one.m_medium, one.m_far, one.m_abused_near, one.m_abused_medium, one.m_abused_far,
                                  std::bit_cast<float>(one.m_player_is), one.m_at_end_for, one.m_at_end_less_than})
            std::printf(" %x", bits(value));
        std::printf(" %d %d %d %d\n", one.m_enabled, one.m_looks_to_target, one.m_looks_away, one.m_minds_distance);
    }
}

}  // namespace

bool msr::game::action_has(const CEntity& who, const char* tag) { return game_entities().m_player.get() == &who && spins && std::string(tag) == "Spin Jump"; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("plays %s %x\n", name, flags), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;                         // all of these stay to the end
    CEntity &entity = *new CEntity, &samus = *new CEntity;
    entity.on = samus.on = true, entity.waits_for_group = samus.waits_for_group = false;
    Settings& settings = *new Settings;
    CQueenAIComponent& ai = *new CQueenAIComponent;
    ai.take_settings(&settings, false);
    ai.entity = &entity;
    entity.ways[size_t(Way::kAI)] = &ai;
    for (CAttack* const each : ai.m_attacks) each->m_entity = &entity;
    auto& ball = *new CMorphBallMovement;
    auto& moves = *new CSamusMovement;
    auto& colliders = *new CCollisionComponent;
    CQueenComboAttack& combo = *new CQueenComboAttack;
    Collider& touched = colliders.add(StringId("part"), StringId("head"), 0, "SPHERE");
    settings.set_defaults();
    settings.name_death_cameras();
    const auto attack = [&](uint32_t which) { return ai.m_attacks.begin()[which]; };
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "attacks") {
            settings.m_presets = int32_t(words.next());
            settings.m_arc_lasts = words.real(), settings.m_arc_goes_at = words.real();
            settings.add_attacks();
            for (const CAttack* const each : ai.m_attacks) show(*each->m_its);
        } else if (what == "stands") {               // the two, and what she is doing
            Vector3 at, hers;
            for (Vector3* const each : {&at, &hers}) each->x = words.real(), each->y = words.real(), each->z = words.real();
            entity.place.put_at(at), samus.place.put_at(hers);
            const uint32_t there = words.next();
            game_entities().m_player = there & 1 ? EntityHandle(&samus) : EntityHandle();
            samus.ways[size_t(Way::kMorphBallMovement)] = there & 2 ? &ball : nullptr;
            samus.ways[size_t(Way::kSamusMovement)] = there & 4 ? &moves : nullptr;
            spins = there & 8;
            ball.moves_as = BallWay(words.next());
            for (Touch* const each : {&ball.kept_touch, &ball.ground}) each->m_contact.m_normal.x = words.real(), each->m_contact.m_normal.y = words.real();
            moves.seconds_in_air = words.real();
        } else if (what == "queen") {
            ai.m_ahead = int32_t(words.next());
            ai.m_arcs.clear();
            if (words.next()) ai.m_arcs.emplace_back();
            ai.m_balls = words.next() ? ObjectRef(&combo) : ObjectRef();
            ai.m_done.clear();
            if (const uint32_t last = words.next(); last < ai.m_attacks.size()) ai.remember(*attack(last));
        } else if (what == "may") {
            const AttackAsked asked{.m_own = &entity};
            std::printf("may ");
            for (const CAttack* const each : ai.m_attacks) std::printf("%d", each->may_be_chosen(asked, 0));
            std::printf(" least %x most %x\n", bits(settings.m_crushing.least_distance(entity)), bits(settings.m_crushing.most_distance(entity)));
        } else if (what == "begins") {
            attack(words.next())->begins();
            std::printf("ahead %d\n", ai.m_ahead);
        } else if (what == "nothing") {
            combo.m_attack = attack(words.next()), combo.m_seconds = words.real();
            ai.m_combos.m_attack = words.next() ? &combo : nullptr;
            ai.m_combos.m_since_hit = words.real();
            ai.m_nothing.m_left = words.real();
            ai.m_nothing.begins();
            std::printf("left %x\n", bits(ai.m_nothing.m_left));
            ai.m_nothing.step(words.real());
            std::printf("left %x\n", bits(ai.m_nothing.m_left));
            ai.m_combos.m_attack = nullptr;
        } else if (what == "box") {
            entity.mD8 = words.real(), ai.m_camera_ahead = words.real();
            const Bounds3 box = settings.fight_box(entity);
            std::printf("box %x %x %x %x %x %x\n", bits(box.least.x), bits(box.least.y), bits(box.least.z), bits(box.most.x), bits(box.most.y), bits(box.most.z));
        } else if (what == "hit") {
            static const char* const kKinds[] = {"mouth", "mouthup", "mouthdown", "head", "core", "plasmaarc", ""};
            Hit hit;
            hit.m_kinds = words.next();
            hit.m_touched = words.next() ? &touched : nullptr;
            entity.ways[size_t(Way::kCollision)] = words.next() ? &colliders : nullptr;
            colliders.m_rows.front().m_kind = StringId(kKinds[words.next()]);
            std::printf("ignores %d\n", settings.ignores(entity, hit));
        } else if (what == "cameras") {
            settings.m_camera_from = int32_t(words.next()), settings.m_camera_comes_for = words.real(), settings.m_camera_goes_for = words.real();
            settings.after_reading();
            const auto& its = settings.m_death_cameras;
            std::printf("cameras %d %d %d %x", its.m_is_named, its.m_other_way, its.m_other_side, bits(its.m_goes_for));
            for (const auto* const each : {&its.m_from_afar, &its.m_close}) std::printf(" | %d %d %x %x '%s'", each->m_frame, each->m_comes, bits(each->m_factor), bits(each->m_comes_for), each->m_file.c_str());
            std::printf(" chooses ahead %d\n", settings.m_chooses_ahead);
        } else if (what == "stages") {
            auto& tunable = CTunableCharClassQueenAIComponent::s_tunable;
            tunable.stage_2_life_share = words.real(), tunable.stage_3_life_share = words.real();
            settings.m_presets = 0;
            settings.add_presets();
            std::printf("stages %d", settings.m_presets);
            for (int32_t i = 1; i < settings.m_presets; ++i) std::printf(" %x", bits(settings.preset_from(i)));
            std::puts("");
        } else if (what == "fails") {
            settings.set_time_to_fail(int32_t(words.next()));
            std::printf("fails after %x %d\n", bits(settings.m_time_to_fail), settings.time_to_fail());
        }
        std::puts(".");
        std::fflush(stdout);
    }
}

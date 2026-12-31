// How a boss shows its life by its colors and flashes, on the requests of tests/world/boss_colors.py, which has the original's side. stdin: a command to a line; numbers in hexadecimal.
#include <bit>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "game/base/named_values.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/reflection/class_table.h"
#include "game/resource/model_file.h"
#include "game/world/action_asked.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/callbacks_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/model_component.h"
#include "game/world/queen_ai.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
};

bool keeps_colors = false;                           // its action's tag

struct Queen : CQueenAIComponent {
    void pre_begin_play() override { CBossAIComponent::pre_begin_play(); }
    void renew() override { CBossAIComponent::renew(); }
    void step(float delta) override { CBossAIComponent::step(delta); }
    float life_gone() const override { return CBossAIComponent::life_gone(); }
};

// A model whose materials are of the names that its request gives.
struct Shown {
    std::vector<resource::ModelMaterial> materials;
    std::vector<uint32_t> names;
    ModelObject object;
    HeldModel held;
    CModelUpdaterComponent updater;

    void take(Words& words) {
        materials.assign(words.next(), {});
        names.clear(), object.m_materials.clear(), object.m_materials.reserve(materials.size());
        for (resource::ModelMaterial& each : materials) {
            names.push_back(words.next());
            static const char* const kNames[] = {"MP_OmegaMtl00_00", "MP_OmegaMtl00_01", "MP_OmegaMtl00_02", "MP_OmegaMtl00_03", "MP_OmegaMtl00_04", "MP_OmegaMtl00_05", "MP_OmegaMtl00_06", "MP_OmegaMtl00_07",
                                                  "MP_OmegaMtl00_1",  "MP_OmegaMtl00_2",  "MP_OmegaMtl00_3",  "MP_OmegaMtl00_4",  "MP_OmegaMtl00_5",  "MP_OmegaMtl00_6",  "MP_OmegaMtl00_7",  "another"};
            each.name = kNames[names.back()];
            object.m_materials.emplace_back().m_from = &each;
            object.m_materials.back().take_file_colors();
            for (const uint32_t which : {1u, 2u}) {
                float mix[4];
                for (float& one : mix) one = words.real();
                object.set_mix_color(uint32_t(object.m_materials.size() - 1), which, mix);
            }
        }
        held.m_object.m_item->m_drawn = &object, held.m_object.m_item->m_change_count = 0, updater.m_held = &held;
    }
    void say(const char* whose) {
        DrawnModel& drawn = *held.m_object.m_item;
        for (uint32_t i = 0; i < object.m_materials.size(); ++i) {
            for (uint32_t k = 0; k < drawn.m_change_count; ++k)
                if (const MixChange& each = drawn.m_changes[k]; each.m_material == i)
                    std::printf("%s changes %u %u %x %x %x %x in %x\n", whose, i, each.m_which, bits(each.m_to[0]), bits(each.m_to[1]), bits(each.m_to[2]), bits(each.m_to[3]), bits(each.m_seconds));
            std::printf("%s has %u", whose, i);
            for (const uint32_t which : {1u, 2u})
                for (int k = 0; k < 4; ++k) std::printf(" %x", bits(object.m_materials[i].m_mix[which][k]));
            std::puts("");
        }
        drawn.m_change_count = 0;
    }
};

}  // namespace

bool msr::game::action_has(const CEntity&, const char* tag) { return keeps_colors && std::string(tag) == "Ignore Color Change"; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::start_action(const CEntity&, const ActionAsked&) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;                         // all of these stay to the end
    CEntity &entity = *new CEntity, &other = *new CEntity, &samus = *new CEntity;
    for (CEntity* const each : {&entity, &other, &samus}) each->on = true, each->waits_for_group = false;
    CCharClass &newborn = *new CCharClass, &grown = *new CCharClass;
    newborn.name = StringId("alphanewborn"), grown.name = StringId("omega");
    auto& settings = *new CCharClassQueenAIComponent;
    settings.m_recovers = -1;
    auto& life_settings = *new CCharClassEnemyLifeComponent;
    auto& life = *new CEnemyLifeComponent;
    life.settings = &life_settings, life.entity = &entity;
    entity.ways[size_t(Way::kLife)] = entity.ways[size_t(Way::kEnemyLife)] = &life;
    CAnimationComponent& plays = *new CAnimationComponent;
    Shown &its = *new Shown, &theirs = *new Shown;
    auto& callbacks = *new CCallbacksComponent;
    callbacks.entity = &other, other.ways[size_t(Way::kModelUpdater)] = &theirs.updater;
    CAnimatedNode& node = *new CAnimatedNode;
    auto& ball = *new CMorphBallMovement;
    ball.entity = &samus, samus.ways[size_t(Way::kMorphBallMovement)] = &ball;
    game_entities().m_player = EntityHandle(&samus), game_entities().m_boss = EntityHandle(&entity);
    CBossAIComponent* ai = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {
            ai = words.next() ? static_cast<CBossAIComponent*>(new Queen) : new CBossAIComponent;   // the last one stays
            ai->take_settings(&settings, false);
            ai->entity = &entity, entity.ways[size_t(Way::kAI)] = ai;
            entity.actor_class = words.next() ? &newborn : &grown;
            settings.m_shows_life = words.next(), life_settings.m_flash_for = words.real();
            entity.ways[size_t(Way::kModelUpdater)] = words.next() ? &its.updater : nullptr;
            life.m_most = words.real(), life.m_life = life.m_most;
            its.take(words), theirs.take(words);
            entity.ways[size_t(Way::kAnimation)] = &plays, keeps_colors = false;
            ai->pre_begin_play();
        } else if (what == "stands") {
            life.m_life = words.real(), keeps_colors = words.next(), entity.ways[size_t(Way::kAnimation)] = words.next() ? &plays : nullptr;
            ball.m_inside = words.next() ? EntityHandle(&entity) : EntityHandle();
        } else if (what == "steps") {
            ai->step(words.real());
        } else if (what == "flashes") {
            std::printf("flashes %d\n", ai->flashes(words.real()));
        } else if (what == "renews") {
            ai->renew();
        } else if (what == "tells") {
            NamedValues values;
            const uint32_t given = words.next();
            const float gone = words.real(), seconds = words.real();
            if (given & 1) values.set(StringId("Factor"), gone);
            if (given & 2) values.set(StringId("InterpTime"), seconds);
            callbacks.happened(140, &values, node);
        }
        std::printf("is %x %x %x %x of %zu\n", bits(ai->m_shown_gone), bits(ai->m_colors_fade_for), bits(ai->m_flashes_for), bits(ai->m_flashed_for), ai->m_life_colors.size());
        its.say("it"), theirs.say("the other");
        std::puts(".");
        std::fflush(stdout);
    }
}

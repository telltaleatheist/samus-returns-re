// Samus's abilities as they become hers and hear of her, and whether the pause menu may open, on the requests of tests/world/what_she_can.py, which has the original's side. stdin: a command to a line; stdout:
// what came of it, and a line with a dot.
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

#include "arachnus_parts.h"
#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_controller.h"
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/held_effect.h"
#include "game/menus/placement.h"
#include "game/reflection/class_table.h"
#include "game/world/ability_component.h"
#include "game/world/action_asked.h"
#include "game/world/actor_class.h"
#include "game/world/cutscene.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/item_life.h"
#include "game/world/scenario_entities.h"
#include "no_actions.h"

namespace {

bool ignores_start = false;

// The manager of cutscenes says only itself that one plays.
bool Cutscenes::*one_plays();
template <bool Cutscenes::*kIt> struct Plays {
    friend bool Cutscenes::*one_plays() { return kIt; }
};
template struct Plays<&Cutscenes::m_plays>;

const AbilityKind kKinds[] = {{StringId("first"), StringId("")}, {StringId("second"), StringId("")}, {StringId("third"), StringId("")}};
struct Hears : CAbility {
    using CAbility::CAbility;
    void begins_to_play() override { std::printf("%s begins to play\n", m_kind->m_name.c_str()); }
    void left() override { std::printf("%s left\n", m_kind->m_name.c_str()); }
    bool take_arguments(FunctionCall&) override { return std::printf("%s takes them\n", m_kind->m_name.c_str()), true; }
};

// An effect that says what is done to it.
struct Effect : EffectObject {
    bool m_of_particles = false;
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3&) override {}
    void show_file(resource::Resource*) override {}
    DrawnItem* item() override { return nullptr; }
    void set_on(bool on) override { m_on = on; }
    ParticleSystem* particles() override { return m_of_particles ? reinterpret_cast<ParticleSystem*>(this) : nullptr; }   // it is only asked whether there are any
    void restart() override { std::puts("begins anew"); }
    void set_mix_color(uint32_t which, const float (&its)[4]) override { std::printf("color %u %x %x %x %x\n", which, bits(its[0]), bits(its[1]), bits(its[2]), bits(its[3])); }
};
struct Effects : CFXComponent {
    void step(float) override {}
};

}  // namespace

bool msr::game::action_has(const CEntity&, const char* tag) { return ignores_start && std::string(tag) == "Ignore Start Button"; }
bool msr::game::start_action(const CEntity&, const ActionAsked&) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
// The pulse's pictures in no pass: none is looked at here.
HeldBillboards::~HeldBillboards() = default;
HeldBillboards* msr::game::hold_billboards(const StringId&, int32_t) {
    auto* const held = new HeldBillboards;
    held->m_object.m_item->make_material();
    return held;
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    CEntity &samus = *new CEntity, &eye = *new CEntity;   // all of these stay to the end
    ScenarioEntities level(game_entities());
    auto& mode = *new IngameMode;
    auto& input = *new CInputComponent;
    auto& life = *new CItemLifeComponent;
    input.entity = life.entity = &samus;
    auto& camera = *new CCameraComponent;
    auto& controller = *new CCameraCtrl;
    eye.ways[size_t(Way::kCamera)] = &camera, game_entities().m_waiting.push_back(&eye);
    game_entities().camera();                        // it is found once
    auto& settings = *new CCharClassAbilityComponent;
    settings.set_defaults();
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        samus.ways = {};
        auto& part = *new CAbilityComponent;
        part.take_settings(&settings, false);
        part.entity = &samus;
        if (what == "hers" || what == "calls") {
            for (uint32_t i = in.next(), which = 0; which < i; ++which) part.m_abilities.push_back(std::make_unique<Hears>(kKinds[which]));
            if (what == "hers") {
                const uint32_t how = in.next();
                part.order = 9, settings.m14 = 3;
                if (how == 0) part.begins_to_play(nullptr), std::printf("order %d\n", part.order);
                else if (how == 1) part.left(level);
                else {
                    const CAbility* const found = part.ability(StringId(in.text().c_str()));
                    std::printf("finds %s\n", found ? found->m_kind->m_name.c_str() : "-");
                }
            } else {
                FunctionCall given;
                given.function = StringId(in.next() ? "AddAbility" : "SetAbilityUnlocked");
                const std::string name = in.text();
                given.arguments.write(name.c_str(), uint32_t(name.size() + 1)), given.arguments.move_to(0);
                std::printf("answers %d\n", part.call(given));
                std::printf("has");
                for (const auto& each : part.m_abilities) std::printf(" %s", each->m_kind->m_name.c_str());
                std::puts("");
            }
        } else if (what == "shows") {
            const uint32_t there = in.next(), particles = in.next();
            auto& effects = *new Effects;
            effects.entity = &samus;
            samus.ways[size_t(Way::kFX)] = &effects;
            samus.on = true;
            auto own = std::make_unique<Effect>();
            Effect& its = *own;
            its.m_of_particles = particles, its.m_on = false, its.m_with_scene = true;
            if (there) effects.m_kept.push_back({.m_effect = new HeldEffect(std::move(own), particles ? HeldEffect::kOfParticles : HeldEffect::kModel), .m_was_on = false, .m_name = StringId(there == 1 ? "specialab" : "other")});
            const float r = in.real(), g = in.real(), b = in.real(), a = in.real();
            const HeldEffect* const shown = part.show_effect(Color{r, g, b, a});
            std::printf("shows %d", shown != nullptr);
            if (there) std::printf(" on %d with the scene %d", effects.m_kept[0].m_was_on, its.m_with_scene);
            std::puts("");
        } else if (what == "opens") {
            mode.m_paused = in.next();
            const uint32_t eyes = in.next();         // 0: no camera, 1: one without a controller, 2: another, 3: that of a transition
            eye.ways[size_t(Way::kCamera)] = eyes ? &camera : nullptr;
            camera.m_at_play.clear();
            if (eyes > 1) controller.m_name = StringId(eyes == 3 ? "ANIMATED" : "FOLLOW"), camera.m_at_play.append(&controller);
            ScreenFade& fade = g_game->m_first_fade;
            fade.m_fade_in_waits = in.next(), fade.m_rectangle->m_is_fading = in.next(), fade.m_is_out = in.next();
            game_entities().m_player = in.next() ? EntityHandle(&samus) : EntityHandle();
            if (in.next()) samus.ways[size_t(Way::kInput)] = &input;
            input.is_enabled = in.next(), samus.on = in.next(), samus.waits_for_group = in.next();
            samus.group = in.next() ? &level : nullptr;
            if (in.next()) samus.ways[size_t(Way::kLife)] = &life;
            life.m_state = CLifeComponent::State(in.next());
            ignores_start = in.next();
            g_cutscenes.*one_plays() = in.next();
            std::printf("opens %d\n", mode.can_open_menu());
        }
        std::puts(".");
    }
    std::_Exit(0);
}

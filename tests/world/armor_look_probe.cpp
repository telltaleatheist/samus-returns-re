// How the Lightning Armor looks, on the requests of tests/world/armor_look.py, which has the original's side. The source of the game is compiled into this program with her model and her effects stood in for by ones that say what they are
// told. stdin: a request to a line; stdout: what they were told, and a line with a dot.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <variant>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/shared_effects.h"
#include "game/menus/placement.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/ability_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fleech_swarm.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/reserve_tanks.h"
#include "game/world/samus_model.h"
#include "game/world/script_component.h"
#include "game/world/special_energy_component.h"
#include "game/world/swarm_controller.h"
#include "game/world/tsumuri_trail.h"
#define private public                               // show(), show_hit() and flash() are asked for by themselves
#include "game/world/energy_shield.h"
#undef private

namespace msr::game {
namespace {

void say(const float (&color)[4]) {
    for (const float each : color) std::printf(" %x", std::bit_cast<uint32_t>(each));
}

struct ShimDrawn {
    void set_mix_color(const StringId& material, uint32_t which, const float (&color)[4]) { std::printf("material %s %s %u", whose, material.c_str(), which), say(color), std::puts(""); }
    const char* whose = "";
};
struct ShimSuit : CComponent {
    void show_part(const StringId& name, bool on) { std::printf("part %s %s %d\n", drawn.whose, name.c_str(), on); }
    void mix_suit_colors(const float (&one)[4], const float (&two)[4], float seconds) { std::printf("suit %s", drawn.whose), say(one), say(two), std::printf(" %x\n", std::bit_cast<uint32_t>(seconds)); }
    ShimDrawn* drawn_model(int = 0) { return &drawn; }
    ShimDrawn drawn;
};
struct ShimEffects : CComponent {
    using CComponent::enable;
    void enable(const StringId& name, bool on, bool restarts) { std::printf("effect %s %s %d %d\n", whose, name.c_str(), on, restarts); }
    void activate(const StringId& name, bool on, bool then_off) { std::printf("particles %s %s %d %d\n", whose, name.c_str(), on, then_off); }
    const char* whose = "";
};

}  // namespace
}  // namespace msr::game

#define DrawnModel ShimDrawn
#define CSamusModelUpdaterComponent ShimSuit
#define CFXComponent ShimEffects
#include "../../src/game/world/energy_shield.cpp"
#undef DrawnModel
#undef CSamusModelUpdaterComponent
#undef CFXComponent

using namespace msr;
using namespace msr::game;

namespace {

struct Worn {
    CEntity who;
    ShimSuit suit;
    ShimEffects effects;
    explicit Worn(const char* name) {
        suit.drawn.whose = effects.whose = name;
        who.ways[size_t(Way::kModelUpdater)] = &suit, who.ways[size_t(Way::kFX)] = &effects;
    }
    ~Worn() { who.ways.fill(nullptr); }
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    Worn her("her"), ball("ball");
    const AbilityKind kind;
    CAbilityEnergyShield armor(kind);
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        uint32_t first = 0, second = 0;
        words >> std::hex >> first >> second;
        if (what == "new") {
            game_entities().m_first_player = first == 1 ? EntityHandle(&her.who) : EntityHandle();
            game_entities().m_second_player = second == 1 ? EntityHandle(&ball.who) : EntityHandle();
        } else if (what == "show") armor.show(first);
        else if (what == "hit") armor.show_hit(first);
        else if (what == "flash") armor.flash();
        else {
            const Color its = armor.color();
            std::printf("color %x %x %x %x\n", std::bit_cast<uint32_t>(its.r), std::bit_cast<uint32_t>(its.g), std::bit_cast<uint32_t>(its.b), std::bit_cast<uint32_t>(its.a));
        }
        std::puts(".");
        std::fflush(stdout);
    }
    game_entities().m_first_player = game_entities().m_second_player = {};
}

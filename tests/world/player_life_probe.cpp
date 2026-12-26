// Samus's life part on the requests of tests/world/player_life.py, which has the original's side. stdin: a command to a line; stdout: what happened, the part, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/triggered_action.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t tags = 0;                               // of the action at play, as bits
float number(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Told : CPlayerLifeComponent {
    void lost_all(float before, const Hit&) override { std::printf("lost all of %x\n", bits(before)); }
    void died(State, const Hit* hit) override { m_alive_for = m_dead_for = 0, std::printf("dies %d\n", hit->m_without_action); }
    void came_alive(State before) override { std::printf("alive %d\n", int(before)), CPlayerLifeComponent::came_alive(before); }
    void react(Hit&) override { std::puts("reacts"); }
    void turn_to(Hit&, bool always) override { std::printf("turns %d\n", always); }
};
struct Moves : CSamusMovement {
    void stop(bool starts_action) override { std::printf("stops %d\n", starts_action); }
    void ground_changed() override { std::puts("ground"); }
    void air_changed() override { std::puts("air"); }
};
struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return number(next()); }
};
// Whether a random number was drawn since the seed 1.
void begin_draws() { crt::seed_random(1); }
void say_draws() {
    const auto next = crt::random();
    crt::seed_random(1);
    if (next != crt::random()) std::puts("draws");
}

}  // namespace

// In place of the game's, which would need an animation.
bool msr::game::action_has(const CEntity&, const char* tag) {
    static const char* const kTags[] = {"Ignore Impact", "Ignore Reaction", "Ignore Rotate To Damage", "Climbing", "Ignore Damage", "Ignore Death"};
    for (int i = 0; i < 6; ++i)
        if (std::string(tag) == kTags[i]) return tags >> i & 1;
    return false;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CTunablePlayerLifeComponent& numbers = CTunablePlayerLifeComponent::s_tunable;
    numbers.varia_suit_damage_factor = 0.75f, numbers.gravity_suit_damage_factor = 0.5f, numbers.fusion_damage_factor = 2, numbers.hard_mode_damage_factor = 1.5f;
    const StringId kItems[] = {StringId("ITEM_CURRENT_LIFE"), StringId("ITEM_MAX_LIFE"), StringId("ITEM_VARIA_SUIT"), StringId("ITEM_GRAVITY_SUIT")};
    CEntity entity, other;
    Moves moves;
    moves.entity = &entity;
    Told other_life;
    std::unique_ptr<Told> part;
    std::unique_ptr<CInventoryComponent> items;
    TriggeredAction action;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {
            part = std::make_unique<Told>();
            part->entity = &entity, entity.ways[size_t(Way::kLife)] = part.get();
            action = TriggeredAction();
            action.m_since = 0;                  // as the test's room for the original's is
        } else if (what == "around") {
            const uint32_t how = words.next();
            items = std::make_unique<CInventoryComponent>();
            for (int i = 0; i < 4; ++i)
                if (const float amount = words.real(); how >> i & 1) items->set(kItems[i], amount);
            tags = words.next();
            entity.ways[size_t(Way::kInventory)] = how & 16 ? items.get() : nullptr;
            for (const Way way : {Way::kMovement, Way::kPlayerMovement, Way::kSamusMovement}) entity.ways[size_t(way)] = how & 32 ? &moves : nullptr;
            moves.speed = {1, 2, 3}, moves.in_air = how & 64, moves.on_ground = how & 128;
            g_game->m_fusion = how & 256, g_game->m_hard = how & 512;
            other.ways[size_t(Way::kLife)] = how & 1024 ? &other_life : nullptr;
            other_life.m_state = how & 2048 ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
        } else if (what == "poke") {
            Told& p = *part;
            p.m_most = words.real(), p.m_life = words.real(), p.m3C = words.real(), p.m_keeps_last = words.next(), p.m44 = words.real(), p.m_cannot_be_hurt = words.next();
            p.m_not_hurt_for = words.real(), p.m_only_reacts = words.next(), p.m_state = CLifeComponent::State(words.next()), p.m_safe_for = words.real(), p.m_reset_left = words.real();
        } else if (what == "hit") {
            const uint32_t how = words.next();
            Hit hit;
            hit.m_damage = words.real(), hit.m_kinds = words.next();
            hit.m_by = how & 16 ? &other : nullptr;
            hit.m_always_reacts = how & 1, hit.m_whatever = how & 2, hit.m_without_reaction = how & 4, hit.m_without_turn = how & 8, hit.m_without_action = how & 32;
            hit.m_contact.m_says = words.next(), hit.m_contact.m_at = {words.real(), 5, 6};
            begin_draws();
            const HitResult result = part->hit(hit);
            say_draws();
            std::printf("answers %d %x\n", int(result), bits(hit.m_damage));
        } else if (what == "trigger") {
            g_game->m_game_time = words.real();
            const uint32_t how = words.next();
            action.m_of = &other;
            action.m_kills = how & 1, action.m_no_impact = how & 2, action.m_dies_by_action = how & 4, action.m_keeps_speed = how & 8, action.m_whatever = how & 16, action.m_grows = how & 32;
            action.m_damage = words.real(), action.m_first_damage = words.real(), action.m_grows_for = words.real(), action.m_kinds = words.next();
            if (const uint32_t since = words.next()) action.m_since = number(since);
            begin_draws();
            action.carry_out(entity);
            say_draws();
            std::printf("answers %x\n", bits(action.m_since));
        } else if (what == "life") {
            part->set_life(words.real(), true);
        } else if (what == "most") {
            part->set_most(words.real());
        } else if (what == "step") {
            part->step(words.real());
        } else if (what == "die") {
            part->die(words.next(), false);
        } else if (what == "reset") {
            part->player_is_reset(g_game->m_board);
        } else if (what == "level") {
            part->level_changed();
        } else if (what == "ends") {
            part->input_ends();
        } else if (what == "plays") {
            part->begins_to_play(nullptr);
        } else if (what == "lets") {
            std::printf("answers %d\n", int(part->lets_through(words.next())));
        } else if (what == "tanks") {
            FunctionCall call;
            call.function = StringId("CurrentTanks");
            const int32_t answer = part->call(call);
            int32_t tanks = 0;
            call.arguments.move_to(0);
            call.arguments.read(&tanks, sizeof tanks);
            const auto* const each = reinterpret_cast<const uint8_t*>(&tanks);
            std::printf("answers %d %02x%02x%02x%02x\n", answer, each[0], each[1], each[2], each[3]);
        }
        const Told& p = *part;
        std::printf("part %x %x %x %d %x %d %x %d %d %x %x %x %x %x %x %x %x %x %x\n", bits(p.m_most), bits(p.m_life), bits(p.m3C), p.m_keeps_last, bits(p.m44), p.m_cannot_be_hurt, bits(p.m_not_hurt_for),
                    p.m_only_reacts, int(p.m_state), bits(p.m_alive_for), bits(p.m_dead_for), bits(p.m_hit_at.x), bits(p.m_hit_at.y), bits(p.m_hit_at.z), bits(p.m_safe_for), bits(p.m_tank),
                    uint32_t(p.m_most_tanks), uint32_t(p.m_tanks), bits(p.m_reset_left));
        std::printf("speed %x %x %x", bits(moves.speed.x), bits(moves.speed.y), bits(moves.speed.z));
        for (int i = 0; i < 2; ++i)
            if (items && items->knows(kItems[i])) std::printf(" %x", bits(items->amount(kItems[i])));
            else std::printf(" -");
        std::puts("\n.");
        std::fflush(stdout);
    }
    std::_Exit(0);                               // the parts lie on the stack
}

// Samus's life part on the requests of tests/world/player_life.py, which has the original's side. stdin: a command to a line; stdout: what happened, the part, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "effects_noted.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/ability_component.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/player_life.h"
#include "game/world/samus_model.h"
#include "game/world/samus_movement.h"
#include "game/world/triggered_action.h"
#include "panels_noted.h"
#include "sounds_noted.h"
#include "tanks_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t tags = 0;                               // of the action at play, as bits
float number(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Told : CPlayerLifeComponent {
    void lost_all(float before, const Hit& hit) override { std::printf("lost all of %x\n", bits(before)), CPlayerLifeComponent::lost_all(before, hit); }
    void died(State before, const Hit* hit) override { std::printf("died %d %d %d\n", int(before), !hit->m_by, hit->m_without_action), CPlayerLifeComponent::died(before, hit); }
    void came_alive(State before) override { std::printf("alive %d\n", int(before)), CPlayerLifeComponent::came_alive(before); }
    void play(const StringId& action, float seconds, uint32_t flags) override { std::printf("plays %s %x %x 0\n", action.c_str(), bits(seconds), flags); }
    void tell_scripts(const char* function) override { std::printf("tells %s s %s\n", function, entity->name.c_str()); }
    bool begin_end() override { return ingame; }
    bool ingame = false;
};
// Who hits her, and may be hit back.
struct Other : Told {
    HitResult hit(Hit& by) override {
        const Contact& at = by.m_contact;
        std::printf("struck %x %x %d %x %x %x %x %x %x %x %d %d %d\n", bits(by.m_damage), by.m_kinds, by.m_strength, at.m_says, bits(at.m_at.x), bits(at.m_at.y), bits(at.m_at.z), bits(at.m_toward.x), bits(at.m_toward.y),
                    bits(at.m_toward.z), by.m_by == who, by.m_touched == box, by.m_by_collider ? 1 : 0);
        return answers;
    }
    const CEntity* who = nullptr;
    const Collider* box = nullptr;
    HitResult answers{};
};
constexpr const char* kMaterials[] = {"MP_SamusMtl00_00", "MP_SamusMtl00_01", "MP_SamusMtl00_02", "MP_SamusMtl00_11", "MP_SamusMtl00_12", "MP_SamusMtl00_21", "MP_SamusMtl00_22", "MP_SamusMtl00_31"};
struct Looks : CSamusModelUpdaterComponent {     // a model of her suit's materials
    resource::ModelMaterial of[8]{};
    DrawnModel drawn;
    Looks() {
        auto* const object = new ModelObject;
        for (int i = 0; i < 8; ++i) {
            of[i].name = kMaterials[i];
            Material& each = object->m_materials.emplace_back();
            each.m_from = &of[i];
            for (int which = 0; which < 3; ++which) each.m_mix[which] = of[i].colors.mix[which];
        }
        drawn.m_drawn = object;
    }
    DrawnModel* drawn_model() override { return &drawn; }
    void say() {                                 // the first one's two colors, if all have the same
        bool same = true;
        const auto& all = drawn.model()->m_materials;
        for (const Material& each : all)
            for (int which : {1, 2}) same &= std::equal(each.m_mix[which], each.m_mix[which] + 4, all[0].m_mix[which]);
        std::printf("%s", same ? "colors" : "not all alike:");
        for (int which : {1, 2})
            for (int i = 0; i < 4; ++i) std::printf(" %x", bits(all[0].m_mix[which][i]));
        std::puts("");
    }
    void clear() {
        for (Material& each : drawn.model()->m_materials)
            for (int which : {1, 2}) std::fill_n(const_cast<float*>(each.m_mix[which]), 4, 0.0f);
    }
};
struct Moves : CSamusMovement {
    void stop(bool starts_action) override { std::printf("stops %d\n", starts_action); }
    void ground_changed() override { std::puts("ground"); }
    void air_changed() override { std::puts("air"); }
    void lives_again() override { std::puts("lives again"); }
    void dies() override { std::puts("is dead"); }
    bool keeps_its_angles() const override { return keeps; }
    bool keeps = false;
};
struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return number(next()); }
};
// How many random numbers were drawn since the seed, which is another each time.
uint32_t g_seed = 0;
void begin_draws() { crt::seed_random(g_seed = g_seed % 8 + 1); }
void say_draws() {
    const auto next = crt::random();
    crt::seed_random(g_seed);
    for (int count = 0; count < 9; ++count)
        if (crt::random() == next) {
            if (count) std::printf("draws %d\n", count);
            return;
        }
}

}  // namespace

// In place of the game's, which would need an animation.
bool msr::game::action_has(const CEntity&, const char* tag) {
    static const char* const kTags[] = {"Ignore Impact", "Ignore Reaction", "Ignore Rotate To Damage", "Climbing", "Ignore Damage", "Ignore Death", "Melee Damage", "Attack", "Convert To Mb On Damage"};
    for (int i = 0; i < 9; ++i)
        if (std::string(tag) == kTags[i]) return tags >> i & 1;
    return false;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char* name) { return std::string(name) == "crouch2mb" && tags >> 9 & 1; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    SoundsNoted sounds;
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    static int32_t who[] = {1, 2};
    static Listeners<>::Listener hears[2];
    for (int i = 0; i < 2; ++i) {
        hears[i] = {&who[i], [](void* its) { return std::printf("hears %d\n", *static_cast<int32_t*>(its)) > 0; }};
        g_game->m_life_listeners.add(hears[i]);
    }
    static const Listeners<bool>::Listener told{nullptr, [](void*, bool without_reaction) { return std::printf("told of the hit %d\n", without_reaction) > 0; }};
    g_game->m_hit_listeners.add(told);
    CTunablePlayerLifeComponent& numbers = CTunablePlayerLifeComponent::s_tunable;
    numbers.varia_suit_damage_factor = 0.75f, numbers.gravity_suit_damage_factor = 0.5f, numbers.fusion_damage_factor = 2, numbers.hard_mode_damage_factor = 1.5f, numbers.morph_impulse_default_damage = 100;
    const StringId kItems[] = {StringId("ITEM_CURRENT_LIFE"), StringId("ITEM_MAX_LIFE"), StringId("ITEM_VARIA_SUIT"), StringId("ITEM_GRAVITY_SUIT")};
    CEntity entity, other;
    entity.name = StringId("Samus");
    CCharClassComponent settings;
    CAbilityComponent melee;
    CCharClassAbilityComponent of_melee;
    of_melee.name = StringId("ABILITY"), melee.entity = &entity, melee.settings = &of_melee;
    entity.parts.append(&melee);
    game_entities().m_first_player = EntityHandle(&entity);
    game_entities().m_player_is_stepping = true;             // she becomes the ball when that is over
    Moves moves;
    static CInputComponent input;
    input.entity = &entity;
    input.ignore_all(true, false), input.m_ignores_all = false;   // it has told her parts already that she hears nothing: input_part.py compares that
    moves.entity = &entity;
    Other other_life;
    static Looks looks, others_looks;
    static CAnimationComponent animation;
    static CAimComponent aim;
    aim.entity = &entity;
    static CGunComponent gun;
    static CPowerBeamGun beam;
    Collider box;
    box.m_bounds_are_old = false;
    other_life.who = &entity, other_life.box = &box;
    CCharClass trigger, no_trigger;
    trigger.name = StringId("collidertrigger"), no_trigger.name = StringId("other");
    std::unique_ptr<Told> part;
    std::unique_ptr<CInventoryComponent> items;
    TriggeredAction action;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {
            part = std::make_unique<Told>();
            take_tanks(0, 0, 0, 0, 0);
            begin_panels();
            part->entity = &entity, part->settings = &settings, entity.ways[size_t(Way::kLife)] = part.get();
            action = TriggeredAction();
            action.m_since = 0;                  // as the test's room for the original's is
            looks.clear(), others_looks.clear();
            entity.place.take_angles({0, 0, 0}), gun.mAC = false;
            entity.ways[size_t(Way::kAnimation)] = &animation, entity.ways[size_t(Way::kAudio)] = &sounds;
            for (const Way way : {Way::kAim, Way::kGun, Way::kModelUpdater}) entity.ways[size_t(way)] = nullptr;
        } else if (what == "around") {
            const uint32_t how = words.next();
            items = std::make_unique<CInventoryComponent>();
            for (int i = 0; i < 4; ++i)
                if (const float amount = words.real(); how >> i & 1) items->set(kItems[i], amount);
            tags = words.next();
            entity.ways[size_t(Way::kInventory)] = how & 16 ? items.get() : nullptr;
            for (const Way way : {Way::kMovement, Way::kPlayerMovement, Way::kSamusMovement, Way::kMorphBallMovement})
                entity.ways[size_t(way)] = how & 32 && way != (how & 4096 ? Way::kSamusMovement : Way::kMorphBallMovement) ? &moves : nullptr;
            input.m_ignored.to_right = how & 8192, input.m_ignored.to_left = how & 16384;
            entity.ways[size_t(Way::kInput)] = how & 32 ? &input : nullptr;
            moves.speed = {1, 2, 3}, moves.in_air = how & 64, moves.on_ground = how & 128;
            g_game->m_fusion = how & 256, g_game->m_hard = how & 512;
            other.ways[size_t(Way::kLife)] = how & 1024 ? &other_life : nullptr;
            other_life.m_state = how & 2048 ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
        } else if (what == "scene") {
            const uint32_t how = words.next();
            const float x = words.real(), y = words.real();
            other.actor_class = how & 1 ? &trigger : &no_trigger;
            other.place.put_at({x, y, 0});
            moves.keeps = how & 2;
            entity.ways[size_t(Way::kAim)] = how & 4 ? &aim : nullptr;
            entity.ways[size_t(Way::kGun)] = how & 4 ? &gun : nullptr;
            gun.mAC = true;
            entity.ways[size_t(Way::kModelUpdater)] = how & 8 ? &looks : nullptr;
            other.ways[size_t(Way::kModelUpdater)] = how & 64 ? &others_looks : nullptr;
            part->m_hurt_action = StringId(how & 16 ? "hurt" : ""), part->m_hard_action = StringId(how & 32 ? "hard" : ""), part->m_death_action = StringId(how & 256 ? "dead" : "");
            part->ingame = how & 128;
            part->m_hard_effect = StringId(how & 512 ? "burst" : ""), entity.drift_factor = how & 1024 ? 0.4f : 1.0f;
            entity.place.take_angles({0, words.real(), 0});
            box.m_bounds.least.x = words.real(), box.m_bounds.most.x = words.real();
            for (float* const each : {&moves.m_impact_x, &moves.m_impact_y, &moves.m_impact_air_y, &moves.m_hard_impact_x, &moves.m_hard_impact_y, &moves.m_hard_impact_air_y}) *each = words.real();
        } else if (what == "hers") {
            const uint32_t those = words.next();
            const float life = words.real(), energy = words.real(), missiles = words.real(), supers = words.real();
            take_tanks(those, life, energy, missiles, supers);
        } else if (what == "boost") {
            part->m_hurts_in_flight = words.next();
            other_life.answers = HitResult(words.next());
            box.set_layers(uint16_t(words.next()));
        } else if (what == "flash") {
            part->m_flash_left = words.real(), part->m_red_left = words.real(), part->m_flash_since = words.real();
            part->m_flash = CPlayerLifeComponent::Flash(words.next());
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
            hit.m_contact.m_says = words.next(), hit.m_contact.m_at = {words.real(), 5, 6}, hit.m_contact.m_toward = {0.6f, -0.8f, 0.25f};
            hit.m_strength = int32_t(words.next());
            hit.m_action = StringId(how & 64 ? "own" : ""), hit.m_turns_to_collider = how & 128, hit.m_by_collider = how & 256 ? &box : nullptr;
            begin_draws();
            melee.m_begun = true;                // a blow goes on; it ends when it answers
            other.ways[size_t(Way::kAnimation)] = &animation;
            CFrozenComponent ice;
            ice.m_state = how & 1024 ? CFrozenComponent::State::kFrozen : CFrozenComponent::State::kNot;
            other.ways[size_t(Way::kFrozen)] = how & 512 ? &ice : nullptr;
            gun.m_gun_waits = StringId("grapplebeam");   // which is how the original's name for it is seen
            gun.m_gun = &beam, gun.entity = &entity;
            const HitResult result = part->hit(hit);
            gun.m_gun = nullptr, gun.entity = nullptr;
            const std::string gun_ends = "ends  3e800000\n";   // its sounds as she dies, which aren't compared
            for (size_t at; (at = sounds_asked.find(gun_ends)) != std::string::npos;) sounds_asked.erase(at, gun_ends.size());
            if (!melee.m_begun) std::puts("strikes back");
            other.ways[size_t(Way::kAnimation)] = other.ways[size_t(Way::kFrozen)] = nullptr;
            say_draws();
            say_effects();
            say_sounds();
            std::printf("answers %d %x %d%s\n", int(result), bits(hit.m_damage), hit.m_turned, gun.m_gun_waits.empty() ? " no more grapplebeam" : "");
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
            say_effects();
            say_sounds();
            std::printf("answers %x\n", bits(action.m_since));
        } else if (what == "flashes") {
            const float seconds = words.real();
            part->flash(CPlayerLifeComponent::Flash(words.next()), seconds);
        } else if (what == "life") {
            const float life = words.real();
            part->set_life(life, words.next());
        } else if (what == "most") {
            part->set_most(words.real());
        } else if (what == "step") {
            part->step(words.real());
        } else if (what == "die") {
            part->die(words.next(), false);
        } else if (what == "reset") {
            CComponent* const aims = std::exchange(entity.ways[size_t(Way::kAim)], nullptr);
            CComponent* const animated = std::exchange(entity.ways[size_t(Way::kAnimation)], nullptr);
            part->player_is_reset(g_game->m_board);
            entity.ways[size_t(Way::kAim)] = aims, entity.ways[size_t(Way::kAnimation)] = animated;
        } else if (what == "renew") {
            part->renew();
        } else if (what == "level") {
            part->level_changed();
        } else if (what == "ends") {
            part->input_ends();
        } else if (what == "plays") {
            part->begins_to_play(words.next() ? &other : nullptr);
        } else if (what == "lets") {
            std::printf("answers %d\n", int(part->lets_through(words.next(), nullptr)));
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
        std::printf("part %x %x %x %d %x %d %x %d %d %x %x %x %x %x %x %x %x %x %x %x %x %x %x\n", bits(p.m_most), bits(p.m_life), bits(p.m3C), p.m_keeps_last, bits(p.m44), p.m_cannot_be_hurt, bits(p.m_not_hurt_for),
                    p.m_only_reacts, int(p.m_state), bits(p.m_alive_for), bits(p.m_dead_for), bits(p.m_hit_at.x), bits(p.m_hit_at.y), bits(p.m_hit_at.z), bits(p.m_safe_for), bits(p.m_tank),
                    uint32_t(p.m_most_tanks), uint32_t(p.m_tanks), bits(p.m_reset_left), bits(p.m_flash_left), bits(p.m_red_left), bits(p.m_flash_since), uint32_t(p.m_flash));
        std::printf("looks %x %d %d\n", bits(entity.place.angles().y), moves.in_air, gun.mAC);
        looks.say(), others_looks.say();
        std::printf("speed %x %x %x", bits(moves.speed.x), bits(moves.speed.y), bits(moves.speed.z));
        for (int i = 0; i < 2; ++i)
            if (items && items->knows(kItems[i])) std::printf(" %x", bits(items->amount(kItems[i])));
            else std::printf(" -");
        std::printf("\nball %d", g_game->m_change == PlayerChange::kToBall ? 1 + g_game->m_change_to_place + 2 * g_game->m_change_is_forced : 0);
        g_game->m_change = PlayerChange::kNone, g_game->m_change_is_forced = false;
        std::printf("\nignores %d\n", std::exchange(input.m_ignores_all, false));
        say_panels();
        say_tanks();
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);                               // the parts lie on the stack
}

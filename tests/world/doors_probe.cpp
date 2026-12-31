// The life part of a door, or an entity's colliders, on the requests of tests/world/doors.py, which has the original's side. stdin: a command to a line; stdout: what
// happened, the part, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "lauxlib.h"
#include "lua.h"

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shared_effects.h"
#include "game/lua/script_garbage.h"
#include "game/tunables/world_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/actor_class_parts.h"
#include "game/world/character_movement.h"
#include "game/world/collision_component.h"
#include "game/world/cutscene.h"
#include "game/world/door_life.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

std::string plays;                               // the action of the door, or nothing
const ActionCall::Span* in_frame;                // and as "Freeze In Frame"
const ActionCall::Span* says_now;                // what the action has as "Modify Collider State"
bool takes_out;                                  // and whether it has "Disable Colliders"

float number(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

HeldEffect* last_taken[2];                       // for a shut door and for an open one

struct Player : CCharacterMovement {
    Collider hers;
    Player() { hers.m_bounds_are_old = false; }
};

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return number(next()); }
    std::string text() {
        std::string its;
        std::getline(line >> std::ws, its, ' ');
        return its == "+" ? "" : its;
    }
};

class Door {
 public:
    Door() {
        m_entity.name = StringId("Door001"), m_entity.actor_class = &m_class;
        m_shield.name = StringId("LE_Shield");
        m_bomb.actor_class = &m_bombs, m_bombs.name = StringId("powerbomb");
        m_entity.on = true;
        game_entities().m_idle.add(m_shield.name, &m_shield);
        m_colliders.m_rows.emplace_back().m_name = StringId("door");
        m_colliders.m_rows[0].m_collider = std::make_unique<Collider>();
        m_colliders.m_rows[0].m_collider->m_bounds_are_old = false;
        m_colliders.entity = &m_entity, m_entity.ways[size_t(Way::kCollision)] = &m_colliders;
        m_player.ways[size_t(Way::kMovement)] = &m_moves, m_moves.entity = &m_player;
        m_part.entity = &m_entity, m_part.settings = &m_settings;
        m_entity.ways[size_t(Way::kAudio)] = &m_sounds;
        m_effects.entity = &m_entity, m_entity.ways[size_t(Way::kFX)] = &m_effects;
        auto* const object = new ModelObject;
        Material& glows = object->m_materials.emplace_back();
        m_of.name = "MP_FlowAdditiveAlphaClipMtl00_01";
        glows.m_from = &m_of;
        for (int which = 0; which < 3; ++which) glows.m_mix[which] = m_of.colors.mix[which];
        m_held.m_object.m_item->m_drawn = object, m_held.m_object.m_shown = true;
        m_model.m_held = &m_held, m_entity.ways[size_t(Way::kModelUpdater)] = &m_model;
        plays.clear();
    }
    ~Door() { g_cutscenes.end(), game_entities().m_player = {}, game_entities().m_idle.remove(m_shield.name); }

    void obey(const std::string& what, Words& given) {
        static const StringId kOpened("entity_Door001_open");
        Blackboard& board = g_game->m_board;
        // Only as the door begins is it asked whether it was opened, and it isn't kept then.
        const bool asks = what == "begin" || what == "reset";
        NamedValues& kept = board.section(section_of_level()).values;
        kept.~NamedValues(), new (&kept) NamedValues;
        if (asks && m_was_opened < 2) board.set(section_of_level(), kOpened, m_was_opened == 1);
        if (what == "around") {
            m_entity.place.put_at({given.real(), 0, 0});
            m_entity.place.put_at({m_entity.place.place().x, given.real(), 0});
            const float x = given.real();
            m_player.place.put_at({x, given.real(), 0});
            const float wide = given.real(), high = given.real(), door_wide = given.real();
            m_moves.hers.m_bounds = {{0, 0}, {wide, high}};
            m_colliders.m_rows[0].m_collider->m_bounds = {{0, 0}, {door_wide, given.real()}};
            const std::string action = given.text();
            plays = action == "-" ? "" : action;
            m_was_opened = given.next();
            m_shield.seconds_left = given.real();
            m_class.mE8 = given.real();
            m_entity.drift_factor = 1;
            const uint32_t how = given.next();
            game_entities().m_player = EntityHandle(how & 1 ? &m_player : nullptr);
            m_moves.m_usual = how & 2 ? &m_moves.hers : nullptr;
            m_player.ways[size_t(Way::kInventory)] = how & 4 ? &m_items : nullptr;
            m_items.set(StringId("ITEM_WEAPON_CHARGE_BEAM"), how & 8 ? 1.0f : 0.0f);
            if (cutscene_is_playing() != bool(how & 16)) {
                g_cutscenes.end();
                game_entities().m_player = {};
                if (how & 16) g_cutscenes.start([](const String&, Take&) { return true; }), g_cutscenes.launch(String("one"));
                game_entities().m_player = EntityHandle(how & 1 ? &m_player : nullptr);
            }
        } else if (what == "looks") {                // the colors that it has now, and none changes
            for (uint32_t which = 0; which < 3; ++which) {
                float color[4];
                for (float& each : color) each = given.real();
                m_held.m_object.m_item->set_mix_color(0, which, color);
            }
        } else if (what == "level" || what == "sides") {
            MemoryStream stream;
            const auto write_text = [&stream, &given] {
                const std::string text = given.text();
                stream.write(text == "-" ? "" : text.c_str(), text == "-" ? 1 : uint32_t(text.size() + 1));
            };
            if (what == "level") {
                const float least = given.real(), beyond = given.real();
                const uint8_t overcharged = uint8_t(given.next());
                stream.write(&least, 4), stream.write(&beyond, 4), stream.write(&overcharged, 1);
                write_text();
                for (int i = 0; i < 2; ++i) {
                    const uint32_t glow = given.next();
                    stream.write(&glow, 4);
                }
                stream.move_to(0);
                m_part.set_scenario_params(stream);
                for (const char* const name : {"areafx", "areaopenfx"})
                    if (const HeldEffect* const its = m_effects.effect(StringId(name)); its && its == last_taken[name[4] == 'o']) {
                        const Vector3 at = its->m_object.m_place.place(), size = its->m_object.m_place.scale();
                        std::printf("holds %s %x %x %x size %x %x %x\n", name, bits(at.x), bits(at.y), bits(at.z), bits(size.x), bits(size.y), bits(size.z));
                    }
            } else {
                for (int i = 0; i < 4; ++i) write_text();
                stream.move_to(0);
                call_function(m_part, StringId("SetInteractionParams"), stream);
            }
        } else if (what == "pre_begin") m_part.pre_begin_play();
        else if (what == "begin") m_part.begin_play();
        else if (what == "renew") m_part.renew();
        else if (what == "entered") m_part.entered(m_scenario);
        else if (what == "left") m_part.left(m_scenario);
        else if (what == "reset") m_part.player_is_reset(board);
        else if (what == "step") m_part.step(given.real());
        else if (what == "close" || what == "safe") {
            const auto answer = CDoorLifeComponent::s_class.function(StringId(what == "close" ? "CloseDoor" : "CanBeClosedSafely"))->call(m_part, nullptr);
            if (what == "safe") std::printf("answers %d\n", std::get<bool>(*answer));
        } else if (what == "lock" || what == "lock_at_once") std::printf("locks %d\n", m_part.lock(what != "lock"));
        else if (what == "unlock") std::printf("unlocks %d\n", m_part.unlock());
        else if (what == "script_locks") CDoorLifeComponent::s_class.function(StringId("LockDoor"))->call(m_part, nullptr);
        else if (what == "hit") {
            const uint32_t how = given.next();
            m_entity.on = how & 1, m_part.is_enabled = how & 2, m_entity.waits_for_group = how & 4, m_part.m_cannot_be_hurt = how & 8;
            m_part.m_not_hurt_for = given.real();
            Hit hit;
            hit.m_kinds = given.next(), hit.m_contact.m_says = given.next();
            hit.m_contact.m_toward.x = given.real(), hit.m_contact.m_normal.x = given.real(), hit.m_contact.m_normal.y = given.real();
            hit.m_by = how & 16 ? &m_bomb : &m_player;
            const Vector3 before = hit.m_by->place.place();
            hit.m_by->place.put_at({given.real(), 0, 0});
            std::printf("answers %d\n", int(m_part.hit(hit)));
            hit.m_by->place.put_at(before);
        }
        if (bool now; !asks && board.get(section_of_level(), kOpened, &now)) std::printf("keeps entity_Door001_open %d\n", now), m_was_opened = now;
        if (bool now; !asks && board.get(section_of_level(), StringId("entity_Door001_dead"), &now)) std::printf("keeps entity_Door001_dead %d\n", now);
    }
    void show() const {
        say_sounds();
        const CDoorLifeComponent& p = m_part;
        std::printf("door %x %x %d %d %d %x %d %x %x %x %x %x %x %x %x %x %x %x %d %x %s\n", bits(p.m_least_open), bits(p.m_closes_beyond), p.m_overcharged, p.m_shield.get() != nullptr, int(p.state()),
                    int(p.m_wanted), p.m_steps_state, bits(p.m_open_for), p.m_opens_from_left, p.m_opens_from_right, p.m_later_from_left, p.m_later_from_right, p.m_open_to, bits(p.m_middle.x),
                    bits(p.m_middle.y), bits(p.m_size.x), bits(p.m_size.y), bits(p.m_unlocks_in), p.m_locks_after_her, bits(m_entity.drift_factor), plays.empty() ? "-" : plays.c_str());
        std::printf("light %d %d %x %x %x %d %x", p.m_pales, p.m_was_seen_open, bits(p.m_light_speed), bits(p.m_light_waits), bits(p.m_light), p.m_is_red, bits(p.m_flash_left));
        for (const auto* const colors : {&p.m_flash, &p.m_colors})
            for (const auto& each : colors->of)
                for (const float number : each) std::printf(" %x", bits(number));
        const DrawnModel& drawn = *m_held.m_object.m_item;
        for (const float* const each : drawn.model()->m_materials[0].m_mix)
            for (int i = 0; i < 4; ++i) std::printf(" %x", bits(each[i]));
        for (uint32_t i = 0; i < 3 * drawn.m_change_count; ++i) {      // by the color's number
            const MixChange& each = drawn.m_changes[i % drawn.m_change_count];
            if (each.m_which == i / drawn.m_change_count) std::printf(" change %u %x %x %x %x %x", each.m_which, bits(each.m_to[0]), bits(each.m_to[1]), bits(each.m_to[2]), bits(each.m_to[3]), bits(each.m_seconds));
        }
        std::puts("");
    }

 private:
    CCharClass m_class, m_bombs;
    CCharClassItemLifeComponent m_settings;
    CCollisionComponent m_colliders;
    Player m_moves;
    CInventoryComponent m_items;
    CModelUpdaterComponent& m_model = *new CModelUpdaterComponent;
    HeldModel& m_held = *new HeldModel;
    resource::ModelMaterial& m_of = *new resource::ModelMaterial{};
    SoundsNoted m_sounds;
    CFXComponent& m_effects = *new CFXComponent;
    CDoorLifeComponent m_part;
    ScenarioEntities& m_scenario = *static_cast<ScenarioEntities*>(std::calloc(1, 0x4000));   // which it doesn't look at
    CEntity &m_entity = *new CEntity, &m_player = *new CEntity, &m_bomb = *new CEntity, &m_shield = *new CEntity;
    uint32_t m_was_opened = 2;                   // whether the blackboard has it as opened; 2: it doesn't say
};

class Colliders {
 public:
    Colliders() {
        m_part.entity = &m_entity, m_part.settings = &m_settings;
        m_entity.ways[size_t(Way::kAnimation)] = &m_acts;
        m_entity.ways[size_t(Way::kFrozen)] = &m_ice;
        says_now = in_frame = nullptr, takes_out = false;
    }
    void obey(const std::string& what, Words& given) {
        if (what == "rows") {
            for (std::string each = given.text(); !each.empty(); each = given.text()) {
                const size_t end = each.find('/');
                ColliderRow& row = m_part.m_rows.emplace_back();
                row.m_kind = StringId(each.substr(0, end).c_str());
                row.m_layers = uint16_t(std::stoul(each.substr(end + 1), nullptr, 16));
                row.m_collider = std::make_unique<Collider>();
                row.m_collider->m_layers = row.m_layers;
            }
        } else if (what == "tag") {
            static constexpr const char* kNames[] = {"Colliders Enabled", "Layers Enabled", "Colliders Disabled", "Layers Disabled",
                                                     "Colliders Enabled (2)", "Layers Enabled (2)", "Colliders Disabled (2)", "Layers Disabled (2)"};
            auto& tag = m_tags.emplace_back(std::make_unique<ActionCall::Span>());
            tag->arguments = std::make_unique<NamedValues>();
            for (const char* const name : kNames) {
                std::string text = given.text();
                for (char& each : text) if (each == '~') each = ' ';
                tag->arguments->set(name_hash(name), text.c_str());
            }
        } else if (what == "says") {
            const uint32_t which = given.next();
            says_now = which ? m_tags[which - 1].get() : nullptr;
            takes_out = given.next();
            const uint32_t frame = given.next();
            in_frame = frame ? m_tags[frame - 1].get() : nullptr;
            m_ice.m_state = static_cast<CFrozenComponent::State>(given.next());
        } else if (what == "more") {
            Collider& its = *m_part.m_rows[given.next()].m_collider;
            its.set_layers(uint16_t(given.next()));
        } else if (what == "step") m_part.step(1.0f / 30);
        else if (what == "renew") m_part.renew();
        else if (what == "on") m_part.turned_on();
        else if (what == "off") m_part.turned_off();
    }
    void show() const {
        std::printf("colliders");
        for (const ColliderRow& row : m_part.m_rows) std::printf(" %x", row.m_collider->m_layers);
        std::printf(" in %d was %d %d says %d\n", m_part.m_in_space, m_part.m_was_in_space, m_part.m_action_takes_out, m_part.m_action_says != nullptr);
    }

 private:
    CCharClassCollisionComponent m_settings;
    CEntity& m_entity = *new CEntity;
    CComponent m_acts;
    CFrozenComponent m_ice;
    std::vector<std::unique_ptr<ActionCall::Span>> m_tags;
    CCollisionComponent m_part;
};

}  // namespace

// In place of src/game/graphics/shared_effects.cpp, whose effects need a renderer.
namespace msr::game {
EffectPool::~EffectPool() = default;
SharedEffects::~SharedEffects() = default;
void SharedEffects::make_ahead(const StringId& name, uint32_t count, bool more) { std::printf("ahead %s %u %d\n", name.c_str(), count, more); }
void SharedEffects::drop(const StringId&) {}
void SharedEffects::step() {}
void SharedEffects::end_all() {}
HeldEffect* SharedEffects::fire(const StringId&, const Vector3&, const Vector3&, float, const Vector3&) { return nullptr; }
HeldEffect* SharedEffects::take(const StringId& name, bool made_ahead, EffectKind kind) {
    std::printf("takes %s %d %d\n", name.c_str(), made_ahead, int(kind));
    HeldEffect* const its = new HeldEffect;
    its->m_marks = kNoPass;
    return last_taken[std::string(name.c_str()).find("open") != std::string::npos] = its;
}
HeldEffect* SharedEffects::make_cover(const StringId&, bool) { return nullptr; }
HeldEffect* SharedEffects::hurt_cover() { return nullptr; }
HeldEffect* SharedEffects::struck_cover() { return nullptr; }
HeldEffect* SharedEffects::loss_cover(bool) { return nullptr; }
void SharedEffects::let_fly(HeldEffect*) {}
void SharedEffects::give_back(HeldEffect*) {}
void SharedEffects::begin(HeldEffect*) {}
void tint(HeldEffect*, const float (&)[4]) {}
SharedEffects& shared_effects() {
    static SharedEffects effects;
    return effects;
}
void end_shared_effects() {}
}  // namespace msr::game

// In place of the game's, which would need an animation.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* tag) { return std::string(tag) == "Modify Collider State" ? says_now : std::string(tag) == "Freeze In Frame" ? in_frame : nullptr; }
bool msr::game::action_has(const CEntity&, const char* tag) { return takes_out && std::string(tag) == "Disable Colliders"; }
bool msr::game::plays_action(const CEntity&, const char* name) { return plays == name; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return plays = name, std::printf("starts %s %x\n", name, flags), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity& entity, const char* name) { start_action(entity, name), std::puts("at its end"); }
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    listen_to_sounds();
    lua::g_state = luaL_newstate();                  // without scripts, so nobody hears of a cutscene
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    CTunableDoorLifeComponent::s_tunable.phase_displacement_factor_override = 0.4f;
    LevelShapes level;
    g_level_shapes = &level;
    std::unique_ptr<Door> door;
    std::unique_ptr<Colliders> colliders;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            door.reset(), colliders.reset();
            if (words.text() == "door") door = std::make_unique<Door>();
            else colliders = std::make_unique<Colliders>();
        } else if (door) {
            door->obey(what, words);
        } else {
            colliders->obey(what, words);
        }
        door ? door->show() : colliders->show();
        std::puts(".");
        std::fflush(stdout);
    }
}

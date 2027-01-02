// The life part of a door's shield, or of a Spazer door, on the requests of tests/world/door_shields.py, which has the original's side. stdin: a command to a line;
// stdout: what happened, the part, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "effects_noted.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/cover_in_pass.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/collision_component.h"
#include "game/world/door_shield_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t playable;                               // which of the actions there are: death, impacta, impactb
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
};
struct Rule : BreakRule {
    bool answer = false;
    bool breaks(Hit& hit) override { return std::printf("asked %x\n", bits(hit.m_damage)), answer; }
};

class Cover {
 public:
    explicit Cover(bool spazer) : m_part(spazer ? new CDoorSpazerBeamLifeComponent : new CDoorShieldLifeComponent) {
        m_entity.name = StringId("Shield01"), m_entity.actor_class = &m_class, m_entity.on = true;
        m_part->entity = &m_entity, m_part->settings = &m_settings;
        m_colliders.entity = &m_entity;
        for (const char* const kind : {"eye1", "eye2", "eye3", "shield", "body"}) {
            ColliderRow& row = m_colliders.m_rows.emplace_back();
            row.m_kind = StringId(kind), row.m_collider = std::make_unique<Collider>();
        }
        m_model.m_held = &m_held;
        auto* const object = new ModelObject;
        for (int i = 0; i < 2; ++i) {
            Material& each = object->m_materials.emplace_back();
            each.m_from = &m_of[i];
            for (int which = 0; which < 3; ++which) each.m_mix[which] = m_of[i].colors.mix[which];
        }
        for (const char* const lid : {"C01_EyeLid_Ch", "C02_EyeLid_Ch", "C03_EyeLid_Ch"}) object->m_ids.push_back({StringId(lid), false});
        m_held.m_object.m_item->m_drawn = object, m_held.m_object.m_shown = true;
        m_entity.ways[size_t(Way::kAudio)] = &m_sounds;
        m_effects.entity = &m_entity, m_entity.ways[size_t(Way::kFX)] = &m_effects;
        m_effects.m_dissolving = &m_dissolving, m_effects.m_bursts = false, m_dissolving.m_object.m_on = false;
    }

    void obey(const std::string& what, Words& given) {
        Blackboard& board = g_game->m_board;
        NamedValues& kept = board.section(section_of_level()).values;
        kept.~NamedValues(), new (&kept) NamedValues;
        if (what == "is") {
            m_class.name = StringId(given.text().c_str());
            m_part->m_tint = CDoorShieldLifeComponent::Tint(given.next());
            m_part->m_hurt_effect_for = given.real();
            m_settings.m_by_material = given.next(), m_settings.m_goes_after = given.real();
            const uint32_t sounds = given.next();
            m_part->m_hurt_sound = String(sounds & 1 ? "hurt.wav" : ""), m_part->m_end_sound = String(sounds & 2 ? "end.wav" : "");
            for (auto& of : m_of)
                for (float& each : of.colors.mix[0]) each = given.real();
        } else if (what == "around") {
            const uint32_t how = given.next();
            m_entity.ways[size_t(Way::kModelUpdater)] = how & 1 ? &m_model : nullptr;
            m_entity.ways[size_t(Way::kCollision)] = how & 2 ? &m_colliders : nullptr;
            m_model.m_held = how & 4 ? &m_held : nullptr;
            playable = given.next();
            m_effects.m_hurt_left = 0, m_dissolving.m_object.m_on = false, m_dissolving.m_object.m_fade_seconds = 0;
            m_part->m_most = given.real(), m_part->m_life = given.real(), m_part->m_goes_in = given.real();
            m_entity.seconds_left = given.real();
            if (auto* const eyes = dynamic_cast<CDoorSpazerBeamLifeComponent*>(m_part.get()))
                for (float& each : eyes->m_shut_for) each = given.real();
        } else if (what == "pre_begin") m_part->pre_begin_play();
        else if (what == "begin" || what == "reset") {
            const uint32_t was = given.next();
            if (was < 2) board.set(section_of_level(), StringId("entity_Shield01_dead"), was == 1);
            what == "begin" ? m_part->begin_play() : m_part->player_is_reset(board);
        } else if (what == "step") m_part->step(given.real());
        else if (what == "lets") {
            const uint32_t kinds = given.next();
            std::printf("answers %d\n", int(m_part->lets_through(kinds, touched(given.next()))));
        } else if (what == "hit") {
            const uint32_t how = given.next();
            m_entity.on = how & 1, m_part->is_enabled = how & 2, m_entity.waits_for_group = how & 4, m_part->m_cannot_be_hurt = how & 8;
            m_rule.answer = how & 32;
            m_part->m_rule = how & 16 ? &m_rule : nullptr;
            m_part->m_open_to = given.next();
            Hit hit;
            hit.m_kinds = given.next(), hit.m_damage = given.real(), hit.m_touched = touched(given.next());
            const uint32_t was = given.next();
            if (was < 2) board.set(section_of_level(), StringId("entity_Shield01_dead"), was == 1);
            board.lock(given.next());
            const int answer = int(m_part->hit(hit));
            board.lock(false);
            std::printf("answers %d %x\n", answer, bits(hit.m_damage));
            if (bool now; board.get(section_of_level(), StringId("entity_Shield01_dead"), &now)) std::printf("keeps entity_Shield01_dead %d\n", now);
        }
    }

    void show() {
        say_sounds();
        const CDoorShieldLifeComponent& p = *m_part;
        std::printf("part %x %x %d %x %x %d '%s' %x %d %d", bits(p.m_most), bits(p.m_life), int(p.m_state), bits(p.m_hurt_effect_for), bits(p.m_goes_in), int(p.m_tint), p.m_was_broken.c_str(),
                    bits(m_entity.seconds_left), m_entity.is_going, m_colliders.is_enabled);
        if (const auto* const eyes = dynamic_cast<const CDoorSpazerBeamLifeComponent*>(m_part.get()))
            for (const float each : eyes->m_shut_for) std::printf(" %x", bits(each));
        std::printf(" lit up %x dissolves %d %x colors", bits(m_effects.m_hurt_left), m_dissolving.m_object.m_on, bits(m_dissolving.m_object.m_fade_seconds));
        const DrawnModel& drawn = *m_held.m_object.m_item;
        for (const Material& one : drawn.model()->m_materials)
            for (int i = 0; i < 4; ++i) std::printf(" %x", bits(one.m_mix[0][i]));
        for (uint32_t i = 0; i < drawn.m_change_count; ++i) {
            const MixChange& each = drawn.m_changes[i];
            std::printf(" change %u %u %x %x %x %x %x", each.m_material, each.m_which, bits(each.m_to[0]), bits(each.m_to[1]), bits(each.m_to[2]), bits(each.m_to[3]), bits(each.m_seconds));
        }
        std::printf(" lids");
        for (const ObjectMeshId& each : drawn.model()->m_ids) std::printf(" %d", each.m_shown);
        std::puts("");
    }

 private:
    Collider* touched(uint32_t which) { return which < 5 ? m_colliders.m_rows[which].m_collider.get() : which == 5 ? &m_other : nullptr; }

    CEntity& m_entity = *new CEntity;
    CCharClass m_class;
    CCharClassDoorShieldLifeComponent m_settings;
    CCollisionComponent m_colliders;
    CModelUpdaterComponent& m_model = *new CModelUpdaterComponent;
    HeldModel& m_held = *new HeldModel;
    resource::ModelMaterial (&m_of)[2] = *new resource::ModelMaterial[1][2]{};
    CFXComponent& m_effects = *new CFXComponent;
    HeldEffect& m_dissolving = *new HeldEffect(std::make_unique<CoverInPass>(), HeldEffect::kCover);
    Collider m_other;                            // of none of its rows
    Rule m_rule;
    SoundsNoted m_sounds;
    std::unique_ptr<CDoorShieldLifeComponent> m_part;
};

}  // namespace

// In place of the game's, which would need an animation.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) {
    const std::string its = name;
    return std::printf("starts %s %x\n", name, flags), playable >> (its == "death" ? 0 : its == "impacta" ? 1 : 2) & 1;
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    listen_to_sounds();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    std::unique_ptr<Cover> cover;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") cover = std::make_unique<Cover>(words.text() == "spazer");
        else cover->obey(what, words);
        cover->show();
        std::puts(".");
        std::fflush(stdout);
    }
}

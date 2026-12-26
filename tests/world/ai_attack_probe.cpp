// The attack part of a creature with an AI, on the requests of tests/world/ai_attack.py, which has the original's side. stdin: a command to a line; stdout: what happened,
// the part, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/life_component.h"

using namespace msr;
using namespace msr::game;

namespace {

std::map<std::string, ActionCall::Span*> tags;    // each a new one, as the part knows them by their place
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Attack : CAttack {
    std::string plays;
    float pause = 0;
    void begins() override { std::puts("attack begins"); }
    void step(float delta) override { std::printf("attack steps %x\n", bits(delta)); }
    void ends() override { std::puts("attack ends"); }
    void event_148() override { std::puts("attack 148"); }
    void event_142() override { std::puts("attack 142"); }
    void has_hurt(CEntity&, CEntity&, Hit&) override { std::puts("attack hurt"); }
    void met(CEntity&, const Touch&) override { std::puts("attack met"); }
    float pause_after(CEntity&, int32_t preset) const override { return std::printf("attack pause %d\n", preset), pause; }
    StringId action(CEntity&) const override { return StringId(plays.c_str()); }
};
bool may = false, plays = false;
HitResult comes{};
// What the base does is the test attack's; here it answers as it is told, on both sides.
struct Part : CAIAttackComponent {
    bool may_start(const StringId& action, uint32_t flags) const override { return std::printf("may '%s' %x\n", action.c_str(), flags), may; }
    bool start_attack(float seconds, const StringId& action, uint32_t flags, bool keeps, int32_t frame) override {
        std::printf("start '%s' %x %x %d %d\n", action.c_str(), bits(seconds), flags, keeps, frame);
        return plays;
    }
};
struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return comes; }
};
struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() {
        std::string its;
        line >> its;
        for (char& c : its) c = c == '~' ? ' ' : c;
        return its == "-" ? "" : its;
    }
};

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity& entity, const char* tag) {
    const auto found = entity.way(Way::kAnimation) ? tags.find(tag) : tags.end();
    return found == tags.end() ? nullptr : found->second;
}
bool msr::game::action_has(const CEntity& entity, const char* tag) { return action_tag(entity, tag); }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays '%s' bf800000 %x %d\n", name, flags, frame), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity entity, hers, other;
    Life life;
    CAIComponent ai;
    CAnimationComponent animation;
    CFactionComponent faction;
    CEnemyMovement moves;
    CCharClassEnemyMovement settings;
    ai.entity = &entity;
    moves.its = &settings;
    const Handle<Collider> wall(new Collider);
    Attack attack;
    std::unique_ptr<Part> part;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            part = std::make_unique<Part>();
            part->entity = &entity;
            tags.clear();
        } else if (what == "around") {
            const uint32_t how = words.next();
            entity.ways = {}, hers.ways = {}, other.ways = {};
            if (how & 1) entity.ways[size_t(Way::kAnimation)] = &animation;
            if (how & 2) entity.ways[size_t(Way::kFaction)] = &faction;
            if (how & 4) entity.ways[size_t(Way::kAI)] = &ai;
            if (how & 8) entity.ways[size_t(Way::kEnemyMovement)] = &moves;
            hers.ways[size_t(Way::kLife)] = other.ways[size_t(Way::kLife)] = &life;
            moves.in_air = how & 16, settings.along_ground = how & 32;
            may = how & 64, plays = how & 128, part->m_keeps = how & 256;
            life.m_state = CLifeComponent::State(1);
            game_entities().m_player = EntityHandle(&hers);
            attack.plays = words.text(), attack.pause = words.real(), ai.m_preset = int32_t(words.next());
            ai.m810 = 5, ai.m1A4 = 0, ai.m8C0 = false, ai.m_values.set(CAIComponent::section(), StringId("bEntityImpacted"), false);
            comes = HitResult(words.next()), g_game->m_game_time = words.real();
            part->mD8 = words.real(), part->mDC = words.real();
        } else if (what == "no_tag") {
            tags.erase(words.text());
        } else if (what == "tag") {                  // its name, and what it says: a name, i or s, and the value
            auto& its = *(tags[words.text()] = new ActionCall::Span);   // it stays to the end
            its.arguments = std::make_unique<NamedValues>();
            for (std::string name; !(name = words.text()).empty();) {
                if (words.text() == "i") its.arguments->set(name_hash(name.c_str()), int32_t(words.next()));
                else its.arguments->set(name_hash(name.c_str()), words.text().c_str());
            }
        } else if (what == "begin") {
            const float seconds = words.real();
            CAttack* const its = words.next() ? &attack : nullptr;
            const uint32_t flags = words.next();
            const StringId name(words.text().c_str());
            const bool begun = part->begin(seconds, its, flags, name, int32_t(words.next()));
            std::printf("answers %d\n", begun);
        } else if (what == "may") {
            const bool answer = part->may_begin(attack, words.next());
            std::printf("answers %d\n", answer);
        } else if (what == "end") {
            part->end_attack();
        } else if (what == "away") {
            part->put_away();
        } else if (what == "renew") {
            part->begins();
        } else if (what == "step") {
            part->step(words.real());
        } else if (what == "event") {
            part->happened(int16_t(words.next()));
        } else if (what == "met" || what == "wall") {
            Touch touch;
            if (words.next()) touch.m_collider = wall;
            if (what == "met") part->met(touch);
            else part->met_wall(touch);
        } else if (what == "hurt") {
            Hit hit;
            hit.m_without_reaction = words.next();
            const int answer = int(part->hurt(hers, hit, nullptr));
            std::printf("answers %d\n", answer);
        } else if (what == "touched") {              // they are dead: the base makes no hit of it
            life.m_state = CLifeComponent::State(2);
            const int answer = int(part->touched(words.next() ? hers : other, Touch(), nullptr, false));
            std::printf("answers %d\n", answer);
            life.m_state = CLifeComponent::State(1);
        } else if (what == "call") {
            FunctionCall given;
            given.function = StringId("SetAttackFailParams");
            const uint32_t count = words.next();
            for (uint32_t i = 0; i < count; ++i) {
                if (i == 2) {
                    const float seconds = words.real();
                    given.arguments.write(&seconds, 4);
                } else {
                    const std::string text = words.text();
                    given.arguments.write(text.c_str(), uint32_t(text.size()) + 1);
                }
            }
            given.arguments.move_to(0);
            const int answer = part->call(given);
            std::printf("answers %d\n", answer);
        }
        bool told = false;
        ai.m_values.get(CAIComponent::section(), StringId("bEntityImpacted"), &told);
        std::printf("part %d%d%d%d %x %d%d %x %x %d%d%d '%s' '%s' '%s' %x ai %x %d %d %d\n.\n", part->m_attacks, part->m_has_hurt, part->m_keeps, part->m_attack != nullptr, bits(part->m_ended_at),
                    part->m_attack_hurt, part->m_bump != nullptr, bits(part->mD8), bits(part->mDC), part->m_met, part->m_met_wall, part->m_touched, part->m_bumped.c_str(),
                    part->m_fail_action.c_str(), part->m_fail_action_no_grab.c_str(), bits(part->m_fail_seconds), bits(ai.m1A4), ai.m810, ai.m8C0, told);
        std::fflush(stdout);
    }
    entity.ways = {}, hers.ways = {}, other.ways = {};
    std::fflush(stdout);
    std::_Exit(0);
}

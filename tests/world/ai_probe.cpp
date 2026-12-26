// The AI part on the requests of tests/world/ai.py, which has the original's side. stdin: a command to a line; stdout: what was played, the part, its states and
// what it keeps, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <set>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/screen_point.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"

using namespace msr;
using namespace msr::game;

namespace {
std::set<std::string> tags;
bool on_screen_now = false;

struct Looks : CComponent {
    bool out = false;
    bool is_out_of_view() const override { return out; }
};
struct Life : CCharacterLifeComponent {
    HitResult hit(Hit&) override { return {}; }
};

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

void show(const CAIComponent& ai, const CEntity& entity) {
    std::printf("part %d %d %d %x %x %d %d %x %x %d %d %x %d %x", ai.m_placeholder, ai.m_reached, ai.m_target_there, bits(ai.m_reached_for), bits(ai.m_unreached_for), ai.m_target_there,
                ai.m_target_side, bits(ai.m_there_for), bits(ai.m_not_there_for), ai.m48, ai.m49, bits(ai.m198), ai.m1A0, bits(ai.m1A4));
    for (const float each : {ai.m1A8, ai.m1AC, ai.m1B0, ai.m1B4, ai.m1B8, ai.m1D4, ai.m_ignored_for, ai.m228, ai.m_began_at.x, ai.m_began_at.y, ai.m_began_at.z, ai.m2B8, ai.m2BC, ai.m2C4,
                             ai.m2C8, ai.m2CC, ai.m_since_electrified, ai.m_electrified_for, ai.m_on_screen_for, ai.m_off_screen_for, ai.m8C4, ai.m8CC})
        std::printf(" %x", bits(each));
    std::printf(" %d %d %d %d %d %d %d %d %d '%s' %d %d %d %d %d\n", ai.m_may_sleep, ai.m_ignored, ai.m_ignored_for_time, ai.m2C0, ai.m_uses_polygons, ai.m810, ai.m8C0, ai.m_no_attacks, ai.m8C8,
                ai.m_forced_attack.c_str(), ai.m_forced_preset, ai.m_shows_crazy, entity.sleeps, entity.m38, ai.m_tells_point);
    for (const auto& each : ai.m_landmarks) std::printf("landmark %s %s\n", each.name.c_str(), each.place.c_str());
    if (!ai.m_states) return;
    const auto name = [](const CAIBaseState* state) { return state ? state->m_name.c_str() : "none"; };
    std::printf("states %s after %s\n", name(ai.m_states->m_now.get()), name(ai.m_states->m_before.get()));
    for (const auto& each : ai.m_states->m_states) std::printf("state %s %x next %s\n", each->m_name.c_str(), bits(each->m_for), name(each->m_next.get()));
}

void show_values(CAIComponent& ai, const std::set<std::string>& names) {
    for (const std::string& name : names) {
        const StringId id(name.c_str());
        const char kind = ai.m_values.has_section(CAIComponent::section()) ? ai.m_values.kind_of(CAIComponent::section(), id) : 'n';
        bool yes = false;
        int32_t whole = 0;
        float number = 0;
        String text;
        if (kind == 'b') ai.m_values.get(CAIComponent::section(), id, &yes), std::printf("kept %s b %d\n", name.c_str(), yes);
        if (kind == 'i') ai.m_values.get(CAIComponent::section(), id, &whole), std::printf("kept %s i %d\n", name.c_str(), whole);
        if (kind == 'f') ai.m_values.get(CAIComponent::section(), id, &number), std::printf("kept %s f %x\n", name.c_str(), bits(number));
        if (kind == 's') ai.m_values.get(CAIComponent::section(), id, &text), std::printf("kept %s s %s\n", name.c_str(), text.c_str());
    }
}
}  // namespace

bool msr::game::action_has(const CEntity& entity, const char* tag) { return entity.way(Way::kAnimation) && tags.contains(tag); }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %s %x %d\n", name, flags, frame), true; }
// The rest of the two files that those are of, so that they aren't linked.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
msr::game::ScreenPoint msr::game::on_screen(const CameraView&, const PassView&, const Vector3&) { return {}; }
bool msr::game::find_on_screen(const Vector3&, uint32_t, ScreenPoint&) { return on_screen_now; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CCharClassAIComponent idle;
    CCharClassBehaviorTreeAIComponent tree;
    CAnimationComponent animation;
    Looks looks;
    std::unique_ptr<CEntity> entity, hers;
    std::unique_ptr<Life> life, her_life;
    std::unique_ptr<CGulluggAIComponent> ai;
    std::set<std::string> names;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        if (what == "new") {
            ai = std::make_unique<CGulluggAIComponent>();
            entity = std::make_unique<CEntity>(), hers = std::make_unique<CEntity>();
            life = std::make_unique<Life>(), her_life = std::make_unique<Life>();
            entity->ways[size_t(Way::kLife)] = life.get(), entity->ways[size_t(Way::kAI)] = ai.get(), hers->ways[size_t(Way::kLife)] = her_life.get();
            CCharClassAIComponent& its = next() ? static_cast<CCharClassAIComponent&>(tree) : idle;
            its.m_sleeps_out_of_view = next();
            ai->take_settings(&its, false);
            ai->entity = entity.get();
            names = {"bImpacted", "bDamaged", "bEntityImpacted"};
            tags.clear();
        } else if (what == "there") {            // how things are around it
            entity->on = next(), ai->is_enabled = next(), entity->waits_for_group = next();
            entity->ways[size_t(Way::kAnimation)] = next() ? &animation : nullptr;
            entity->ways[size_t(Way::kModelUpdater)] = next() ? &looks : nullptr;
            looks.out = next(), on_screen_now = next();
            life->m_state = CLifeComponent::State(next()), her_life->m_state = CLifeComponent::State(next());
            const uint32_t who = next();
            game_entities().m_player = who == 0 ? EntityHandle() : EntityHandle(who == 1 ? hers.get() : entity.get());
            entity->steps_taken = next();
            const float x = real(), y = real(), z = real();
            entity->place.put_at({x, y, z});
            tags.clear();
            while (words >> text) {
                for (char& c : text) c = c == '_' ? ' ' : c;
                tags.insert(text);
            }
        } else if (what == "poke") {
            for (float* const each : {&ai->m1A4, &ai->m1A8, &ai->m1AC, &ai->m1B4, &ai->m1B8, &ai->m1D4, &ai->m2C4, &ai->m2C8, &ai->m2CC, &ai->m_since_electrified, &ai->m_electrified_for, &ai->m8C4,
                                      &ai->m8CC, &ai->m_ignored_for})
                *each = real();
            ai->m48 = next(), ai->m49 = next(), ai->m8C0 = next(), ai->m8C8 = next(), ai->m_ignored_for_time = next();
        } else if (what == "link") {             // which state follows when: from, on what, to
            auto& states = ai->m_states->m_states;
            auto& from = dynamic_cast<CAIState&>(*states[1]);
            const uint32_t when = next();
            const Handle<CAIBaseState> to(states[next()].get());
            (when == 0 ? from.m_when_dead : when == 1 ? from.m_when_target_dead : when == 2 ? from.m_when_ignored : dynamic_cast<CAIIdleState&>(from).m_after) = to;
        } else if (what == "start") {
            ai->start();
        } else if (what == "pre_begin_play") {
            ai->pre_begin_play();
        } else if (what == "renew") {
            ai->renew();
        } else if (what == "put_away") {
            ai->put_away();
        } else if (what == "step") {
            ai->step(real());
        } else if (what == "turned_off") {
            ai->turned_off();
        } else if (what == "electrify") {
            ai->electrify(real());
        } else if (what == "calls") {            // a function by its name, with what an actor file or a script gives it
            FunctionCall call;
            words >> text;
            call.function = StringId(text.c_str());
            words >> text;
            for (size_t i = 0; i + 1 < text.size(); i += 2) {
                const auto byte = static_cast<uint8_t>(std::stoul(text.substr(i, 2), nullptr, 16));
                call.arguments.write(&byte, 1);
            }
            call.arguments.move_to(0);
            call_function(*ai, call.function, call.arguments);
            if (words >> text) names.insert(text);
        }
        show(*ai, *entity);
        show_values(*ai, names);
        std::puts(".");
        std::fflush(stdout);
    }
}

// The Metroid Queen's arcs of plasma, on the requests of tests/world/queen_arcs.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/skeleton.h"
#include "game/reflection/class_table.h"
#include "game/world/action_asked.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/queen_ai.h"
#include "game/world/spawn_point.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 place() { const float x = real(), y = real(); return {x, y, real()}; }
};
void say(const Vector3& it) { std::printf(" %x %x %x", bits(it.x), bits(it.y), bits(it.z)); }

bool pours = false;
std::vector<int32_t> drawn;                          // random numbers, the next one last

struct Arc : CQueenPlasmaArcAttack {
    void make_trail(const Vector3& at, const float* lasts, const float* goes_at) override {
        std::printf("makes"), say(at), std::printf(" lasts %x goes at %x\n", bits(*lasts), bits(*goes_at));
    }
    void extend(const Vector3& by, bool turned, const CEntity&) override { std::printf("extends"), say(by), std::printf(" %d\n", turned); }
};

// Her model with the joints that the beam comes out of and goes to.
struct Model : CModelUpdaterComponent {
    DrawnModel item;
    Matrix places[2] = {scale_matrix(1, 1, 1), scale_matrix(1, 1, 1)};
    bool there = true;
    std::vector<Joint>* joints = nullptr;
    Model() {
        auto* const object = new ModelObject;
        auto* const skeleton = static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton)));   // else it takes a model's file
        joints = new (&skeleton->m_joints) std::vector<Joint>(2);
        skeleton->m_settled = true;
        object->m_skeleton.reset(skeleton);
        item.m_drawn = object;
    }
    void put(const Vector3& from, const Vector3& to) {
        const Vector3* const at[] = {&from, &to};
        for (size_t i = 0; i < 2; ++i) {
            Joint& each = (*joints)[i];
            each.m_name = StringId(i ? "DC_FX" : "DC_Shot");
            each.m_place = &places[i];
            each.m_in_model = scale_matrix(1, 1, 1);
            each.m_in_model.rows[0][3] = at[i]->x, each.m_in_model.rows[1][3] = at[i]->y, each.m_in_model.rows[2][3] = at[i]->z;
        }
    }
    DrawnModel* drawn_model() override { return there ? &item : nullptr; }
};

struct Life : CLifeComponent {
    HitResult hit(Hit& by) override {
        std::printf("hurts %x", uint32_t(by.m_kinds)), say(by.m_turns_to.value_or(Vector3{9, 9, 9})), std::puts("");
        return HitResult::kCannotBeHurt;
    }
};
bool is_over = false;
struct Collision : CQueenPlasmaArcCollision {
    // Its parent's answer is drawn, by the two numbers that it goes by.
    bool asks() { return m_lasts = is_over ? 1.0f : 0.0f, m_age = 2, goes(); }
};

}  // namespace

int32_t msr::crt::random() {
    const int32_t its = drawn.empty() ? 0 : drawn.back();
    if (!drawn.empty()) drawn.pop_back();
    return its;
}
void msr::crt::seed_random(uint32_t) {}

bool msr::game::action_has(const CEntity&, const char* tag) { return std::string(tag) == "Queen Plasma Arc Attack" && pours; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("plays %s %x\n", name, flags), true; }
bool msr::game::start_action(const CEntity&, const ActionAsked&) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    CEntity &queen = *new CEntity, &arc = *new CEntity, &maker = *new CEntity, &samus = *new CEntity;   // all of these stay to the end
    queen.on = arc.on = true, queen.waits_for_group = arc.waits_for_group = false;
    auto& ai = *new CQueenAIComponent;
    auto& at_play = *new CQueenComboAttack;
    auto& combo = *new CQueenCombo;
    ai.entity = &queen;
    auto& model = *new Model;
    auto& effects = *new CFXComponent;
    HeldEffect& end = *new HeldEffect;
    effects.m_kept.push_back({.m_effect = &end, .m_name = StringId("plasmaarchit")});
    queen.ways[size_t(Way::kAI)] = &ai, queen.ways[size_t(Way::kAnimation)] = new CAnimationComponent, queen.ways[size_t(Way::kModelUpdater)] = &model, queen.ways[size_t(Way::kFX)] = &effects;

    // The shape that she stays within is her spawn point's.
    auto& point = *new CSpawnPointComponent;
    auto& point_so = *new CCharClassComponent;
    point_so.name = StringId("SPAWNPOINT"), point.settings = &point_so, point.entity = &maker, maker.name = StringId("its point"), maker.parts.append(&point);
    game_entities().m_waiting.push_back(&maker), queen.made_by = StringId("its point");

    CCharClassQueenPlasmaArcAttack settings;
    settings.m_ends = StringId("ends");
    Arc attack;
    attack.m_entity = &queen, attack.take_settings(&settings);

    auto& seen = *new CQueenPlasmaArcComponent;
    auto& seen_so = *new CCharClassComponent;
    seen_so.name = StringId("QUEENPLASMARC"), seen.settings = &seen_so, seen.entity = &arc, arc.parts.append(&seen);
    seen.m_of = EntityHandle(&queen);
    arc.ways[size_t(Way::kAudio)] = new SoundsNoted;
    Collision others[4];
    for (Collision& each : others) each.entity = &arc;
    auto& hurts = *new CQueenPlasmaArcAttackComponent;
    hurts.entity = &arc;
    samus.ways[size_t(Way::kLife)] = new Life;

    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "room") {
            auto* const shape = new PolygonsShape;
            for (uint32_t count = words.next(); count; --count) {
                shape->m_polygons.append({});
                Polygon& its = shape->m_polygons.begin()[shape->m_polygons.size() - 1];
                its.m_closed = words.next();
                for (uint32_t corners = words.next(); corners; --corners) {
                    const float x = words.real();
                    its.m_corners.append({{x, words.real()}, 1});
                }
            }
            attack.m_wall = {};
            point.m_within.reset(), point.m_edge.reset();
            point.stay_within(*shape);
        } else if (what == "begins") {
            settings.m_goes = CCharClassQueenPlasmaArcAttack::Goes(words.next()), settings.m_first_part_goes = words.next();
            attack.begins();
            attack.m_trail = {}, attack.m_seen = words.next() ? EntityHandle(&arc) : EntityHandle(), attack.m_began = {0, 0, 0};
        } else if (what == "part") {
            attack.m_trail = words.next() ? EntityHandle(&arc) : EntityHandle();
            attack.event_148();
            std::printf("parts %d %d %d\n", bool(attack.m_trail), bool(attack.m_first_part), bool(attack.m_seen));
        } else if (what == "pours") {
            pours = words.next();
            const uint32_t mine = words.next();
            at_play.m_seconds = words.real(), at_play.m_attack = mine ? static_cast<CAttack*>(&attack) : &ai.m_crushing;
            ai.m_combos.m_attack = mine < 2 ? &at_play : nullptr, ai.m_combos.m_since_hit = words.real();
            attack.m_leaves = words.next(), model.there = words.next();
            const Vector3 from = words.place(), to = words.place();
            attack.m_began = words.place();
            model.put(from, to);
            // What the beam touches is said, for the original's side.
            if (pours && model.there) {
                const Vector3 way{to.x - from.x, to.y - from.y, to.z - from.z};
                const float share = 1.0f / (std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z) + 0.0001f);
                const Vector2 a{from.x, from.y}, b{from.x + way.x * share * 3000.0f, from.y + way.y * share * 3000.0f};
                NearestTouch hit(from);
                if (point.m_within->test_line(kAi, {a, b, plane::minus(b, a)}, &hit)) std::printf("touch %x", hit.m_touch.m_edge), say(hit.m_touch.m_contact.m_at), say(hit.m_touch.m_contact.m_normal), std::puts("");
            }
            attack.step(1.0f / 30);
            std::printf("attack %d wall %d edge %x last", attack.m_pours, bool(attack.m_wall), attack.m_edge), say(attack.m_last), std::puts("");
        } else if (what == "new") {
            drawn.clear();
            for (uint32_t each; words.line >> std::hex >> each;) drawn.insert(drawn.begin(), int32_t(each));
            for (auto& each : seen.m_all) each = CQueenPlasmaArcComponent::Flame();
            for (auto* const all : {&seen.m_flames, &seen.m_glows})
                for (Billboard& each : *all) each = {}, each.m_color[0] = each.m_color[1] = each.m_color[2] = each.m_color[3] = 0;
            seen.start();
        } else if (what == "first") {
            seen.begins_at(words.place());
        } else if (what == "extends") {
            const Vector3 at = words.place();
            seen.extend(at, words.place());
        } else if (what == "goes_out") {
            drawn.clear();
            for (uint32_t each; words.line >> std::hex >> each;) drawn.insert(drawn.begin(), int32_t(each));
            seen.go_out();
        } else if (what == "steps") {
            const uint32_t count = words.next();
            const float delta = words.real();
            for (uint32_t i = 0; i < count; ++i) {
                seen.step(delta);
                if (std::exchange(arc.is_going, false)) std::puts("deleted"), std::erase(game_entities().m_going, &arc);
            }
        } else if (what == "plays") {
            seen.begin_play();
        } else if (what == "away") {
            seen.put_away();
        } else if (what == "counts") {
            Collision& one = others[words.next()];
            const uint32_t does = words.next();
            ai.m_combos.m_combo = words.next() ? &combo : nullptr, ai.m_combos.m_count = int32_t(words.next()), ai.m_combos.m_since_hit = words.real();
            is_over = words.next();
            one.m_queen = words.next() ? ObjectRef(&ai) : ObjectRef();
            one.m_seen = ObjectRef(&seen), one.m_combo = int32_t(words.next());
            if (does == 0) one.begin_play();
            else if (does == 1) one.put_away();
            else if (const bool goes = one.asks(); say_sounds(), true) std::printf("goes %d\n", goes);
            say_sounds();
            std::printf("number %d seen %d list ", one.m_combo, one.m_seen.get() != nullptr);
            std::string listed;
            for (const ObjectRef& each : ai.m_arcs)
                for (size_t i = 0; i < 4; ++i)
                    if (each.get() == &others[i]) listed += (listed.empty() ? "" : " ") + std::to_string(i);
            std::puts(listed.c_str());
            ai.m_combos.m_combo = nullptr;
        } else if (what == "hurts") {
            Hit hit;
            hit.m_contact.m_normal = words.place(), hit.m_contact.m_says = words.next(), hit.m_kinds = words.next();
            hurts.hurt(samus, hit, nullptr);
        }
        say_sounds();
        std::printf("seen %d %x %d sound %d\n", seen.m_last, bits(seen.m_out_for), seen.m_goes_out, seen.m_sound != 0);
        std::printf("end"), say(end.m_object.m_place.place()), say(end.m_object.m_place.angles()), std::puts("");
        for (int32_t i = 0; i <= seen.m_last; ++i) {
            const auto& one = seen.m_all[i];
            std::printf("%d %x %x %x %x %x", i, bits(one.m_goes_for), bits(one.m_size), bits(one.m_depth), one.m_steps, bits(one.m_goes_in)), say(one.m_at), say(one.m_angles);
            std::printf(" %x %x %d", bits(one.m_wide), bits(one.m_grown), one.m_goes);
            for (const Billboard* const each : {&seen.m_flames[i], &seen.m_glows[i]}) {
                say(each->m_at);
                for (const float color : each->m_color) std::printf(" %x", bits(color));
                std::printf(" %d %d %d %d %d", each->m_column, each->m_row, uint8_t(each->m_across), uint8_t(each->m_up), each->m_turn);
            }
            std::puts("");
        }
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);                                   // what stays knows of what is on the stack
}

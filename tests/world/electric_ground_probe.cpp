// Ground that a creature electrifies, on the requests of tests/world/electric_ground.py, which has the original's side. stdin: a request to a line, numbers as their bits in hexadecimal; stdout: what came of it, to a line too.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/shared_effects.h"
#include "game/lua/script_garbage.h"
#include "game/world/alpha_ai.h"
#include "game/world/collision_component.h"
#include "game/world/electric_mine_movement.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"
#include "game/world/life_component.h"
#include "game/world/moheek_ai.h"
#include "game/world/script_component.h"
#include "lauxlib.h"

using namespace msr;
using namespace msr::game;

// One without a texture, in no pass.
HeldBillboards::~HeldBillboards() = default;
HeldBillboards* msr::game::hold_billboards(const StringId&, int32_t pass) {
    if (pass != kPassWorld) std::exit(1);
    auto* const held = new HeldBillboards;
    ShaderList* const none = std::exchange(g_shader_list, nullptr);   // it has no shaders
    held->m_object.m_item->make_material();
    g_shader_list = none;
    return held;
}

namespace {

std::string told;

void say(uint32_t value) {
    char text[12];
    std::snprintf(text, sizeof text, "%x ", value);
    told += text;
}
void say(float value) { say(std::bit_cast<uint32_t>(value)); }
void say(const Vector3& v) { say(v.x), say(v.y), say(v.z); }
template <typename T, size_t N>
void say(const T (&all)[N]) { for (const T& each : all) say(each); }

void say_drawn(const Billboard& b) {
    say(b.m_at), say(b.m_color);
    for (const uint32_t each : {uint32_t(b.m_column), uint32_t(b.m_row), uint32_t(uint8_t(b.m_across)), uint32_t(uint8_t(b.m_up)), uint32_t(b.m_turn)}) say(each);
}

void say_item(const HeldBillboards* its) {
    say(uint32_t(its != nullptr));
    if (!its) return;
    const BillboardItem& item = *its->m_object.m_item;
    say(uint32_t(its->m_object.m_can_be_unseen)), say(uint32_t(its->m_object.m_on)), say(item.m_room), say(item.m_piece), say(item.m_times);
    for (const int32_t each : item.m_blend) say(uint32_t(each));
    say(item.m_color), say(uint32_t(item.m_turned)), say(item.m_node.m0C);
    const resource::MaterialState& state = item.m_material.m_state;
    say(state.flags), say(uint32_t(state.depth_test)), say(uint32_t(state.depth_write)), say(state.blending);
    say(uint32_t(item.m_twice)), say(item.m_mix[0]), say(item.m_mix[1]), say(item.m_mix[2]), say(item.m_count);
}

const ElectricGround& ground() { return shared_effects().m_electric_ground; }
void say_ground() {
    const ElectricGround& g = ground();
    say(uint32_t(g.m_uses)), say(uint32_t(g.m_taken)), say(g.m_count), say_item(g.m_shown.get()), say_item(g.m_shown_glow.get());
    for (uint32_t i = 0; i < g.m_count; ++i) say_drawn(g.m_sparks[i]), say_drawn(g.m_glows[i]);
}

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
};
struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return say(0xAAu), HitResult::kHurt; }
};
struct Falls : CAlphaGiantElectricMineMovement {
    void show_hit(const Vector3& at, const Vector3& angles, const Vector3&, const StringId&) override { say(0xBBu), say(at), say(angles); }
};

// An Alpha's giant mine, who left it, and one whom it meets. They stay to the end.
struct Mine {
    CEntity &entity = *new CEntity, &alpha = *new CEntity, &victim = *new CEntity;
    CAlphaAIComponent& ai = *new CAlphaAIComponent;
    Falls& falls = *new Falls;
    CCollisionComponent& colliders = *new CCollisionComponent;
    CFXComponent& effects = *new CFXComponent;
    CScriptComponent& script = *new CScriptComponent;
    Life& life = *new Life;
    std::vector<HeldEffect*> all;
    std::string said;                                // what it did to one whom it met

    Mine() {
        entity.on = true, entity.waits_for_group = false;
        ai.entity = &alpha, life.entity = &victim, life.m_life = 10;
        falls.entity = colliders.entity = effects.entity = script.entity = &entity;
        alpha.ways[size_t(Way::kAI)] = &ai, entity.ways[size_t(Way::kScript)] = &script;
        script.m_name = String("LE_Mine");
        for (const char* const each : {"wave", "bolttage"}) {
            auto* const its = new HeldEffect;
            static_cast<EffectInPass&>(its->m_object).m_item->m_drawn = std::calloc(1, sizeof(ParticleSystem));
            all.push_back(its), effects.m_kept.push_back({.m_effect = its, .m_name = StringId(each)});
        }
    }
    void show() {
        say(entity.place.place()), say(entity.seconds_left);
        say(uint32_t(falls.m_is_down)), say(uint32_t(falls.m_has_floor)), say(falls.m_floor), say(uint32_t(falls.m_begins_on));
        const CEntity* const kept = ai.m_giant_mine.get();
        say(!kept ? 0u : kept == &entity ? 1u : 2u);
        for (HeldEffect* const each : all) {
            if (!entity.way(Way::kFX)) { say(9u); continue; }
            say(uint32_t(each->m_object.m_on)), say(uint32_t(each->m_object.particles()->m_emits)), say(uint32_t(static_cast<EffectInPass&>(each->m_object).m_off_at_end));
        }
        for (const char* const each : {"LE_Mine.OnFloorExplosion", "LE_Mine.OnDestroy"}) say(uint32_t(std::ranges::count(script.m_missing, name_hash(each))));
        script.m_missing.clear();
        if (const Collider* const its = colliders.find(StringId("damage"))) {
            say(uint32_t(its->m_layers));
            for (const Polygon& each : static_cast<const PolygonsShape&>(*its->m_shape).m_polygons) {
                say(each.m_corners.size());
                for (const auto& corner : each.m_corners) say(corner.at.x), say(corner.at.y);
            }
        } else {
            say(0u);
        }
        told += said, said.clear();
        say_ground();
    }
};

struct Creature {                                      // the settings belong to it
    CEntity entity;
    CCharClassMoheekAIComponent settings;
    CMoheekAIComponent ai;
    CEnemyMovement moves;
    CCollisionComponent colliders;
    CMoheekAttackComponent hits;
    Creature() {
        settings.add_attacks();
        ai.take_settings(&settings, false);
        const auto give = [this](Way way, CComponent& part) { part.entity = &entity, entity.ways[size_t(way)] = &part; };
        give(Way::kAI, ai), give(Way::kMovement, moves), give(Way::kCollision, colliders), give(Way::kAIAttack, hits);
        ai.m_electricity.m_entity = &entity;
    }
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    // Only that they are there is asked.
    g_shader_list = static_cast<ShaderList*>(std::calloc(1, sizeof(ShaderList)));
    g_frame_drawing = static_cast<FrameDrawing*>(std::calloc(1, sizeof(FrameDrawing)));
    static const StringId kElectric("electrify"), kBody("body");
    ElectricGround& all = shared_effects().m_electric_ground;
    std::unique_ptr<Creature> its;
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();
    Mine* mine = nullptr;
    bool hurts = false;                                // the collider keeps it, while it is away too
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        told.clear();
        if (what == "new") {
            while (all.m_uses) all.drop();
            all.m_count = 0, all.m_taken = false, hurts = false;
            its = std::make_unique<Creature>();
            mine = new Mine;
        } else if (what == "area") {
            const float half = words.real();
            GroundPath path;
            path.m_closed = words.next();
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
            ElectricArea& area = its->ai.m_electric;
            find_electric_area(path, half, area);
            say(area.m_outline.m_corners.size()), say(area.m_outline.m18), say(uint32_t(area.m_outline.m_closed)), say(uint32_t(area.m_outline.m_bounds_are_old)), say(area.m_surface);
            for (const auto& each : area.m_outline.m_corners) say(each.at.x), say(each.at.y), say(0u);
        } else if (what == "places") {
            const float z = words.real(), scale = words.real();
            std::vector<Vector2> corners(words.next());
            for (Vector2& each : corners) each.x = words.real(), each.y = words.real();
            std::vector<Vector3> to;
            add_places(z, scale, corners.data(), uint32_t(corners.size()), to);
            say(uint32_t(to.size()));
            for (const Vector3& each : to) say(each);
        } else if (what == "use") {
            crt::seed_random(words.next());
            const bool first = !all.m_uses;
            all.use();
            say_ground();
            if (first) for (const Billboard& each : all.m_sparks) say(uint32_t(each.m_column)), say(uint32_t(each.m_row));
        } else if (what == "show") {
            crt::seed_random(words.next());
            const float scale = words.real();
            float color[4];
            for (float& each : color) each = words.real();
            std::vector<Vector3> places(words.next());
            for (Vector3& each : places) each.x = words.real(), each.y = words.real(), each.z = words.real();
            all.show(scale, places, color);
            say(uint32_t(crt::random())), say_ground();
        } else if (what == "event" || what == "ends") {
            if (what == "event") crt::seed_random(words.next());
            const bool has = words.next();
            if (has) its->colliders.add(kElectric, kElectric, 0x100, "POLYCOLLECTION2D").m8A = hurts;
            if (what == "event") {
                Vector3 at = its->entity.place.place();
                at.z = words.real();
                its->entity.place.put_at(at);
                auto& how = its->settings.m_electricity;
                how.m_scale = words.real(), how.m_color.x = words.real(), how.m_color.y = words.real(), how.m_color.z = words.real();
                its->ai.m_electricity.event_148();
            } else {
                its->ai.m_electricity.ends();
            }
            if (has) hurts = its->colliders.find(kElectric)->m8A, its->colliders.remove(kElectric);
            say(uint32_t(hurts)), say_ground();
        } else if (what == "mine") {
            const bool has_shooter = words.next(), has_colliders = words.next(), has_effects = words.next();
            mine->entity.seconds_left = -1;
            mine->entity.ways[size_t(Way::kCollision)] = has_colliders ? &mine->colliders : nullptr, mine->entity.ways[size_t(Way::kFX)] = has_effects ? &mine->effects : nullptr;
            for (HeldEffect* const each : mine->all) {
                each->m_object.m_on = each == mine->all[0], each->m_object.particles()->m_emits = true;
                static_cast<EffectInPass&>(each->m_object).m_off_at_end = false;
            }
            mine->falls.renew();
            say(mine->falls.m_area.m_outline.m_corners.size()), say(mine->falls.m_area.m_surface);
            mine->falls.m_shooter = has_shooter ? EntityHandle(&mine->alpha) : EntityHandle();
            mine->falls.begin_play();
            mine->show();
        } else if (what == "falls") {
            crt::seed_random(words.next());
            const float half = words.real();
            GroundPath path;
            path.m_closed = words.next();
            CAlphaGiantElectricMineMovement& falls = mine->falls;
            falls.m_has_floor = words.next(), falls.m_floor = words.real();
            const float x = words.real(), y = words.real(), z = words.real();
            mine->entity.place.put_at({x, y, z});
            falls.m_goes_after = words.real(), mine->entity.seconds_left = words.real();
            const float delta = words.real();
            for (uint32_t left = words.next(); left--;) {
                const float at_x = words.real(), at_y = words.real();
                path.m_points.append({{at_x, at_y}, GroundPath::Of::kWall});
            }
            find_electric_area(path, half, falls.m_area);
            falls.take_step(delta);
            mine->show();
        } else if (what == "meets") {
            CEntity& whom = words.next() ? mine->victim : mine->alpha;
            mine->victim.ways[size_t(Way::kLife)] = words.next() ? &mine->life : nullptr, mine->alpha.ways[size_t(Way::kLife)] = &mine->life;
            mine->life.m_cannot_be_hurt = words.next(), mine->life.m_not_hurt_for = words.real();
            Vector3 turned;
            turned.x = words.real(), turned.y = words.real(), turned.z = words.real();
            mine->entity.place.take_angles(turned);
            const uint32_t answer = mine->falls.hit_entity(Touch(), whom);
            mine->said = std::exchange(told, "");
            say(answer), mine->show();
        } else if (what == "goes") {
            const bool another = words.next();
            if (another) mine->ai.m_giant_mine = EntityHandle(&mine->victim);
            all.m_taken = true;
            mine->falls.put_away();
            if (!another) mine->ai.m_giant_mine = {};
            mine->show();
        } else if (what == "hit") {
            Hit hit;
            hit.m_kinds = words.next();
            Collider by;
            const uint32_t which = words.next();
            by.m_name = which == 1 ? kElectric : kBody;
            hit.m_by_collider = which ? &by : nullptr;
            CEntity nobody;                            // without a life the hit itself is nothing
            its->hits.hurt(nobody, hit, nullptr);
            say(hit.m_kinds);
        } else {
            if (what == "drop") all.drop();
            else if (what == "hide") all.hide();
            else if (what == "step") all.step();
            else if (what == "begins") its->ai.m_electricity.begins();
            say_ground();
        }
        std::puts(told.c_str());
        std::fflush(stdout);
    }
    std::_Exit(0);
}

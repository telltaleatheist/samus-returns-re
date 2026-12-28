// A shock wave on the requests of tests/world/shock_wave.py, which has the original's side. stdin: a command to a line; stdout: whom it hit, whether it goes, how far it is, and a line with a dot.
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "arachnus_parts.h"
#include "game/base/string_id.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/item_life.h"
#include "game/world/level_shapes.h"
#include "game/world/shock_wave.h"

using namespace msr;
using namespace msr::game;

namespace {

struct Life : CItemLifeComponent {
    int number = 0;
    HitResult answer = HitResult::kNothing;
    const CEntity* wave = nullptr;
    HitResult hit(Hit& its) override { return std::printf("hits %d for %x by the wave %d\n", number, bits(its.m_damage), its.m_by == wave), answer; }
};

struct Someone {
    CEntity entity;
    Life life;
    CFactionComponent side;
    CEnemyMovement moves;
};

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity &entity = *new CEntity, &sender = *new CEntity;
    auto& given = *new CCharClassComponent;
    CShockWaveComponent* const waves[] = {new CShockWaveComponent, new CFloorShockWaveComponent};
    auto* const those = new Someone[4];              // they stay to the end
    for (int i = 0; i < 4; ++i) {
        Someone& one = those[i];
        one.entity.name = StringId(("one" + std::to_string(i)).c_str());
        one.life.number = i, one.life.wave = &entity;
        one.life.entity = one.side.entity = one.moves.entity = &one.entity;
        one.entity.ways[size_t(Way::kFaction)] = &one.side;
        game_entities().m_stepped.add(one.entity.name, &one.entity);
    }
    g_level_shapes = new LevelShapes;
    Collider& ground = *new Collider;
    ground.m_shape = std::make_unique<BoxShape>();
    ground.m_layers = 1, ground.m8A = true;
    g_level_shapes->m_space.add(ground);
    CShockWaveComponent* wave = waves[0];
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        if (what == "send") {
            wave = waves[in.next()];
            wave->entity = &entity, wave->settings = &given;
            wave->renew();
            ShockWave so;
            so.m_reaches_all = in.next(), so.m_side = in.next(), so.m_at = in.vector(), so.m_on_floor = in.next();
            so.m_most = in.real(), so.m_wide = in.real(), so.m_tilt = in.real(), so.m_seconds = in.real(), so.m_stays = in.real();
            so.m_speed = in.real(), so.m_goes = in.real(), so.m_right = in.real(), so.m_left = in.real(), so.m_hit.m_damage = in.real();
            so.m_from = in.next() ? EntityHandle(&sender) : EntityHandle();
            sender.place = {}, sender.place.take_angles({0, in.real(), 0});
            const float low = in.real();
            auto& box = static_cast<BoxShape&>(*ground.m_shape);
            box.m_least = {-5000, low - 100}, box.m_most = {5000, low};
            ground.m_bounds_are_old = true, ground.tell_of_change();
            wave->send(so);
            const ShockWave& its = wave->m_so;
            std::printf("sent");
            for (const float each : {wave->m_since, wave->m_far, wave->m_fast, wave->m_open, its.m_most, its.m_wide, its.m_tilt, its.m_seconds, its.m_stays}) std::printf(" %x", bits(each));
            std::puts("");
        } else if (what == "who") {
            for (int i = 0; i < 4; ++i) {
                Someone& one = those[i];
                one.side.m_side = Side(in.next());
                const float x = in.real(), y = in.real(), wide = in.real(), high = in.real();
                one.entity.place.put_at({x, y, 0});
                one.entity.mCC = {wide, high, 50}, one.entity.mD8 = in.real();
                one.entity.ways[size_t(Way::kMovement)] = in.next() ? &one.moves : nullptr;
                one.moves.in_air = in.next();
                one.life.answer = HitResult(in.next());
                one.entity.ways[size_t(Way::kLife)] = in.next() ? &one.life : nullptr;
            }
        } else if (what == "step") {
            wave->step(in.real());
            if (entity.is_going) std::puts("goes"), entity.is_going = false, game_entities().m_going.clear();
            std::printf("far %x %x %x %x stays %x\n", bits(wave->m_since), bits(wave->m_far), bits(wave->m_fast), bits(wave->m_open), bits(wave->m_so.m_stays));
        }
        const Vector3 at = entity.place.place();
        std::printf("at %x %x\n.\n", bits(at.x), bits(at.y));
    }
}

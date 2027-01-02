// How the Grapple Beam comes to be, on the requests of tests/world/grapple_begins.py, which has the original's side. The two sources of the game are compiled into this program with what makes an entity and a
// model stood in for. stdin: a request to a line; stdout: what was called, what is kept, and a line with a dot.
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/scene.h"
#include "game/reflection/declare.h"
#include "game/world/entity_lists.h"
#define private public                               // the piece is made once more by itself
#include "game/world/grapple_beam.h"
#undef private

namespace msr::game {
namespace {

CEntity *g_makes, *g_before;
void say_who_goes() {
    for (const CEntity* const each : std::exchange(game_entities().m_going, {})) std::puts(each == g_before ? "the one before goes" : "another goes");
}
CEntity* shim_make_entity(EntityLists&, const char* name, CCharClass*, uint8_t flags) { return say_who_goes(), std::printf("makes %s %x\n", name, flags), g_makes; }
HeldModel* g_model;
HeldModel* shim_make_held_model(const StringId& model, const StringId& folder) {
    std::printf("looks in %s\nloads %s\n", folder.c_str(), model.c_str());
    return g_model = new HeldModel;
}

}  // namespace
}  // namespace msr::game

#define make_entity shim_make_entity
#include "../../src/game/combat/guns.cpp"
#undef make_entity
#define sum sum_too                                  // both sources have one of their own
#define make_held_model shim_make_held_model
#include "../../src/game/world/grapple_beam.cpp"
#undef make_held_model
#undef sum

using namespace msr;
using namespace msr::game;

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t its = 0; return words >> its, its; };
        g_frame_drawing = nullptr;
        if (what == "gun") {
            CEntity &before = *new CEntity, &made = *new CEntity, &hers = *new CEntity;      // they stay to the end
            CCharClassComponent& says = *new CCharClassComponent;
            auto& gun = *new CGrappleBeamGun;
            gun.m_entity = &hers, g_before = &before;
            const uint32_t had = next();
            if (had == 1) gun.m_beam = EntityHandle(&before);
            g_makes = next() ? &made : nullptr;
            const bool has_part = next(), is_beam = next();
            auto& beam = *new CGrappleBeamComponent;
            auto& other = *new CWeaponMovement;
            CComponent& flies = is_beam ? static_cast<CComponent&>(beam) : other;
            says.name = StringId("MOVEMENT"), flies.settings = &says, flies.entity = &made;
            if (has_part) made.parts.append(&flies);
            gun.pre_begin_play();
            say_who_goes();
            const CEntity* const now = gun.m_beam.get();
            std::printf("has %s %d by %d %d\n", !now ? "none" : now == &made ? "it" : "another", now && gun.beam() == &beam, beam.m_gun == &gun, beam.m_samus.get() == &hers);
        } else {
            CTunableGrappleBeamComponent::s_tunable.max_length = std::bit_cast<float>(next());
            g_frame_drawing = new FrameDrawing;
            g_frame_drawing->m_scene = new Scene;
            auto& beam = *new CGrappleBeamComponent;    // it stays, as there is no large pool that it could give its places back to
            ScenePass& world = *g_frame_drawing->m_scene->m_passes[kPassWorld];
            if (world.m_objects.size() == 1) std::printf("stands in %d\n", pass_of(g_model->m_marks));
            std::printf("looks there no longer\nshown %d\nin the pool %d\n", g_model->m_object.m_shown, g_model->m_object.m_item->m_in_pool);
            bool empty = true;
            for (const PoolItem* const each : beam.m_pieces) empty = empty && !each;
            std::printf("room for %u empty %d has it %d\n", uint32_t(beam.m_pieces.size()), empty, beam.m_piece == g_model);
            beam.make_piece();
            std::puts("once");
        }
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);
}

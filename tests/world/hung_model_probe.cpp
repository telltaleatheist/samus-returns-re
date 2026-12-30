// A model that hangs on a joint of another's, on the requests of tests/world/hung_model.py, which has the original's side. stdin: a command to a line; stdout: where it is.
#include <bit>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "made_up_joints.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 three() { const float x = real(), y = real(), z = real(); return {x, y, z}; }
};

struct Updater : CModelUpdaterComponent {
    using CModelUpdaterComponent::link_to;
};

}  // namespace

int main() {
    crt::set_game_float_mode();
    g_game = new GameObject;                         // all of these stay to the end
    CEntity &carrier = *new CEntity, &entity = *new CEntity;
    auto& joints = *new MadeUpJoints({"hand"});
    carrier.name = StringId("Carrier");
    carrier.ways[size_t(Way::kModelUpdater)] = &joints.m_part;
    game_entities().add(&carrier);
    game_entities().settle();
    auto& updater = *new Updater;
    updater.entity = &entity;
    HeldModel& held = *new HeldModel;
    ModelObject& looks = *new ModelObject;
    held.m_object.m_item->m_drawn = &looks, updater.m_held = &held;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "joint") {
            joints.place([&] { return words.real(); });
            joints.m_held.m_attachment.carry();
        } else if (what == "links") {
            MemoryStream given;
            for (const std::string& each : {std::string("Carrier"), std::string(words.next() ? "hand" : "nowhere")}) given.write(each.c_str(), uint32_t(each.size() + 1));
            const uint8_t stays = 0;
            given.write(&stays, 1);
            for (int i = 0; i < 7; ++i) {
                const uint32_t one = words.next();
                given.write(&one, i == 3 ? 1 : 4);
            }
            given.move_to(0);
            updater.link_to(given);
        } else if (what == "unlinks") {
            updater.unlink();
        } else if (what == "puts") {
            held.set_place(words.three()), held.set_angles(words.three());
        } else if (what == "is") {
            held.m_object.m_on = words.next(), held.m_object.m_shown = words.next();
        }
        const Vector3 at = held.m_object.m_place.place(), angles = held.m_object.m_place.angles();
        std::printf("at %x %x %x %x %x %x hangs %d%d\n", bits(at.x), bits(at.y), bits(at.z), bits(angles.x), bits(angles.y), bits(angles.z), updater.m_hangs_on.get() != nullptr, held.m_attachment.m_carrier != nullptr);
        std::fflush(stdout);
    }
}

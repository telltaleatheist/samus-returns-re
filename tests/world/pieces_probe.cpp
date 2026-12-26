// Our pieces of ice on the requests of tests/world/pieces.py, which has the original's side. stdin: a command to a line, numbers as their bits; stdout: after each what the movement keeps and where the piece is.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/held_model.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/world/actor_classes.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/fake_physics_movement.h"
#include "game/world/flying_pieces.h"
#include "game/world/model_component.h"

extern "C" {
#include "lauxlib.h"
}

using namespace msr;
using namespace msr::game;

namespace {

uint32_t seed = 0;

struct Meeting {
    Vector3 at, off;
};
struct Meets : CFakePhysicsMovement {
    bool meets(float, Vector3* at, Vector3* off) override {
        if (meeting) *at = meeting->at, *off = meeting->off;
        return meeting.has_value();
    }
    std::optional<Meeting> meeting;
};

struct Piece {
    CEntity entity;
    CCharClassMovementComponent settings;
    std::unique_ptr<CFakePhysicsMovement> moves;
    explicit Piece(bool own) : moves(own ? std::make_unique<CFakePhysicsMovement>() : std::make_unique<Meets>()) {
        moves->entity = &entity, moves->settings = &settings;
        entity.ways[static_cast<size_t>(Way::kMovement)] = moves.get();
    }
};

// Every actor file: "ice_casquery", with its movement alone.
struct Actor : file::Storage {
    static std::vector<uint8_t> made() {
        std::vector<uint8_t> data;
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const char* what) { to.write(what, static_cast<uint32_t>(std::string(what).size() + 1)); };
        text("MSAD123"), text("ice_casquery"), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Weapons"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text("MOVEMENT"), text("CFakePhysicsMovement");
        put(int32_t{0}), put(0.0f), put(int32_t{0}), put(int32_t{0});
        put(int32_t{0});                                 // no actions
        data.resize(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string&, std::vector<uint8_t>* out) override { return *out = made(), file::Status::Ok; }
    file::Status size(const std::string&, uint64_t* out) override { return *out = made().size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }
void say(const Vector3& v) { std::printf(" %x %x %x", bits(v.x), bits(v.y), bits(v.z)); }
template <class... Each> void say_all(Each... each) { (std::printf(" %x", each), ...); }

void show(Piece& piece) {
    const CFakePhysicsMovement& m = *piece.moves;
    std::printf("numbers"), say_all(bits(m.m_waits_for), bits(m.m_time_factor)), say(m.m_gravity), say_all(bits(m.m_mass)), say(m.m_speeds_up), say(m.m_flies), say_all(bits(m.m_fastest), bits(m.m_presses));
    say_all(uint32_t(m.m_most_meetings), uint32_t(m.m_meetings)), say(m.m_lies), say(m.m_turns), say(m.m_way), say(m.m_along_way), say(m.m_along_way_turns), say_all(bits(m.m_lasts), bits(m.m_since_begun));
    std::printf("\nswitches %d %d %d %d %d %d %d %d %d\nreal", m.m_moves, m.m_falls, m.m_lies_down, m.m_lies_x, m.m_lies_y, m.m_lies_z, m.m_turns_by_speed, m.m_looks_along_way, m.m_bounces);
    say(m.real_speed), say_all(bits(m.real_speed_length)), say(m.origin), say(m.origin_angles);
    std::printf("\nat"), say(piece.entity.place.place()), say(piece.entity.place.angles()), say_all(bits(piece.entity.mC0), uint32_t(piece.entity.is_going));
    std::printf("\ndrew %x\n.\n", seed);
    std::fflush(stdout);
}

}  // namespace

// In place of the game's.
int32_t msr::crt::random() { return static_cast<int32_t>(seed = (seed * 1103515245u + 12345u) & 0x7FFFFFFFu); }
void msr::crt::seed_random(uint32_t) {}

// Without files: a model that says which of its parts is seen.
HeldModel::~HeldModel() = default;
void HeldModel::show_part(const StringId& name, bool shown) { std::printf("%s %s\n", shown ? "shows" : "hides", name.c_str()); }
HeldModel* msr::game::make_held_model(const StringId&, const StringId&) { return new HeldModel; }
HeldModel* msr::game::hold_model(resource::Resource*) { return nullptr; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    Actor file;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses& classes = *new ActorClasses(files);
    g_actor_classes = &classes;
    EntityStore& store = *new EntityStore(game_entities(), classes);   // both stay to the end
    const StringId kPiece("ice_casquery");
    store.make(*classes.load(kPiece, "memory:ice_casquery"), false);
    store.put_back(*store.take(kPiece));             // only what was used before begins anew
    CModelUpdaterComponent model;
    model.m_held = new HeldModel;
    store.kept().find(kPiece)->value->rows[0].entity->ways[static_cast<size_t>(Way::kModelUpdater)] = &model;
    std::unique_ptr<Piece> piece;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        if (what == "new") {
            game_entities().m_going.clear();         // the one before is of the test, not of the lists
            const bool own = next();
            seed = next();
            piece = std::make_unique<Piece>(own);
        } else if (what == "renew") {
            piece->moves->renew();
        } else if (what == "numbers") {
            CFakePhysicsMovement& m = *piece->moves;
            m.m_waits_for = real(), m.m_time_factor = real(), m.m_gravity = three(), m.m_mass = real(), m.m_speeds_up = three(), m.m_flies = three(), m.m_fastest = real(), m.m_presses = real();
            m.m_most_meetings = int32_t(next()), m.m_meetings = int32_t(next()), m.m_lies = three(), m.m_turns = three(), m.m_way = three(), m.m_along_way = three(), m.m_along_way_turns = three();
            m.m_lasts = real(), m.m_since_begun = real();
            for (bool* const each : {&m.m_moves, &m.m_falls, &m.m_lies_down, &m.m_lies_x, &m.m_lies_y, &m.m_lies_z, &m.m_turns_by_speed, &m.m_looks_along_way, &m.m_bounces}) *each = next();
        } else if (what == "stands") {
            piece->entity.place.put_at(three()), piece->entity.place.take_angles(three()), piece->entity.mC0 = real();
        } else if (what == "step") {
            const float delta = real();
            const bool met = next();
            const Vector3 at = three(), off = three();
            if (auto* const its = dynamic_cast<Meets*>(piece->moves.get())) its->meeting = met ? std::optional<Meeting>({at, off}) : std::nullopt;
            piece->moves->step(delta);
        } else if (what == "pieces") {
            piece->entity.place.put_at(three());
            const Vector3 least = three(), most = three();
            auto& kept = *store.kept().find(kPiece)->value;
            const int32_t at_rest = kept.at_rest;
            for (int i = 0; i < 5; ++i) {            // the store has one: it goes back each time
                fly_off_in_pieces(piece->entity, kPiece, 1, least, most);
                CEntity& one = *kept.rows[0].entity;
                const auto& m = *static_cast<const CFakePhysicsMovement*>(one.way(Way::kMovement));
                std::printf("piece"), say(one.place.place()), say(m.m_flies), say_all(bits(m.m_lasts), uint32_t(m.m_most_meetings), bits(m.m_presses)), say(m.m_turns), std::puts("");
                store.put_back(one);
                kept.at_rest = at_rest;
            }
        }
        show(*piece);
    }
    std::_Exit(0);
}

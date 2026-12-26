// Our bombs of the Morph Ball on the requests of tests/world/bombs.py, which has the original's side. stdin: a command to a line, numbers as their bits; stdout: after each
// what the bomb's movement keeps and where it is.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/combat/guns.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/lua/script_garbage.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/actor_classes.h"
#include "game/world/bomb_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/inventory_component.h"

extern "C" {
#include "lauxlib.h"
}

using namespace msr;
using namespace msr::game;

namespace {

struct Model : CComponent {
    bool seen = true;
    void set_visible(bool visible) override { seen = visible; }
};

struct Lying {
    CEntity entity;
    CCharClassWeaponMovement settings;
    Model model;
    CBombMovement* moves;
    Lying() {
        settings.name = StringId("MOVEMENT");
        settings.m_kinds = 0x5A;
        auto its = std::make_unique<CBombMovement>();
        moves = its.get();
        its->take_settings(&settings, false);
        entity.add(std::move(its));
        entity.ways[static_cast<size_t>(Way::kModelUpdater)] = &model;
        entity.on = true, entity.waits_for_group = false;
    }
};

struct Ball {
    CEntity entity;
    CMovementComponent moves;
    CInventoryComponent items;
    Collider floor;
    CBombGun gun;
    Ball() {
        entity.ways[static_cast<size_t>(Way::kMovement)] = &moves, entity.ways[static_cast<size_t>(Way::kInventory)] = &items;
        gun.m_entity = &entity;
        game_entities().m_player = EntityHandle(&entity), game_entities().m_second_player = EntityHandle(&entity);
    }
};

void text(MemoryStream& to, const std::string& what) { to.write(what.c_str(), static_cast<uint32_t>(what.size() + 1)); }

// The one actor file there is, "bomb": kept in store, one of it, with its movement and no settings.
struct Actor : file::Storage {
    std::vector<uint8_t> data;
    Actor() {
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        text(to, "MSAD123"), text(to, "bomb"), text(to, "");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text(to, "Weapons"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text(to, "MOVEMENT"), text(to, "CBombMovement");
        put(int32_t{0}), put(0.0f), put(int32_t{0}), put(int32_t{0});
        put(int32_t{0});                                 // no actions
        data.resize(to.size());
        to.move_to(0), to.read(data.data(), to.size());
    }
    file::Status read(const std::string&, std::vector<uint8_t>* out) override { return *out = data, file::Status::Ok; }
    file::Status size(const std::string&, uint64_t* out) override { return *out = data.size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

void say(const char* what, std::initializer_list<uint32_t> all) {
    std::printf("%s", what);
    for (const uint32_t each : all) std::printf(" %x", each);
    std::printf("\n");
}
uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }
void say(const char* what, const Vector3& v) { say(what, {bits(v.x), bits(v.y), bits(v.z)}); }

void show(Lying& all) {
    const CBombMovement& m = *all.moves;
    say("speed", m.speed), say("added", m.added), say("air", {m.in_air, bits(m.seconds_in_air), bits(m.seconds_on_ground)});
    say("numbers", {bits(m.m_farthest), bits(m.m_grows_for), bits(m.m_stays_for), bits(m.m_waits_for)});
    say("bomb", {m.m_is_held, m.m_went_off, bits(m.m_radius), bits(m.m_waited), bits(m.m_stayed), bits(m.m_turns)});
    say("hits", {bits(m.m_hit.m_damage), m.m_hit.m_kinds, bits(m.m_hit.m6C), bits(m.m_hit.m70), bool(m.m_shooter)});
    say("at", all.entity.place.place()), say("angles", all.entity.place.angles());
    say("going", {all.entity.is_going, all.model.seen});
    std::printf(".\n");
    std::fflush(stdout);
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();              // making an entity collects the scripts' garbage
    Actor file;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses classes(files);
    EntityStore& store = *new EntityStore(game_entities(), classes);   // stays to the end, as does its class
    CCharClass& stored = *classes.load(StringId("bomb"), "memory:bomb");
    store.make(stored, false);
    Ball& ball = *new Ball;
    std::unique_ptr<Lying> all;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        std::vector<uint32_t> given;
        for (uint32_t each; words >> each;) given.push_back(each);
        const auto number = [&](size_t i) { return std::bit_cast<float>(given.at(i)); };
        const auto place = [&](size_t i) { return Vector3{number(i), number(i + 1), number(i + 2)}; };
        const auto stands = [&] {                    // the ball: where, how wide, and what is under it, if anything is
            ball.entity.place.put_at(place(0)), ball.entity.mC0 = number(3);
            ball.moves.kept_touch = {};
            if (given[4]) ball.moves.kept_touch.m_collider = Handle<Collider>(&ball.floor);
            ball.moves.kept_touch.m_contact.m_toward = place(5);
        };
        if (what == "new") {
            game_entities().m_going.clear();         // the one before is of the test, not of the lists
            all = std::make_unique<Lying>();
        } else if (what == "renew") {
            game_entities().m_going.clear();
            all->entity.is_going = false, all->model.seen = true;
            all->moves->renew();
        } else if (what == "numbers") {
            CBombMovement& m = *all->moves;
            m.m_farthest = number(0), m.m_grows_for = number(1), m.m_stays_for = number(2), m.m_waits_for = number(3);
        } else if (what == "speed") {
            all->moves->speed = place(0), all->moves->m_turns = number(3);
        } else if (what == "held") {
            all->moves->m_is_held = given[0] != 0;
        } else if (what == "laid") {
            stands();
            all->entity.mC0 = number(8);
            Vector3 at{1, 1, 1}, angles{1, 1, 1};
            all->moves->where_laid(ball.entity, &at, &angles);
            all->entity.put_at(at), all->entity.face(angles);
        } else if (what == "fire") {                 // the ball, the bomb's three numbers, the time, that of the last one, the seconds between, the item, and how many are at rest
            stands();
            CTunableBomb& numbers = CTunableBomb::s_tunable;
            numbers.damage = number(8), numbers.source.kinds = given[9], numbers.heat = number(10);
            g_game->m_game_time = number(11), ball.gun.m_fired_at = number(12), ball.gun.m_between = number(13);
            ball.items.set(StringId("ITEM_WEAPON_BOMB"), number(14));
            auto& kept = *store.kept().find(StringId("bomb"))->value;
            const int32_t at_rest = kept.at_rest;
            if (!given[15]) kept.at_rest = 0;
            const bool can = ball.gun.can_fire(), left = ball.gun.fire({});
            say("fires", {can, left});
            if (left) {
                CEntity& bomb = *kept.rows[0].entity;
                const auto& its = *static_cast<const CBombMovement*>(bomb.way(Way::kMovement));
                say("shot", {its.m_shooter.get() == &ball.entity, bits(its.m_hit.m_damage), its.m_hit.m_kinds, bits(its.m_hit.m6C), bits(its.m_hit.m70)});
                say("at", bomb.place.place()), say("angles", bomb.place.angles());
                store.put_back(bomb);
            }
            kept.at_rest = at_rest;
        } else {
            all->moves->step(number(0));
        }
        show(*all);
    }
}

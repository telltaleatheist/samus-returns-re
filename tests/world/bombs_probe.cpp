// Our bombs of the Morph Ball on the requests of tests/world/bombs.py, which has the original's side. stdin: a command to a line, numbers as their bits; stdout: after each
// what the bomb's movement keeps and where it is.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "effects_noted.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/guns.h"
#include "game/engine/fades.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/lua/script_garbage.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/bomb_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/fx_component.h"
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

// The explosion that its actor file has it hold, off until it goes off.
struct Explosion : EffectObject {
    Explosion() { m_on = false, system.set_emits(false); }
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3& scale) override { size = scale; }
    void set_on(bool on) override { m_on = on; }
    void show_file(resource::Resource*) override {}
    DrawnItem* item() override { return nullptr; }
    ParticleSystem* particles() override { return &system; }
    void restart() override { ++restarts; }
    ParticleSystem system;
    Vector3 size{1, 1, 1};
    uint32_t restarts = 0;
};

CPowerBombMovement* power(CBombMovement& its) { return dynamic_cast<CPowerBombMovement*>(&its); }

struct Lying {
    CEntity entity;
    CCharClassWeaponMovement settings;
    Model model;
    CBombMovement* moves;
    explicit Lying(bool power) {
        settings.name = StringId("MOVEMENT");
        settings.m_kinds = 0x5A;
        std::unique_ptr<CBombMovement> its = power ? std::make_unique<CPowerBombMovement>() : std::make_unique<CBombMovement>();
        moves = its.get();
        its->take_settings(&settings, false);
        entity.add(std::move(its));
        entity.ways[static_cast<size_t>(Way::kModelUpdater)] = &model;
        effects.entity = &entity;
        effects.m_kept.push_back({.m_effect = &explosion, .m_name = StringId("explosion")});
        entity.ways[static_cast<size_t>(Way::kFX)] = &effects;
        entity.on = true, entity.waits_for_group = false;
    }
    ~Lying() { effects.m_kept.clear(); }
    HeldEffect explosion{std::make_unique<Explosion>(), HeldEffect::kOfParticles | kNoPass};
    CFXComponent effects;
};

struct Ball {
    CEntity entity;
    CMovementComponent moves;
    CInventoryComponent items;
    Collider floor;
    CBombGun plain;
    CPowerBombGun power;
    Ball() {
        entity.ways[static_cast<size_t>(Way::kMovement)] = &moves, entity.ways[static_cast<size_t>(Way::kInventory)] = &items;
        plain.m_entity = power.m_entity = &entity;
        power.m_left_item = StringId("ITEM_WEAPON_POWER_BOMB_CURRENT");
        game_entities().m_player = EntityHandle(&entity), game_entities().m_second_player = EntityHandle(&entity);
    }
};

void text(MemoryStream& to, const std::string& what) { to.write(what.c_str(), static_cast<uint32_t>(what.size() + 1)); }

// The actor files "bomb" and "powerbomb": kept in store, one of each, with its movement and no settings.
struct Actor : file::Storage {
    static std::vector<uint8_t> made(const std::string& name) {
        std::vector<uint8_t> data;
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        text(to, "MSAD123"), text(to, name), text(to, "");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text(to, "Weapons"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text(to, "MOVEMENT"), text(to, name == "bomb" ? "CBombMovement" : name == "powerbomb" ? "CPowerBombMovement" : name == "bombqueen" ? "CBombQueenMovement" : "CPowerBombQueenMovement");
        put(int32_t{0}), put(0.0f), put(int32_t{0}), put(int32_t{0});
        put(int32_t{0});                                 // no actions
        data.resize(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return *out = made(path), file::Status::Ok; }
    file::Status size(const std::string& path, uint64_t* out) override { return *out = made(path).size(), file::Status::Ok; }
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
    say_effects();
    const CBombMovement& m = *all.moves;
    say("speed", m.speed), say("added", m.added), say("air", {m.in_air, bits(m.seconds_in_air), bits(m.seconds_on_ground)});
    say("numbers", {bits(m.m_farthest), bits(m.m_grows_for), bits(m.m_stays_for), bits(m.m_waits_for)});
    say("bomb", {m.m_is_held, m.m_went_off, bits(m.m_radius), bits(m.m_waited), bits(m.m_stayed), bits(m.m_turns)});
    say("rides", {bool(m.m_rides), bits(m.m_ground_angle)});
    say("hits", {bits(m.m_hit.m_damage), m.m_hit.m_kinds, bits(m.m_hit.m6C), bits(m.m_hit.m70), bool(m.m_shooter)});
    say("at", all.entity.place.place()), say("angles", all.entity.place.angles());
    say("going", {all.entity.is_going, all.model.seen});
    const FadeRectangle& flash = *g_game->m_second_fade.m_rectangle;
    say("flash", {g_game->m_second_fade.m_is_out, static_cast<uint32_t>(std::lround(flash.m_length * 1000)), bits(flash.m_from.r), bits(flash.m_from.a), bits(flash.m_to.a)});
    auto& held = static_cast<Explosion&>(all.explosion.m_object);
    say("explosion", {held.m_on, held.system.m_emits, held.restarts}), say("as large as", held.size);
    if (const CPowerBombMovement* const its = power(*all.moves))
        say("wave", {its->m_waits, its->m_grows, bits(its->m_reach), bits(its->m_alerts_ball_within), bits(its->m_farthest_reach), bits(its->m_reach_speed)});
    std::printf(".\n");
    std::fflush(stdout);
}

const ActionCall::Span* tagged = nullptr;             // what the ball's action says of the actor

}  // namespace

bool msr::game::action_has(const CEntity&, const char*) { return false; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char* name) { return std::string(name).ends_with("Bomb CharClass") ? tagged : nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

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
    for (const char* const name : {"bomb", "powerbomb", "bombqueen", "powerbombqueen"}) store.make(*classes.load(StringId(name), (std::string("memory:") + name).c_str()), false);
    g_game->m_second_fade.m_rectangle = new FadeRectangle;
    constexpr float kWhite[3] = {1, 1, 1};
    g_game->m_second_fade.fade_in(0, 0, 0.15f, kWhite);
    Ball& ball = *new Ball;
    ball.floor.m_shape = std::make_unique<CircleShape>();
    std::unique_ptr<Lying> all;
    Collider& ground = *new Collider;
    ground.m_shape = std::make_unique<CircleShape>();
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
            all = std::make_unique<Lying>(given[0] != 0);
        } else if (what == "renew") {
            game_entities().m_going.clear();
            all->entity.is_going = false, all->model.seen = true;
            all->moves->put_away();
            all->moves->renew();
        } else if (what == "numbers") {
            CBombMovement& m = *all->moves;
            m.m_farthest = number(0), m.m_grows_for = number(1), m.m_stays_for = number(2), m.m_waits_for = number(3);
            if (CPowerBombMovement* const its = power(m)) its->m_farthest_reach = number(4), its->m_reach_speed = number(5);
        } else if (what == "effect") {
            all->moves->m_effect = StringId(given[0] ? "boom" : ""), all->entity.drift_factor = number(1);
        } else if (what == "speed") {
            all->moves->speed = place(0), all->moves->m_turns = number(3);
        } else if (what == "ground") {
            for (Matrix* const its : {&ground.m_place, &ground.m_shape->m_place}) {
                *its = Matrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
                for (size_t i = 0; i < 12; ++i) its->rows[i / 4][i % 4] = number(i + (its == &ground.m_place ? 0 : 12));
            }
        } else if (what == "rides") {
            all->moves->ride(given[0] ? &ground : nullptr);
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
            const bool is_power = power(*all->moves) != nullptr;
            const auto takes = [&](auto& numbers) { numbers.damage = number(8), numbers.source.kinds = given[9], numbers.heat = number(10); };
            if (is_power) takes(CTunablePowerBomb::s_tunable);
            else takes(CTunableBomb::s_tunable);
            CGun& gun = is_power ? static_cast<CGun&>(ball.power) : ball.plain;
            const StringId item(is_power ? "ITEM_WEAPON_POWER_BOMB_CURRENT" : "ITEM_WEAPON_BOMB");
            g_game->m_game_time = number(11), gun.m_fired_at = number(12), gun.m_between = number(13);
            ball.items.set(item, number(14));
            const std::string usual = is_power ? "powerbomb" : "bomb", names = given[17] > 2 ? usual + "queen" : usual;
            ActionCall::Span says;
            says.arguments = std::make_unique<NamedValues>();
            if (given[17] > 2) says.arguments->set(StringId("CharClass"), names.c_str());
            tagged = given[17] > 1 ? &says : nullptr;
            auto& kept = *store.kept().find(StringId(is_power ? usual.c_str() : names.c_str()))->value;
            const int32_t at_rest = kept.at_rest;
            if (!given[15]) kept.at_rest = 0;
            ball.floor.m_place = ground.m_place, ball.floor.m_shape->m_place = ground.m_shape->m_place, ball.floor.m_layers = uint16_t(given[16]);
            const bool can = gun.can_fire(), left = gun.fire({});
            say("fires", {can, left});
            if (left) {
                std::printf("actor %s\n", names.c_str());
                say("left", {bits(ball.items.amount(item))});
                CEntity& bomb = *store.kept().find(StringId(names.c_str()))->value->rows[0].entity;
                const auto& its = *static_cast<const CBombMovement*>(bomb.way(Way::kMovement));
                say("goes round", {bool(its.m_rides), bits(its.m_ground_angle)});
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

// The part of a thing that the player uses, and those of Samus's ship, of a save station, of an elevator and of the places that fill her up, on the requests of tests/world/usables.py, which has the original's side. stdin: a request to a line, its parts apart by tabs; stdout: what it does and
// keeps, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/file/storage.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/world/action_by_name.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/elevator_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"
#include "game/world/recharge_components.h"
#include "game/world/save_station_component.h"
#include "game/world/script_component.h"
#include "game/world/ship_recharge_component.h"
#include "game/world/smart_object.h"
#include "game/world/sound_there.h"
#include "game/world/special_energy_component.h"
#include "game/world/teleporter_component.h"
#include "game/world/usable_component.h"
#include "game/menus/menu_manager.h"
#include "game/menus/tank_signs.h"
#include "panels_noted.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kKnown[] = {"", "a", "b", "c", "d", "e", "leftuseinit", "rightuseinit", "waiting", "useend", "relax", "useelevatorendup", "useelevatorenddown", "initopenelevator"};
constexpr const char* kItems[] = {"ITEM_WEAPON_MISSILE_MAX", "ITEM_WEAPON_MISSILE_CURRENT", "ITEM_WEAPON_SUPER_MISSILE_MAX", "ITEM_WEAPON_SUPER_MISSILE_CURRENT", "ITEM_WEAPON_POWER_BOMB_MAX", "ITEM_WEAPON_POWER_BOMB_CURRENT"};
constexpr const char* kTanks[] = {"ITEM_RESERVE_TANK_LIFE_ACTIVE", "ITEM_RESERVE_TANK_LIFE_FULL", "ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE", "ITEM_RESERVE_TANK_SPECIAL_ENERGY_FULL", "ITEM_RESERVE_TANK_MISSILE_ACTIVE",
                                  "ITEM_RESERVE_TANK_MISSILE_FULL"};
constexpr const char* kStations[] = {"LE_Teleporter_00_01", "LE_Teleporter_01_01", "LE_Teleporter_02_02"};
constexpr const char* kMusic = "streams/music/matad_jintojo_32728k.wav";
constexpr const Texture* kNoPictures[3]{};
const std::vector<StringId> kEffects{StringId("x"), StringId("e")}, kEffectsOfPlace{StringId("eyeglowl"), StringId("eyeglowr"), StringId("recharge")};
std::set<std::string> g_can, g_plays, g_its_plays, g_whole, g_takes_hold;
const CEntity* g_samus;
bool g_may;

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

std::set<std::string> some(uint32_t which) {
    std::set<std::string> out;
    for (size_t i = 0; i < std::size(kKnown); ++i)
        if (which >> i & 1) out.insert(kKnown[i]);
    return out;
}

// The game may be saved here, and nothing is written: a request is dropped as soon as it was seen.
struct Nowhere : file::Storage {
    file::Status read(const std::string&, std::vector<uint8_t>*) override { return file::Status::NotFound; }
    file::Status size(const std::string&, uint64_t*) override { return file::Status::NotFound; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
} nowhere;

struct Effect : EffectInPass {
    explicit Effect(const char* its_name) : name(its_name) {}
    void set_on(bool on) override {
        std::printf("effect %s %d\n", name, on);
        m_on = on;
    }
    void restart() override { std::printf("effect %s begins again\n", name); }
    const char* name;
};

// What the map's legend has under that name.
std::string sign(const char* name) {
    int32_t value = 0;
    return g_game->m_board.get(StringId("Legend").hash(), StringId(name), &value) ? std::to_string(value) : "-";
}

// The state's own functions are asked for from outside, as the original's table is.
struct Open {
    virtual ~Open() = default;
    virtual void hears(const std::string& what) = 0;
    virtual void show() const = 0;
};
template <class Of>
struct OpenUsable : Of, Open {
    void hears(const std::string& what) override {
        if (what == "accepted") this->was_accepted();
        else if (what == "declined") this->was_declined();
        else if (what == "refused") this->was_refused();
        else if (what == "told") this->was_told();
        else if constexpr (requires { this->m_has_saved; }) this->m_has_saved = true;
    }
    void show() const override {
        std::printf("state %u moves %d %x %x %x %x %x player %d timed %d %x found %d active %d", this->state(), this->m_moves_player, bits(this->m_move_seconds), bits(this->m_moved_for), bits(this->m_moves_from.x), bits(this->m_moves_from.y),
                    bits(this->m_moves_from.z), bool(this->m_player), this->m_is_timed, bits(this->m_seconds_left), this->m_was_found, this->m_is_active);
        if constexpr (std::is_same_v<Of, CShipRechargeComponent>) std::printf(" asked %d waits %d saved %d %x", this->m_asked_to_save, this->m_only_waits, this->m_has_saved, bits(this->m_leaves_for));
        if constexpr (std::is_same_v<Of, CSaveStationUsableComponent>) {
            std::printf(" saved %d %x music %d sign %s effects", this->m_has_saved, bits(this->m_leaves_for), music_stream_is_there(kMusic), sign("savestation").c_str());
            for (const auto& each : static_cast<CFXComponent*>(this->entity->way(Way::kFX))->m_kept) std::printf(" %d %d", each.m_effect->m_object.m_on, each.m_was_on);
            if (saving().is_going_on()) {
                String key(""), start("");
                g_game->m_saved_board.get(StringId("PLAYER").hash(), StringId("CheckPointKey"), &key), g_game->m_saved_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &start);
                std::printf(" saves %s %s", key.c_str(), start.c_str());
                saving().keep_in(&nowhere);
            }
        }
        if constexpr (std::is_same_v<Of, CTeleporterUsableComponent>) {
            std::printf(" another %d %x %x", this->m_knows_another, bits(this->m_brightens_for), bits(this->m_seconds_to_brighten));
            const DrawnModel& drawn = *this->entity->way(Way::kModelUpdater)->drawn_model();
            for (const uint32_t i : {0u, 1u}) {
                std::printf(" %s", i ? "glow" : "flow");
                for (int channel = 0; channel < 4; ++channel) std::printf(" %x", bits(drawn.model()->m_materials[i].m_mix[0][channel]));
                for (const MixChange& each : std::span(drawn.m_changes, drawn.m_change_count)) {
                    if (each.m_material != i) continue;
                    std::printf(" to");
                    for (const float to : each.m_to) std::printf(" %x", bits(to));
                    std::printf(" in %x", bits(each.m_seconds));
                }
            }
            std::printf(" stations");
            bool is_first = true;
            NamedValues& kept = g_game->m_board.section(teleport_locations().hash()).values;
            for (const NamedValues::Entry& each : kept.entries()) {
                if (std::exchange(is_first, false)) continue;
                String text("yes");
                if (each.kind == 's') kept.get(each.id, &text);
                for (const char* const name : kStations)
                    if (StringId(name).hash() == each.id) std::printf(" %s=%s", name, text.c_str());
            }
        }
        if constexpr (requires { this->m_recharge_effect; }) {
            std::printf(" sign %s effects", sign(std::is_same_v<Of, CLifeRechargeComponent> ? "energyrecharge" : "ammorecharge").c_str());
            for (const auto& each : static_cast<CFXComponent*>(this->entity->way(Way::kFX))->m_kept) std::printf(" %d %d", each.m_effect->m_object.m_on, static_cast<const EffectInPass&>(each.m_effect->m_object).m_off_at_end);
        }
    }
};

struct Smart : CSmartObjectComponent {
    void usable_was_found() override { std::puts("the thing is told"); }
};

struct Updater : CComponent {
    DrawnModel* drawn_model() override { return &model; }
    DrawnModel model;
};

struct Life : CLifeComponent {
    void set_life(float life, bool tells) override { std::printf("life %x %d\n", bits(life), tells); }
    HitResult hit(Hit&) override { return {}; }
};

struct Level {
    SoundsNoted sounds;
    explicit Level(const std::vector<std::string>& given)
        : is_ship(given[1] == "ship"), is_station(given[1] == "station"), is_elevator(given[1] == "elevator"), is_teleporter(given[1] == "teleporter"), fills(is_ship || given[1] == "ammo" || given[1] == "life"), kept_its(is_elevator ? std::unique_ptr<CCharClassUsableComponent>(new CCharClassElevatorUsableComponent) : is_station ? std::unique_ptr<CCharClassUsableComponent>(new CCharClassSaveStationUsableComponent) : std::make_unique<CCharClassShipRechargeComponent>()), its(*kept_its),
          kept_part(is_elevator ? std::unique_ptr<CUsableComponent>(new OpenUsable<CElevatorUsableComponent>) : is_ship ? std::unique_ptr<CUsableComponent>(new OpenUsable<CShipRechargeComponent>) : is_station ? std::unique_ptr<CUsableComponent>(new OpenUsable<CSaveStationUsableComponent>) : is_teleporter ? std::unique_ptr<CUsableComponent>(new OpenUsable<CTeleporterUsableComponent>) : given[1] == "ammo" ? std::unique_ptr<CUsableComponent>(new OpenUsable<CAmmoRechargeComponent>) : given[1] == "life" ? std::unique_ptr<CUsableComponent>(new OpenUsable<CLifeRechargeComponent>)
                                                                                                                                                                                                          : std::make_unique<OpenUsable<CUsableComponent>>()),
          part(*kept_part) {
        saving().keep_in(is_station ? &nowhere : nullptr);
        end_music_stream();
        thing.ways[size_t(Way::kAudio)] = &sounds;
        thing.ways[size_t(Way::kFX)] = &effects, effects.entity = &thing;
        thing.on = true, thing.waits_for_group = false;
        for (const StringId& each : fills && !is_ship ? kEffectsOfPlace : kEffects) {
            auto* const one = held.emplace_back(std::make_unique<HeldEffect>(std::make_unique<Effect>(each.c_str()), HeldEffect::kOfParticles)).get();
            one->m_object.m_on = false;
            effects.m_kept.push_back({.m_effect = one, .m_name = each});
        }
        gun_its.name = StringId("GUN"), gun.settings = &gun_its;
        aeion_its.name = StringId("SPECIALENERGY"), aeion.settings = &aeion_its, aeion.entity = &player;
        player.name = StringId("Samus"), input.entity = &player;
        player.ways[size_t(Way::kLife)] = &life, player.ways[size_t(Way::kInventory)] = &items;
        for (const char* const each : kTanks) g_game->m_board.set(StringId("GAME").hash(), StringId(each), false);
        if (auto* const ship = dynamic_cast<CCharClassShipRechargeComponent*>(&its)) ship->m_save_success.set(given[6].c_str() + 1), ship->m_save_question.set(given[7].c_str() + 1);
        if (auto* const station = dynamic_cast<CCharClassSaveStationUsableComponent*>(&its)) station->m_save_effect = StringId(given[6].c_str() + 1);
        part.entity = &thing, smart.entity = &thing, script.entity = &thing;
        script.m_name.set("S");
        thing.name = StringId(given[2].c_str());
        thing.parts.append(&smart), smart.settings = &smart_its, smart_its.name = StringId("SMARTOBJECT");
        const auto text = [&given](size_t i) { return given[i].c_str() + 1; };
        String* const texts[] = {&its.m_question, &its.m_can_not_use, &its.m_success};
        for (size_t i = 0; i < 3; ++i) texts[i]->set(text(3 + i));
        StringId* const actions[] = {&its.m_prepare_left, &its.m_prepare_right, &its.m_use_begins, &its.m_usable_begins, &its.m_use, &its.m_usable, &its.m_use_leaves, &its.m_usable_leaves, &its.m_use_ends, &its.m_usable_ends,
                                     &its.m_use_idle};
        for (size_t i = 0; i < 11; ++i) *actions[i] = StringId(text(8 + i));
        if (auto* const elevator = dynamic_cast<CCharClassElevatorUsableComponent*>(&its)) {
            StringId* const its_own[] = {&elevator->m_usable_up, &elevator->m_usable_down, &elevator->m_usable_arrives_up, &elevator->m_usable_arrives_down};
            for (size_t i = 0; i < 4; ++i) *its_own[i] = StringId(text(19 + i));
            smart.m_script.set("S.All");
        }
        its.m_use_seconds = std::bit_cast<float>(uint32_t(std::stoul(given.back(), nullptr, 16)));
        part.take_settings(&its, false);
        part.entity = &thing;
        for (auto [entity, animation] : {std::pair{&player, &animations[0]}, std::pair{&thing, &animations[1]}}) {
            entity->ways[size_t(Way::kAnimation)] = animation;
            animation->entity = entity;
        }
        player.ways[size_t(Way::kMovement)] = &movement;
        if (is_teleporter) {
            flow.name = "MP_FlowAdditiveAlphaClipMtl00_00", glow.name = "MP_FXMeshMtl00_00";
            for (resource::ModelMaterial* const each : {&flow, &glow}) {
                std::copy_n(std::array{0.25f, 0.5f, 0.75f, 0.5f}.data(), 4, each->colors.mix[0]);
                model.m_materials.emplace_back(*each, kNoPictures);
            }
            updater.model.m_drawn = &model;
            part.ride_begins();                        // without a script it only forgets where the last one was to go
        }
        thing.ways[size_t(Way::kModelUpdater)] = &updater;
        g_takes_hold.clear();
        g_samus = &player;
    }
    ~Level() {
        updater.model.m_drawn = nullptr;
        effects.m_kept.clear();
        holds.m_asked = {};
        thing.parts.clear(), player.parts.clear(), player.ways.fill(nullptr), thing.ways.fill(nullptr);
        game_entities().m_player = {}, game_entities().m_first_player = {};
    }

    CEntity player, thing;
    CAnimationComponent animations[2];
    CMovementComponent movement;
    CAimComponent aim;
    CScriptComponent script;
    Smart smart;
    std::vector<std::unique_ptr<HeldEffect>> held;
    CFXComponent effects;
    CCharClassComponent smart_its, gun_its, aeion_its;
    Life life;
    CInventoryComponent items;
    CInputComponent input;
    CGunComponent gun;
    CGrabComponent holds;
    CSpecialEnergyComponent aeion;
    resource::ModelMaterial flow{}, glow{};
    ModelObject model;
    Updater updater;
    bool is_ship, is_station, is_elevator, is_teleporter, fills;
    std::unique_ptr<CCharClassUsableComponent> kept_its;
    CCharClassUsableComponent& its;
    std::unique_ptr<CUsableComponent> kept_part;
    CUsableComponent& part;
};

void forget(const char* section) {
    NamedValues& kept = g_game->m_board.section(StringId(section).hash()).values;
    kept.~NamedValues(), new (&kept) NamedValues;
}

void forget_stations() {
    forget("teleport_locations");
    g_game->m_board.section(teleport_locations().hash()).values.set_hash(Section::s_id_name.hash(), teleport_locations().hash());
}

void keep(uint32_t value) {
    forget("");
    if (value < 2) g_game->m_board.set(StringId().hash(), StringId(), value == 1);
}

void obey(Level& level, const std::vector<std::string>& given) {
    const std::string& what = given[0];
    const auto number = [&given](size_t i) { return uint32_t(std::stoul(given.at(i), nullptr, 16)); };
    const auto real = [&number](size_t i) { return std::bit_cast<float>(number(i)); };
    CUsableComponent& part = level.part;
    CEntity& player = level.player;
    if (what == "around") {
        game_entities().m_player = number(1) & 1 ? EntityHandle(&player) : EntityHandle();
        game_entities().m_first_player = number(1) & 2 ? EntityHandle(&player) : EntityHandle();
        level.thing.ways[size_t(Way::kScript)] = number(2) ? &level.script : nullptr;
        part.m_belongs_to = number(3) ? EntityHandle(&level.thing) : EntityHandle();
        g_may = number(4), g_can = some(number(5)), g_plays = some(number(6)), g_its_plays = some(number(7)), g_whole = some(number(14));
        player.ways[size_t(Way::kAim)] = number(8) ? &level.aim : nullptr;
        level.aim.m_state = AimState(number(8));
        player.place.m_angles.y = real(9);
        level.movement.look = {real(10), 0, 0};
        level.animations[0].m_motion.rows[0][0] = real(11);
        level.thing.place.m_matrix.rows[0][3] = real(12), level.thing.place.m_matrix.rows[1][3] = 7, level.thing.place.m_matrix.rows[2][3] = real(13);
    } else if (what == "goods") {
        level.life.m_life = real(1), level.life.m_most = real(2);
        for (size_t i = 0; i < 6; ++i) g_game->m_board.set(StringId("GAME").hash(), StringId(kTanks[i]), bool(number(3) >> i & 1));
        for (size_t i = 0; i < 6; ++i) level.items.set(StringId(kItems[i]), number(4) ? real(9 + i) : 0.0f);
        level.movement.real_speed.x = real(5);
        player.ways[size_t(Way::kInput)] = number(6) ? &level.input : nullptr;
        level.input.m_is_deaf = level.input.m_ignores_all = number(7);
        player.parts.clear();
        player.parts.append(&level.aeion), level.aeion.m_most = 1000, level.aeion.m_amount = real(15);
        if (number(8)) player.parts.append(&level.gun);
    } else if (what == "holds") {
        player.ways[size_t(Way::kGrab)] = number(1) ? &level.holds : nullptr;
        g_takes_hold = some(number(2));
        level.holds.m_state = CGrabComponent::State(number(3));
        level.holds.m_asked = number(4) ? EntityHandle(&level.thing) : EntityHandle();
    } else if (what == "music") g_music_stream = {String(kMusic), number(1) ? 1.0f : 0.0f};
    else if (what == "effects") level.effects.is_enabled = number(1), level.thing.on = number(2);
    else if (what == "rides") part.ride_begins();
    else if (what == "shows") part.player_uses_it();
    else if (what == "begin") part.pre_begin_play();
    else if (what == "renew") part.renew();
    else if (what == "reset") {
        keep(number(1));
        if (level.is_teleporter) forget_stations();
        const uint32_t stations = teleport_locations().hash();
        for (size_t i = 0; level.is_teleporter && i < std::size(kStations); ++i)
            if (const std::string& text = given.at(2 + i); text == "yes") g_game->m_board.set(stations, StringId(kStations[i]), true);
            else if (text != "-") g_game->m_board.set(stations, StringId(kStations[i]), String(text.c_str()));
        part.player_is_reset(g_game->m_board);
    } else if (what == "chosen" || what == "not chosen" || what == "switch on") {
        auto& station = dynamic_cast<CTeleporterUsableComponent&>(part);
        MemoryStream values;
        for (size_t i = 1; i < given.size(); ++i) values.write(given[i].c_str(), uint32_t(given[i].size() + 1));
        values.move_to(0);
        what == "chosen" ? station.accepted_station(values) : what == "switch on" ? station.switch_on_by_name(values) : station.no_station(values);
    } else if (what == "step") part.step(real(1));
    else if (what == "prepare") {
        player.place.m_matrix.rows[0][3] = real(1), player.place.m_matrix.rows[1][3] = 3, player.place.m_matrix.rows[2][3] = real(2);
        part.prepare_use(player);
    } else if (what == "use") std::printf("answer %d\n", part.use(number(1) ? &player : nullptr));
    else if (what == "leave") std::printf("answer %d\n", part.leave(number(1) ? &player : nullptr, String(given.size() > 2 ? given[2].c_str() : "")));
    else if (what == "may") std::printf("answer %d\n", part.may_be_used());
    else if (what == "can") std::printf("answer %d\n", part.can_be_used());
    else if (what == "find") part.find();
    else if (what == "activate") {
        MemoryStream values;
        const uint8_t on = uint8_t(number(1));
        if (on < 2) values.write(&on, 1);
        part.activate(values);
    } else dynamic_cast<Open&>(part).hears(what);
}

// A script's table with functions that say that they are called, and with what text.
void add_calls(lua_State* L, const char* table, std::initializer_list<const char*> functions) {
    lua_newtable(L);
    for (const char* const function : functions) {
        lua_pushstring(L, std::string(table) == "S" ? function : (std::string(table) + "." + function).c_str());
        lua_pushcclosure(L, [](lua_State* state) {
            std::printf("script %s", lua_tostring(state, lua_upvalueindex(1)));
            for (int i = 1; i <= lua_gettop(state); ++i)
                if (lua_type(state, i) == LUA_TSTRING) std::printf(" %s", lua_tostring(state, i));
            std::puts("");
            return 0;
        }, 1);
        lua_setfield(L, -2, function);
    }
    lua_setglobal(L, table);
}

}  // namespace

// In place of the game's, which would need an animation tree.
namespace msr::game {
const ActionCall::Span* action_tag(const CEntity&, const char*) { return nullptr; }
bool action_has(const CEntity&, const char*) { return false; }
bool plays_action(const CEntity&, const char* name) { return g_whole.contains(name); }
bool action_goes_on(const CEntity&, const StringId&) { return false; }
bool action_is_not_over(const CEntity& entity, const StringId& name) { return (&entity == g_samus ? g_plays : g_its_plays).contains(name.c_str()); }
bool start_action(const CEntity& entity, const char* name, uint32_t flags, int32_t) {
    std::printf("play %s '%s' %u\n", &entity == g_samus ? "player" : "thing", name, flags);
    return g_may;
}
bool has_action(const CEntity&, const char* name) { return g_can.contains(name); }
bool action_may_have(const CEntity&, const char* name, const char*) { return g_takes_hold.contains(name); }
void start_action_at_end(const CEntity&, const char*) {}
bool names_action(NamedValues&, StringId*) { return false; }
}  // namespace msr::game

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    for (Blackboard* const board : {&g_game->m_board, &g_game->m_checkpoint_board, &g_game->m_saved_board, &g_game->m_profile_board}) new (board) Blackboard;
    g_game->m_profile = String("p");
    g_game->m_scenario = StringId("s000");
    static MenuManager menus;                        // which the HUD tells that the game waits
    g_menus = &menus;
    static GameClock clock;
    g_clock = &clock;
    lua::g_state = lua::new_state();
    add_calls(lua::g_state, "S", {"ShowDialogCanNotUse", "ShowDialogChoice", "ShowDialogUseSuccess", "OnLevelChangeUse", "OnLevelChangeUseEnd", "All", "TeleportToDestination"});
    add_calls(lua::g_state, "guicallbacks", {"OnPlayerSecondaryGunsFire", "OnElevatorUseMessageDeclined"});
    add_calls(lua::g_state, "CurrentScenario", {"PreLE_Elevator_down", "PreLE_Elevator_up", "Pre_up_a"});
    add_calls(lua::g_state, "Scenario", {"OnLevelChangeUse"});
    std::unique_ptr<Level> level;
    for (std::string line; std::getline(std::cin, line);) {
        std::vector<std::string> given;
        std::istringstream words(line);
        for (std::string word; std::getline(words, word, '\t');) given.push_back(word);
        if (given[0] == "new") keep(2), forget("Legend"), forget_stations(), level.reset(), level = std::make_unique<Level>(given), begin_panels();
        else obey(*level, given);
        say_sounds();
        say_panels();
        auto& signs = panels().m_tank_signs;
        std::printf("filled %d\n", signs[0].m_flashes | signs[1].m_flashes << 1 | signs[2].m_flashes << 2);
        for (auto& each : signs) each.m_flashes = false;
        read_tanks();
        if (level->is_station) panels().m_state = CIngameMenu::kPlay, panels().m_fill_step = CIngameMenu::kFillBegins, panels().m_is_in_play = false;   // as one was used just then
        dynamic_cast<Open&>(level->part).show();
        if (level->fills) {
            uint32_t tanks = 0;
            for (size_t i = 0; i < 6; ++i)
                if (bool on = false; g_game->m_board.get(StringId("GAME").hash(), StringId(kTanks[i]), &on)) tanks |= uint32_t(on) << i;
            std::printf(" deaf %d tanks %u items", level->input.m_is_deaf, tanks);
            for (const char* const each : kItems) std::printf(" %x", bits(level->items.amount(StringId(each))));
            std::printf(" Aeion %x", bits(level->aeion.m_amount));
        }
        if (level->is_elevator || level->is_teleporter) {
            if (level->is_elevator) std::printf(" deaf %d", level->input.m_is_deaf);
            String key("");
            if (g_game->m_board.get(StringId("PLAYER").hash(), StringId("CheckPointKey"), &key)) {
                String start("[MANTAIN]");
                g_game->m_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &start);
                std::printf(" keeps %s %s", key.c_str(), start.c_str());
                forget("PLAYER");
            }
            if (std::exchange(g_station_that_asks, EntityHandle()).get()) std::printf(" asks");
        }
        std::puts("");
        const Vector3 at = level->player.place.place();
        bool value = false;
        std::printf("at %x %x %x kept %s\n", bits(at.x), bits(at.y), bits(at.z), !g_game->m_board.get(StringId().hash(), StringId(), &value) ? "-" : value ? "1" : "0");
        const CGrabComponent& holds = level->holds;
        const Grab& its = holds.m_grab;
        std::printf("holds %u %d %u '%s' '%s' %x %d %d %d %d %d\n.\n", unsigned(holds.m_state), holds.m_asked.get() == &level->thing, unsigned(its.m_leads), its.m_action.c_str(), its.m_target_action.c_str(), bits(its.m_seconds), its.m_level_with, its.m_not_by_melee,
                    its.m_turns, its.m_ends_shots, its.m18);
        std::fflush(stdout);
    }
}

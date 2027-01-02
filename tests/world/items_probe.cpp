// The part of an item that the player takes, and of the sphere around an ability, on the requests of tests/world/items.py, which has the original's side. stdin: a request to a line, its parts apart by
// tabs; stdout: what it does and keeps, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/fades.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shared_effects.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/minimap/minimap.h"
#include "game/menus/ingame_menu.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/world/ability_component.h"
#include "game/world/actor_classes.h"
#include "game/world/audio_component.h"
#include "game/world/blocks.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/pickable_component.h"
#include "game/world/power_up_life.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"

namespace msr::game {
namespace {

// What the source of the game, which is compiled into this program below, has in place of the sounds, the map, the effects and the making of an entity.
uint32_t shim_bits(float value) { return std::bit_cast<uint32_t>(value); }
bool g_is_heard, g_sounds_begin;
CEntity* g_makes;

bool shim_sound_is_heard(sound::SoundId sound) { return sound && g_is_heard; }
sound::SoundId shim_sound_of(const CEntity& of, const StringId& file, const ItsSound& how) {
    std::printf("sound %s %s volume %x near %x far %x pitch %x in %x loops %d\n", of.name.c_str(), file.c_str(), shim_bits(how.volume), shim_bits(how.near), shim_bits(how.far), shim_bits(how.pitch), shim_bits(how.fade_in), how.loops);
    return (g_is_heard = g_sounds_begin) ? 1 : 0;
}
void shim_fade_sound_out(sound::SoundId sound, float seconds, float after = -1) {
    if (shim_sound_is_heard(sound)) std::printf("sound fades %x after %x\n", shim_bits(seconds), shim_bits(after));
}
struct ShimMap {
    StringId m_area{"lv"};                           // the level before the one that is played: it counts for all of its map
    const StringId* area() const { return &m_area; }
    void item_is_uncovered(const Vector3& at) { std::puts("map knows itemenabled 1"), item_is_taken(at), std::puts("map shows the items there"); }
    void item_is_taken(const Vector3& at) { std::printf("map at %x %x\n", shim_bits(at.x), shim_bits(crt::canonical(at.y + 50.0f))); }
} g_shim_map, *g_shim_minimap = &g_shim_map;
struct ShimEffects {
    void fire(const StringId& name, const Vector3& at, const Vector3& angles, float speed, const Vector3& scale) {
        std::printf("effect %s", name.c_str());
        for (const float each : {at.x, at.y, at.z, angles.x, angles.y, angles.z, speed, scale.x, scale.y, scale.z}) std::printf(" %x", shim_bits(each));
        std::puts("");
    }
} g_shim_effects;
ShimEffects& shim_shared_effects() { return g_shim_effects; }
CEntity* shim_make_entity(EntityLists&, const char* name, CCharClass*, uint8_t flags) { return std::printf("makes %s %x\n", name, flags), g_makes; }

}  // namespace
}  // namespace msr::game

#define sound_is_heard shim_sound_is_heard
#define sound_of shim_sound_of
#define fade_sound_out shim_fade_sound_out
#define g_minimap g_shim_minimap
#define shared_effects shim_shared_effects
#define make_entity shim_make_entity
#include "../../src/game/world/pickable_component.cpp"
#include "../../src/game/world/power_up_life.cpp"
#undef sound_is_heard
#undef sound_of
#undef fade_sound_out
#undef g_minimap
#undef shared_effects
#undef make_entity

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kItems[] = {"ITEM_A", "ITEM_B"};
const StringId kGame("GAME"), kProgress("GAME_PROGRESS"), kSteps("lv_PROGRESS"), kTaken("entity_it_enabled"), kSeen("it_unveiled"), kPlayer("PLAYER"), kKey("CheckPointKey");

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

// Says what is done with the entity.
struct Told : CComponent {
    void turned_on() override { std::puts("on"); }
    void turned_off() override { std::puts("off"); }
    void set_visible(bool visible) override { std::printf("seen %d\n", visible); }
};

// A part of the player with two values.
struct Valued : CComponent {
    static CClass s_class;
    static void declare(Declare<Valued>& d) {
        d.field<&Valued::m_a>("ITEM_A", 0.0f);
        d.field<&Valued::m_b>("ITEM_B", 0.0f);
    }
    const CClass* get_class() const override { return &s_class; }
    float m_a = 0, m_b = 0;
};
constinit CClass Valued::s_class = a_class<Valued, CComponent>("ProbeValued");

constexpr const Texture* kNoPictures[3]{};

// A model with one material, which fades.
struct Model : CComponent {
    Model() { from.name = "Material", object.m_materials.emplace_back(from, kNoPictures), drawn.m_drawn = &object; }
    ~Model() override { drawn.m_drawn = nullptr; }
    DrawnModel* drawn_model() override { return &drawn; }
    resource::ModelMaterial from{};
    ModelObject object;
    DrawnModel drawn;
};

struct Item {
    explicit Item(const std::string& kind) : its_part(kind == "suit" ? new CPickableSuitComponent : kind == "ball" ? new CPickableSpringBallComponent : new CPickableItemComponent) {
        part.entity = &it, told.entity = &it, script.entity = &it, valued.entity = &player, input.entity = &player;
        it.name = StringId("it"), player.name = StringId("Samus");
        script.m_name.set("S");
        it.parts.append(&told), it.parts.append(&part);
        it.on = true, it.waits_for_group = false;
        valued_its.name = StringId("PART"), valued.settings = &valued_its;
        player.parts.append(&valued);
        player.ways[size_t(Way::kInventory)] = &items;
        sphere.entity = &ball, ball.name = StringId("ball"), ball_told.entity = &ball;
        ball.parts.append(&ball_told), ball.on = true, ball.waits_for_group = false;
        part_its.name = StringId("PICKABLE"), part.settings = &part_its;
        for (const char* const each : kItems) items.set(StringId(each), 0);
        it.group = &level;
        it.drift_factor = ball.drift_factor = 0.5f;
        part.m_effect = StringId("fx"), g_makes = &it, g_is_heard = g_sounds_begin = false;
    }
    ~Item() {
        sphere.m_item = {};
        game_entities().m_going.clear();
        for (CEntity* const each : {&it, &player, &ball}) each->parts.clear(), each->ways.fill(nullptr), each->group = nullptr;
        game_entities().m_player = {};
    }
    ScenarioEntities level{game_entities()};
    CEntity it, player, ball;
    Told told, ball_told;
    CScriptComponent script;
    CCharClassComponent valued_its, part_its;
    Valued valued;
    CInventoryComponent items;
    CInputComponent input;
    Model model;
    std::unique_ptr<CPickableItemComponent> its_part;
    CPickableItemComponent& part = *its_part;
    CPowerUpLifeComponent sphere;
};

// None yet, and nothing drawn.
void new_fade() {
    ScreenFade& fade = g_game->m_first_fade;
    FadeRectangle* const its = fade.m_rectangle ? fade.m_rectangle : new FadeRectangle;
    its->m_length = 0, its->m_from = its->m_to = {0, 0, 0, 0};
    std::memset(static_cast<void*>(&fade), 0, sizeof fade);
    fade.m_rectangle = its;
}

void forget(uint32_t section) {
    NamedValues& kept = g_game->m_board.section(section).values;
    kept.~NamedValues(), new (&kept) NamedValues;
}

void forget_all() {
    for (const uint32_t each : {section_of_level(), kGame.hash(), kProgress.hash()}) forget(each);
}

void keep_flag(const StringId& name, uint32_t value) {
    if (value < 2) g_game->m_board.set(section_of_level(), name, value == 1);
}
void keep_count(const StringId& section, uint32_t value) {
    if (value != 0xFFFFFFFF) g_game->m_board.set(section.hash(), kSteps, int32_t(value));
}
std::string flag(const StringId& name) {
    bool value = false;
    return !g_game->m_board.get(section_of_level(), name, &value) ? "-" : value ? "1" : "0";
}
std::string count(const StringId& section) {
    int32_t value = 0;
    return !g_game->m_board.get(section.hash(), kSteps, &value) ? "-" : std::to_string(value);
}

void place(CEntity& of, const std::vector<std::string>& given, size_t from) {
    const auto real = [&given](size_t i) { return std::bit_cast<float>(uint32_t(std::stoul(given.at(i), nullptr, 16))); };
    for (int i = 0; i < 3; ++i) of.place.m_matrix.rows[i][3] = real(from + size_t(i));
    of.mCC = {real(from + 3), real(from + 4), real(from + 5)};
    of.mD8 = real(from + 6);
}

void obey(Item& at, const std::vector<std::string>& given) {
    const std::string& what = given[0];
    const auto number = [&given](size_t i) { return uint32_t(std::stoul(given.at(i), nullptr, 16)); };
    const auto real = [&number](size_t i) { return std::bit_cast<float>(number(i)); };
    CPickableItemComponent& part = at.part;
    if (what == "settings") {
        MemoryStream values;
        std::string bytes;
        for (size_t i = 0; i + 1 < given[1].size(); i += 2) bytes += char(std::stoul(given[1].substr(i, 2), nullptr, 16));
        values.write(bytes.data(), uint32_t(bytes.size()));
        values.move_to(0);
        call_function(part, StringId("SetCustomParams"), values);
    } else if (what == "begin") {
        part.pre_begin_play();
        part.m_hidden_by = BlockKind(number(1));
        part.entered(at.level);
    } else if (what == "waits") part.m_waits = real(1);
    else if (what == "player") {
        game_entities().m_player = number(1) ? EntityHandle(&at.player) : EntityHandle();
        at.player.ways[size_t(Way::kInput)] = number(2) ? &at.input : nullptr;
        at.input.m_is_deaf = number(3);
        at.it.ways[size_t(Way::kScript)] = number(4) ? &at.script : nullptr;
    } else if (what == "places") place(at.it, given, 1), place(at.player, given, 8);
    else if (what == "has") {
        for (size_t i = 0; i < 2; ++i) at.items.set(StringId(kItems[i]), real(1 + i));
        at.valued.m_a = real(3), at.valued.m_b = real(4);
    } else if (what == "board") {
        forget_all();
        keep_flag(kTaken, number(1)), keep_flag(kSeen, number(2)), keep_count(kGame, number(3)), keep_count(kProgress, number(4));
    } else if (what == "lies") {
        const StringId kLies("SpringBallPosition");
        if (given[1] == "v") g_game->m_board.set(section_of_level(), kLies, Vector3{real(2), real(3), real(4)});
        else g_game->m_board.set(section_of_level(), kLies, real(2));
    } else if (what == "ends") std::printf("answer %d\n", static_cast<CPickableSuitComponent&>(part).item_ends());
    else if (what == "reset") part.player_is_reset(g_game->m_board);
    else if (what == "step") part.step(real(1));
    else if (what == "taken") part.taken(at.player);
    else if (what == "renew") part.renew();
    else if (what == "away") part.put_away();
    else if (what == "uncover") part.uncover();
    else if (what == "sound") g_is_heard = number(1) == 1, g_sounds_begin = number(2);
    else if (what == "model") {
        at.it.ways[size_t(Way::kModelUpdater)] = number(1) ? &at.model : nullptr;
        at.model.object.set_mix_color(0, 0, {real(2), real(3), real(4), real(5)});
    } else if (what == "params" || what == "scenario" || what == "actor") {
        MemoryStream values;
        std::string bytes;
        for (size_t i = 0; given.size() > 1 && i + 1 < given[1].size(); i += 2) bytes += char(std::stoul(given[1].substr(i, 2), nullptr, 16));
        values.write(bytes.data(), uint32_t(bytes.size()));
        values.move_to(0);
        if (what == "params") part.set_params(values);
        else if (what == "actor") call_function(at.sphere, StringId("SetCustomParams"), values);
        else {
            const BlockKind was = part.m_hidden_by;
            part.set_scenario_params(values);
            std::printf("hidden by %d cover %x\n", int(part.m_hidden_by), part.m_cover.hash());
            part.m_hidden_by = was, part.m_cover = StringId();
        }
    } else if (what == "make") {
        g_makes = number(1) ? &at.it : nullptr;
        CCharClassComponent its;
        its.name = StringId("LIFE");
        at.sphere.settings = &its;
        at.sphere.pre_begin_play();
        at.sphere.settings = nullptr;
    }
    else if (what == "left") part.left(at.level), part.entered(at.level);
    else if (what == "call") {
        FunctionCall call;
        call.function = StringId(given[1].c_str()), call.m30 = number(2);
        const float value = real(3);
        if (call.m30) call.arguments.write(&value, sizeof value), call.arguments.move_to(0);
        std::printf("answer %d", part.call(call));
        if (!call.m30)
            for (uint32_t i = 0; i < call.arguments.size(); ++i) std::printf(" %02x", call.arguments.data()[i]);
        std::puts("");
    } else if (what == "holds") at.sphere.m_item = number(1) ? EntityHandle(&at.it) : EntityHandle();
    else if (what == "sphere") at.sphere.player_is_reset(g_game->m_board);
    else if (what == "breaks") {
        at.ball.place.take_matrix(at.player.place.m_matrix);
        at.ball.seconds_left = real(1);
        at.ball.ways[size_t(Way::kScript)] = number(2) ? &at.script : nullptr;
        at.it.group = nullptr;                       // it comes into the level now
        Hit hit;
        struct Open : CPowerUpLifeComponent { using CPowerUpLifeComponent::breaks; };
        std::printf("answer %d\n", (at.sphere.*(&Open::breaks))(hit));
        at.it.group = &at.level;
    }
}

void show(const Item& at) {
    const CPickableItemComponent& part = at.part;
    std::printf("item %x amount %x custom %x kind %d other %x part %x ability %d %d living %x kept %x marks %d message %d taken %d given %d for %x\n", part.m_item.hash(), bits(part.m_amount), bits(part.m_custom), int(part.m_kind),
                part.m_other.hash(), part.m_part.hash(), part.m_is_ability, part.m_is_item, bits(part.m_living_time), part.m_kept_as.hash(), part.m_marks_itself, part.m_has_message, part.m_was_taken, part.m_was_given, bits(part.m_seconds));
    const Vector3 its = at.it.place.place();
    std::printf("has %x %x %x %x on %d going %d hidden %zu sphere %d %d %x at %x %x %x\n", bits(at.items.amount(StringId(kItems[0]))), bits(at.items.amount(StringId(kItems[1]))), bits(at.valued.m_a), bits(at.valued.m_b), at.it.on, at.it.is_going,
                at.level.m_hidden_items.size(), bool(at.sphere.m_item), at.ball.on, bits(at.ball.seconds_left), bits(its.x), bits(its.y), bits(its.z));
    String key("");
    const bool kept = g_game->m_board.get(kPlayer.hash(), kKey, &key);
    std::printf("board %s %s %s %s checkpoint %s\n", flag(kTaken).c_str(), flag(kSeen).c_str(), count(kGame).c_str(), count(kProgress).c_str(), kept ? key.c_str() : "-");
    const ScreenFade& fade = g_game->m_first_fade;
    const FadeRectangle& picture = *fade.m_rectangle;
    std::printf("fade %x %lx %x %x %x %x %x %x %x %x %x %x %x\n", fade.m_is_out, std::lround(picture.m_length * 1000), bits(picture.m_to.r), bits(picture.m_from.a), bits(picture.m_to.a), fade.m_fade_in_waits,
                bits(fade.m_delay), bits(fade.m_seconds), bits(fade.m_alpha), bits(fade.m_color[0]), bits(fade.m_color[1]), bits(fade.m_color[2]), bits(at.input.m_deaf_seconds));
    const auto& color = at.model.object.m_materials[0].m_mix[0];
    std::printf("tells %x holds %x color %x %x %x %x\n.\n", part.m_script_function.hash(), at.sphere.m_actor.hash(), bits(color[0]), bits(color[1]), bits(color[2]), bits(color[3]));
    forget(kPlayer.hash());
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

int main() {
    build_classes();
    Valued::s_class.build();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    for (Blackboard* const board : {&g_game->m_board, &g_game->m_checkpoint_board, &g_game->m_saved_board, &g_game->m_profile_board}) new (board) Blackboard;
    g_game->m_scenario = StringId("second_of_lv");      // and what is found in it counts for the first of its map
    lua::g_state = lua::new_state();
    add_calls(lua::g_state, "S", {"OnPickedUp", "OnOpen"});
    add_calls(lua::g_state, "guicallbacks", {"OnPlayerReinit"});
    add_calls(lua::g_state, "CurrentScenario", {"OnPickedUp"});
    add_calls(lua::g_state, "F", {"G", "H"});
    std::unique_ptr<Item> item;
    for (std::string line; std::getline(std::cin, line);) {
        std::vector<std::string> given;
        std::istringstream words(line);
        for (std::string word; std::getline(words, word, '\t');) given.push_back(word);
        if (given[0] == "new") forget_all(), item.reset(), new_fade(), item = std::make_unique<Item>(given[1]);
        else obey(*item, given);
        show(*item);
        std::fflush(stdout);
    }
}

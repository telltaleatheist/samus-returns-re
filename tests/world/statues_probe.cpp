// The statue that gives an ability, and a thing that is there only once, on the requests of tests/world/statues.py, which has the original's side. stdin: a request to a line; stdout: what it does and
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

#include "lauxlib.h"
#include "lua.h"

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/lua/script_garbage.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/level_loading.h"
#include "game/world/persistence_component.h"
#include "game/world/return_area.h"
#include "game/world/scenario.h"
#include "game/world/usable_component.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const Texture* kNoPictures[3]{};
constexpr const char *kMaterials[] = {"MP_FlowAdditiveAlphaClipMtl00_00", "MP_FlowAdditiveAlphaClipMtl00_01", "other"}, *kValues[] = {"a truth", "a count", "a number"};
std::set<std::string> g_plays;

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Usable : CUsableComponent {
    void player_uses_it() override { std::puts("the player uses it"); }
};
struct Updater : CComponent {
    DrawnModel model;
    bool shows = false;
    DrawnModel* drawn_model() override { return shows ? &model : nullptr; }
};
struct Statue : CReturnAreaSmartObjectComponent {
    using CReturnAreaSmartObjectComponent::is_in_use;
    using CReturnAreaSmartObjectComponent::use;
};

struct Things {
    Things() {
        thing.on = true, thing.waits_for_group = false;
        statue.entity = &thing, statue.settings = &plain;
        usable.entity = &other, usable.settings = &usable_its, usable_its.name = StringId("USABLE"), other.parts.append(&usable);
        updater.entity = &thing, thing.ways[size_t(Way::kModelUpdater)] = &updater;
        for (int i = 0; i < 3; ++i) from[i].name = kMaterials[i], model.m_materials.emplace_back(from[i], kNoPictures);
        updater.model.m_drawn = &model;
        grab.entity = &player;
        its.name = StringId("PERSISTENCE");
    }
    ~Things() {
        updater.model.m_drawn = nullptr, other.parts.clear();
        for (CEntity* const each : {&player, &thing, &other}) each->ways.fill(nullptr);
        game_entities().m_player = {};
    }

    CEntity player, thing, other;
    CAnimationComponent animation;
    CGrabComponent grab;
    CCharClassComponent plain, usable_its;
    CCharClassPersistenceComponent its;
    resource::ModelMaterial from[3]{};
    ModelObject model;
    Updater updater;
    Usable usable;
    Statue statue;
    CPersistenceComponent once;
};

void say(Things& all) {
    std::printf("on %d colors", all.thing.on);
    for (const auto& each : all.model.m_materials)
        for (int which = 0; which < 2; ++which)
            for (int i = 0; i < 4; ++i) std::printf(" %x", bits(each.m_mix[which][i]));
    std::printf(" changes");
    const DrawnModel& drawn = all.updater.model;
    for (uint32_t i = 0; i < drawn.m_change_count; ++i) std::printf(" %u.%u:%x/%x", drawn.m_changes[i].m_material, drawn.m_changes[i].m_which, bits(drawn.m_changes[i].m_left), bits(drawn.m_changes[i].m_seconds));
    std::printf(" kept");
    for (const uint32_t in : {section_of_level(), StringId("a section").hash()})
        for (const char* const name : kValues) {
            const StringId id(name);
            Blackboard& board = g_game->m_board;
            bool truth = false;
            int32_t count = 0;
            float number = 0;
            if (board.get(in, id, &truth)) std::printf(" b%x", truth);
            else if (board.get(in, id, &count)) std::printf(" i%x", uint32_t(count));
            else if (board.get(in, id, &number)) std::printf(" f%x", bits(number));
            else std::printf(" -");
        }
    std::puts("");
}

void obey(Things& all, const std::string& what, std::istringstream& line) {
    const auto next = [&line] { uint32_t value = 0; return line >> std::hex >> value, value; };
    const auto real = [&next] { return std::bit_cast<float>(next()); };
    const auto text = [&line] { std::string word; return line >> word, StringId(word == "-" ? "" : word.c_str()); };
    if (what == "around") {
        const uint32_t how = next();
        game_entities().m_player = EntityHandle(how & 1 ? &all.player : nullptr);
        all.player.ways[size_t(Way::kGrab)] = how & 2 ? &all.grab : nullptr;
        all.player.ways[size_t(Way::kAnimation)] = how & 4 ? &all.animation : nullptr;
        all.statue.m_usable = EntityHandle(how & 8 ? &all.other : nullptr);
        all.updater.shows = how & 0x10;
        g_plays.clear();
        if (how & 0x20) g_plays.insert("systemmechbackin");
        if (how & 0x40) g_plays.insert("systemmechbackout");
        all.statue.m_begin_action = text(), all.statue.m_interpolation_time = real();
    } else if (what == "color") {
        const uint32_t material = next(), which = next();
        float color[4];
        for (float& each : color) each = real();
        all.model.set_mix_color(material, which, color);
    } else if (what == "begin") all.statue.begin_play();
    else if (what == "step") all.statue.step(real());
    else if (what == "fade") all.updater.model.step_changes(real());
    else if (what == "use") {
        all.grab.m_state = CGrabComponent::State::kNone, all.grab.m_asked = {};
        all.statue.use(text());
        const Grab& its = all.grab.m_grab;
        if (all.grab.m_state == CGrabComponent::State::kIsAsked) std::printf("holds '%s' %x %d %d\n", its.m_action.c_str(), bits(its.m_seconds), its.m_ends_shots, all.grab.m_asked.get() == &all.thing);
    } else if (what == "uses") all.statue.player_uses_it();
    else if (what == "ride") all.statue.ride_begins();
    else if (what == "in_use") std::printf("in use %d\n", all.statue.is_in_use());
    else if (what == "once") {
        all.its.m_truth = text(), all.its.m_count = text(), all.its.m_number = text(), all.its.m_section = text();
        for (StringId* const each : {&all.its.m_truth, &all.its.m_count, &all.its.m_number, &all.its.m_section})
            if (*each->c_str()) *each = StringId(("a " + std::string(each->c_str())).c_str());
        all.once.take_settings(&all.its, false);
        all.once.entity = &all.thing;
    } else if (what == "value") {
        const uint32_t in = next() ? StringId("a section").hash() : section_of_level(), which = next(), kind = next(), value = next();
        const StringId name(kValues[which]);
        if (kind == 0) g_game->m_board.set(in, name, value != 0);
        else if (kind == 1) g_game->m_board.set(in, name, int32_t(value));
        else g_game->m_board.set(in, name, std::bit_cast<float>(value));
    } else if (what == "there") {
        all.thing.on = next(), all.thing.waits_for_group = next(), all.thing.group = next() ? static_cast<ScenarioEntities*>(game_entities().m_scenario) : nullptr;
        g_game->m_board.lock(next());
    } else if (what == "play") all.once.begin_play();
    else if (what == "reset") all.once.player_is_reset(g_game->m_board);
    else if (what == "event") all.once.happened(int16_t(next()));
}

}  // namespace

// In place of the game's, which would need the actions of a file.
namespace msr::game {
const ActionCall::Span* action_tag(const CEntity&, const char*) { return nullptr; }
bool action_has(const CEntity&, const char*) { return false; }
bool plays_action(const CEntity&, const char* name) { return g_plays.contains(name); }
bool start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool has_action(const CEntity&, const char*) { return false; }
void start_action_at_end(const CEntity&, const char*) {}
bool names_action(NamedValues&, StringId*) { return false; }
}  // namespace msr::game

int main() {
    build_classes();
    crt::set_game_float_mode();
    lua_State* const L = luaL_newstate();
    lua_newtable(L);
    lua_pushcclosure(L, [](lua_State*) { return std::puts("script b.OnReturnAreaUse"), 0; }, 0);
    lua_setfield(L, -2, "OnReturnAreaUse");
    lua_setglobal(L, "b");
    lua::g_state = L;
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    new (&g_game->m_level) String;
    new (&g_game->m_scenario) String;
    Scenario level(game_entities(), StringId("a"), StringId("b"));
    game_entities().m_scenario = &level;
    std::unique_ptr<Things> all;
    for (std::string given; std::getline(std::cin, given);) {
        std::istringstream line(given);
        std::string what;
        line >> what;
        if (what == "new") {
            if (all) all->thing.group = nullptr;
            g_game->m_board.lock(false), g_game->m_board.clear();
            all.reset(), all = std::make_unique<Things>();
        } else {
            obey(*all, what, line);
        }
        say(*all);
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}

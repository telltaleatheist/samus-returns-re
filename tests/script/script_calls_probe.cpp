// Our script host (src/game/script) on the commands of tests/script/script_calls.py, script_items.py, thing_scripts.py, entity_scripts.py, level_functions.py and level_start.py, which have the original's side.
// stdin: a command to a line, its parts separated by tabs, texts in hex; stdout: what each says, then what it leaves.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/camera/camera_presets.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/animation_nodes.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/menus/menu_manager.h"
#include "game/menus/display_object.h"
#include "game/reflection/class.h"
#include "game/reflection/class_table.h"
#include "game/script/delayed_calls.h"
#include "game/script/report.h"
#include "game/script/script_host.h"
#include "game/world/callbacks_component.h"
#include "game/world/cutscene.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/hazardous_pool.h"
#include "game/world/husks.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"
#include "game/world/smart_object.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"
#include "game/world/trigger_component.h"

using namespace msr;
using namespace msr::script;

namespace {

std::map<std::string, std::string> cartridge;

unsigned bits(float value) { return std::bit_cast<uint32_t>(value); }

std::string from_hex(const std::string& hex) {
    std::string text;
    for (size_t i = 0; i + 1 < hex.size(); i += 2)
        text += static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16));
    return text;
}

// The variables a format is read into, whichever it has.
struct Places {
    std::string format;
    int skipped = 0;
    bool more_allowed = false;
    struct Place {
        float f = 0;
        double d = 0;
        int32_t i = 0;
        bool b = false;
        const char* s = nullptr;
        Vector3 v{0, 0, 0};
        CTypedObject* o = nullptr;
        std::vector<std::string> S;
        std::vector<bool> B;
        std::vector<float> F;
        std::vector<int32_t> I;
    };
    std::vector<Place> places;
} reading;
Properties properties;   // of the last t

void show_properties() {
    for (const auto& [name, held] : properties.values) {
        std::printf(" %08x=", name.hash());
        if (const auto* number = std::get_if<float>(&held))
            std::printf("f%08x", bits(*number));
        else if (const auto* whole = std::get_if<int32_t>(&held))
            std::printf("i%d", *whole);
        else if (const auto* on = std::get_if<bool>(&held))
            std::printf("b%d", *on);
        else if (const auto* text = std::get_if<std::string>(&held))
            std::printf("s%s", text->c_str());
    }
}

void show_fields(const CTypedObject& object) {
    std::printf("preset %s", object.get_class()->name);
    for (const Field& field : *object.get_class()->fields) {
        const Value value = field.get(object);
        if (const auto* number = std::get_if<float>(&value))
            std::printf(" f%08x", bits(*number));
        else if (const auto* whole = std::get_if<int32_t>(&value))
            std::printf(" i%d", *whole);
        else if (const auto* on = std::get_if<bool>(&value))
            std::printf(" b%d", *on);
        else if (const auto* text = std::get_if<const char*>(&value))
            std::printf(" s%s", *text);
    }
    std::printf("\n");
}

// What a script knows as TestRead: reads its arguments as the last "read" said and says what came of it.
int test_read(lua_State* L) {
    reading.places.assign(reading.format.size(), {});
    std::vector<void*> out;
    size_t at = 0;
    for (const char c : reading.format) {
        Places::Place& p = reading.places[at++];
        switch (c) {
            case 'f': out.push_back(&p.f); break;
            case 'd': out.push_back(&p.d); break;
            case 'i': out.push_back(&p.i); break;
            case 'b': out.push_back(&p.b); break;
            case 's': out.push_back(&p.s); break;
            case 'v': out.push_back(&p.v); break;
            case 'o': out.push_back(&p.o); break;
            case 't': properties.values.clear(); out.push_back(&properties); break;
            case 'S': out.push_back(&p.S); break;
            case 'B': out.push_back(&p.B); break;
            case 'F': out.push_back(&p.F); break;
            case 'I': out.push_back(&p.I); break;
            default: break;
        }
    }
    const bool good = arguments::read(L, reading.skipped, reading.more_allowed, reading.format.c_str(), out.data());
    std::printf("read %d", good);
    at = 0;
    for (const char c : reading.format) {
        const Places::Place& p = reading.places[at++];
        switch (c) {
            case 'f': std::printf(" f%08x", bits(p.f)); break;
            case 'd': std::printf(" d%016llx", static_cast<unsigned long long>(std::bit_cast<uint64_t>(p.d))); break;
            case 'i': std::printf(" i%d", p.i); break;
            case 'b': std::printf(" b%d", p.b); break;
            case 's': std::printf(" s%s", p.s ? p.s : "(none)"); break;
            case 'v': std::printf(" v%08x,%08x,%08x", bits(p.v.x), bits(p.v.y), bits(p.v.z)); break;
            case 'o': std::printf(" o%d", p.o != nullptr); break;
            case 't': show_properties(); break;
            case 'S': for (const auto& s : p.S) std::printf(" S%s", s.c_str()); break;
            case 'B': for (const bool b : p.B) std::printf(" B%d", b); break;
            case 'F': for (const float f : p.F) std::printf(" F%08x", bits(f)); break;
            case 'I': for (const int32_t i : p.I) std::printf(" I%d", i); break;
            default: break;
        }
    }
    std::printf("\n");
    return 0;
}

// Values as the commands give them: a letter and the value.
std::vector<ScriptValue> values_of(const std::vector<std::string>& given, std::vector<std::string>& texts) {
    std::vector<ScriptValue> values;
    texts.reserve(given.size());
    for (const std::string& one : given) {
        const std::string rest = one.substr(1);
        const auto real = [](const std::string& hex) { return std::bit_cast<float>(static_cast<uint32_t>(std::stoul(hex, nullptr, 16))); };
        switch (one[0]) {
            case 'f': values.emplace_back(real(rest)); break;
            case 'i': values.emplace_back(static_cast<int32_t>(std::stol(rest))); break;
            case 'b': values.emplace_back(rest == "1"); break;
            case 's': texts.push_back(from_hex(rest)); values.emplace_back(texts.back().c_str()); break;
            case 'n': values.emplace_back(static_cast<const char*>(nullptr)); break;
            case 'v': values.emplace_back(Vector3{real(rest.substr(0, 8)), real(rest.substr(8, 8)), real(rest.substr(16, 8))}); break;
            case 't': values.emplace_back(&properties); break;
            default: break;
        }
    }
    return values;
}

bool call_with(const char* name, const std::vector<ScriptValue>& v) {
    switch (v.size()) {
        case 0: return call(name);
        case 1: return call(name, {v[0]});
        case 2: return call(name, {v[0], v[1]});
        case 3: return call(name, {v[0], v[1], v[2]});
        default: return call(name, {v[0], v[1], v[2], v[3]});
    }
}

// The five of script_items.py who listen to what she has.
struct Hears {
    using All = game::Listeners<const game::ItemChange&>;
    int number;
    All::Listener own{this, [](void* who, const game::ItemChange& change) { return static_cast<Hears*>(who)->hear(change); }};

    bool hear(const game::ItemChange& change);
};
Hears hears[] = {{0}, {1}, {2}, {3}, {4}};
bool fifth_came = false;

bool Hears::hear(const game::ItemChange& change) {
    std::printf("hears %d %d %08x %08x\n", number, 10 + number, change.item, std::bit_cast<uint32_t>(change.amount));
    if (number == 3 && !std::exchange(fifth_came, true)) {
        game::g_game->m_item_listeners.add(hears[4].own);
        game::g_game->m_item_listeners.remove(own);
    }
    return number != 2;
}

void listen() {
    game::g_game->m_item_listeners = {};
    fifth_came = false;
    for (int i = 0; i < 4; ++i) game::g_game->m_item_listeners.add(hears[i].own);
}

// What script_items.py does with what she has. False for something else.
bool items_command(game::CInventoryComponent& has, const std::vector<std::string>& part) {
    const std::string& what = part[0];
    const char* const name = part.size() > 1 && what != "ask" && part[1] != "-" ? part[1].c_str() : "";
    const auto amount = [&] { return std::bit_cast<float>(static_cast<uint32_t>(std::stoul(part[2], nullptr, 16))); };
    if (what == "follow" || what == "setnamed") {
        MemoryStream given;
        given.write(name, static_cast<uint32_t>(std::strlen(name)) + 1);
        if (what == "setnamed") {
            const float value = amount();
            const uint8_t tells = part[3] == "1";
            given.write(&value, sizeof value), given.write(&tells, 1);
        }
        given.move_to(0);
        game::call_function(has, StringId(what == "follow" ? "BindToGameBlackboard" : "SetItemAmount"), given);
    } else if (what == "set") {
        has.set(StringId(name), amount());
    } else if (what == "add") {
        has.add(StringId(name), amount());
    } else if (what == "again") {
        has.read_section();
    } else if (what == "renew") {
        has.renew();
    } else if (what == "lock") {
        game::g_game->m_board.lock(part[1] == "1");
    } else if (what == "ask") {
        const StringId item(part[2] == "-" ? "" : part[2].c_str());
        uint32_t got = 0;
        if (part[1] == "HasItem" || part[1] == "GetItemAmount") {
            game::FunctionCall given;
            given.function = StringId(part[1].c_str());
            given.arguments.write(item.c_str(), static_cast<uint32_t>(std::strlen(item.c_str())) + 1);
            std::printf("done %d\n", has.call(given));
            given.arguments.move_to(0);
            given.arguments.read(&got, part[1] == "HasItem" ? 1 : 4);
        } else {
            got = part[1] == "amount" ? bits(has.amount(item)) : part[1] == "whole" ? static_cast<uint32_t>(has.whole_amount(item)) : part[1] == "knows" ? has.knows(item) : has.has(item);
        }
        std::printf("%s %08x\n", part[1].c_str(), got);
    } else if (what == "items") {
        std::printf("has");
        for (const auto* one = has.amounts().first(); one; one = one->next) std::printf(" %08x=%08x", one->key, bits(one->value));
        std::printf("\n");
        for (const char* const section_name : {"BAG", "OTHER"}) {
            game::Blackboard& board = game::g_game->m_board;
            if (!board.has_section(name_hash(section_name))) continue;
            game::Section& section = board.section(name_hash(section_name));
            std::printf("section %s %d", section_name, section.changed);
            for (const NamedValues::Entry& each : section.values.entries()) {
                std::printf(" %08x%c", each.id, each.kind);
                float number = 0;
                int32_t whole = 0;
                bool yes = false;
                String text;
                if (section.values.get(each.id, &number)) std::printf("%08x", bits(number));
                else if (section.values.get(each.id, &whole)) std::printf("%08x", static_cast<unsigned>(whole));
                else if (section.values.get(each.id, &yes)) std::printf("%d", yes);
                else if (section.values.get(each.id, &text))
                    for (const char* at = text.c_str(); *at; ++at) std::printf("%02x", static_cast<unsigned>(static_cast<uint8_t>(*at)));
            }
            std::printf("\n");
        }
        for (const char* const camera : {"CAM_A", "CAM_B"})
            if (const game::CLogicCamera* const its = game::find_level_camera(game::game_entities(), StringId(camera)))
                std::printf("camera %s %s %d %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n", its->name.c_str(), its->controller.c_str(), its->is_static, bits(its->position.x),
                            bits(its->position.y), bits(its->position.z), bits(its->direction.x), bits(its->direction.y), bits(its->direction.z), bits(its->fov_x),
                            bits(its->min_extra_z_distance), bits(its->max_extra_z_distance), bits(its->default_interpolation));
    } else {
        return false;
    }
    return true;
}

// What level_start.py does: the ship with its part in a level, the player's input and life, and cutscenes. False for something else.
struct Start {
    explicit Start(game::CEntity& of) : samus(of) {
        game::g_cutscenes.start([this](const String& name, game::Take& take) {
            const auto its = takes.find(name.c_str());
            if (its == takes.end()) return false;
            take = its->second;
            return true;
        });
    }
    ~Start() {
        game::g_cutscenes.end();
        for (const game::Way way : {game::Way::kInput, game::Way::kLife}) samus.ways[static_cast<size_t>(way)] = nullptr;
        ship.parts.clear();
        level.m_actors.clear();
    }
    void show() const {
        const auto& p = *part;
        std::printf("thing %d %08x '%s' '%s' '%s'", p.is_enabled, bits(p.m_interpolation_time), p.m_script.c_str(), p.m48.c_str(), p.m5C.c_str());
        for (const StringId* const each : {&p.m_usable_name, &p.m_begin_action, &p.m_abort_action, &p.m_begin_left, &p.m_abort_left, &p.m_begin_right, &p.m_abort_right}) std::printf(" '%s'", each->c_str());
        std::printf(" uses '%s'\n", p.m_usable ? p.m_usable->name.c_str() : "-");
    }
    bool obey(lua_State* L, const std::vector<std::string>& given) {
        const std::string& what = given[0];
        if (what == "smart") {
            if (given[1] == "plain") part = std::make_unique<game::CSmartObjectComponent>();
            else part = std::make_unique<game::CWeightActivatedPlatformSmartObjectComponent>();
            ship.name = StringId("ship"), ship.group = &level, part->entity = &ship;
            level.m_actors.push_back(&ship);
            for (size_t i = 2; i < given.size(); ++i) {
                others.push_back(std::make_unique<game::CEntity>());
                others.back()->name = StringId(given[i].c_str());
                level.m_actors.push_back(others.back().get());
            }
            push_object(L, ship), lua_setfield(L, LUA_GLOBALSINDEX, "ship");
            push_object(L, samus), lua_setfield(L, LUA_GLOBALSINDEX, "samus");
            push_object(L, *part), lua_setfield(L, LUA_GLOBALSINDEX, "part");
            show();
        } else if (what == "values") {
            const std::string data = from_hex(given[1]);
            MemoryStream values;
            values.write(data.data(), static_cast<uint32_t>(data.size()));
            part->set_scenario_params(values);
            show();
        } else if (what == "starts") {
            part->CSmartObjectComponent::begin_play();
            show();
        } else if (what == "tellall") {
            part->tell_script_of_all();
            show();
        } else if (what == "going") {
            for (const auto& each : level.m_actors)
                if (each->name == StringId(given[1].c_str())) each->is_going = true;
        } else if (what == "hasinput") {
            if (given[1] == "1") input = std::make_unique<game::CInputComponent>(), input->entity = &samus;
            samus.ways[static_cast<size_t>(game::Way::kInput)] = given[1] == "1" ? input.get() : nullptr;
        } else if (what == "input") {
            std::printf("input %d %08x\n", input->m_ignores_all, bits(input->m_deaf_seconds));
        } else if (what == "life") {
            life.m_life = std::bit_cast<float>(static_cast<uint32_t>(std::stoul(given[1], nullptr, 16)));
            samus.ways[static_cast<size_t>(game::Way::kLife)] = &life;
        } else if (what == "take") {
            game::Take take;
            take.m_can_be_skipped = true;
            String* const to[] = {&take.m_name, &take.m_next, &take.m_start_script, &take.m_end_script, &take.m_skip_script, &take.m_last_script};
            for (size_t i = 0; i < 6; ++i) to[i]->set(from_hex(given[1 + i]).c_str());
            takes[take.m_name.c_str()] = take;
        } else if (what == "cutscenes") {
        } else if (what == "passes") {
            game::g_cutscenes.step(0);
            std::printf("plays %d\n", game::g_cutscenes.plays());
        } else {
            return false;
        }
        return true;
    }

    game::CEntity& samus;
    game::ScenarioEntities level{game::game_entities()};
    std::vector<std::unique_ptr<game::CEntity>> others;
    game::CEntity ship;
    std::unique_ptr<game::CSmartObjectComponent> part;
    std::unique_ptr<game::CInputComponent> input;
    struct : game::CLifeComponent {
        game::HitResult hit(game::Hit&) override { return {}; }
    } life;
    std::map<std::string, game::Take> takes;
};

// What thing_scripts.py does with the script that she brings along. False for something else.
struct Node : game::CAnimatedNode {
    void play(float, const game::Action&, uint32_t) override {}
};
struct Thing {
    explicit Thing(game::CEntity& of) {
        script.entity = callbacks.entity = &of;
        of.ways[static_cast<size_t>(game::Way::kScript)] = &script;
    }
    ~Thing() { script.entity->ways[static_cast<size_t>(game::Way::kScript)] = nullptr; }
    static void write(MemoryStream& to, const std::vector<std::string>& part, size_t from) {
        for (size_t i = from; i < part.size(); ++i) {
            const std::string text = from_hex(part[i]);
            to.write(text.c_str(), static_cast<uint32_t>(text.size()) + 1);
        }
        to.move_to(0);
    }
    void show() const {
        std::printf("thing '%s' '%s' missing", script.m_path.c_str(), script.m_name.c_str());
        for (const uint32_t each : script.m_missing) std::printf(" %08x", each);
        std::printf("\n");
    }
    bool obey(const std::vector<std::string>& part) {
        const std::string& what = part[0];
        std::vector<std::string> texts;
        if (what == "params") {
            MemoryStream given;
            write(given, part, 1);
            script.set_params(given);
        } else if (what == "begins") {
            part[1] == "1" ? script.begin_play() : script.pre_begin_play();
        } else if (what == "own" || what == "any") {
            const auto v = values_of({part.begin() + 2, part.end()}, texts);
            const std::string name = from_hex(part[1]);
            const auto call = [&](game::CScriptComponent::Values values) {
                return what == "own" ? script.call_own(name.c_str(), values) : script.call_any(name.c_str(), values);
            };
            std::printf("worked %d\n", v.empty() ? call({}) : v.size() == 1 ? call({v[0]}) : v.size() == 2 ? call({v[0], v[1]}) : call({v[0], v[1], v[2]}));
        } else if (what == "event") {
            static const char* const kNames[] = {"CallbackName", "Param1", "Param2"};
            NamedValues with;
            for (size_t i = 0; i < 3; ++i)
                if (part[2 + i] != "-") with.set(StringId(kNames[i]), from_hex(part[2 + i].substr(1)).c_str());
            Node node;
            callbacks.happened(static_cast<int16_t>(std::stoi(part[1])), &with, node);
        } else if (what == "byname") {
            game::FunctionCall given;
            given.function = StringId(part[1].c_str()), given.m30 = part[2] == "1";
            if (given.m30) write(given.arguments, part, 3);
            std::printf("answers %d", script.call(given));
            if (!given.m30 && given.arguments.size()) {
                char text[MemoryStream::kText + 1];
                given.arguments.move_to(0);
                given.arguments.read_text(text);
                std::printf(" %u '%s'", given.arguments.size(), text);
            }
            std::printf("\n");
        } else {
            return false;
        }
        show();
        return true;
    }
    game::CScriptComponent script;
    game::CCallbacksComponent callbacks;
};

// What entity_scripts.py does with an entity that scripts know as "thing". Its three parts say what they are told.
game::ScreenPoint on_screen_now{0, 0};
// The made-up model below is no model's part, so the pool can't show it or hide it.
struct Pool : game::CHazarousPoolComponent {
    void turned_on() override {}
    void turned_off() override {}
};
struct Scripted {
    template <class Base>
    struct PartOf : Base {
        void turned_on() override { say("turned on"); }
        void turned_off() override { say("turned off"); }
        void set_visible(bool visible) override { std::printf("part %d seen %d\n", number, visible); }
        void placed(const Vector3&) override { if (number == 0) say("placed"); }
        bool is_out_of_view() const override { return hidden; }
        void say(const char* what) const { std::printf("part %d %s\n", number, what); }
        int number = 0;
        bool hidden = false;
    };
    using Part = PartOf<game::CComponent>;
    struct Sounds : PartOf<game::EntitySounds> {
        uint32_t play(const game::SoundAsked& a) override {
            std::printf("plays %d '%s' '%s' %s", a.type, a.sound.c_str(), a.joint.c_str(), a.group.c_str());
            for (const float each : {a.volume, a.nearest, a.farthest, a.pitch, a.fade_in, a.fade_out}) std::printf(" %08x", bits(each));
            std::printf(" %d %d %d\n", a.loops, a.stops_with_action, a.stops_with_entity);
            return 0;
        }
        void stop(const StringId& sound, float fade_out, float) override { std::printf("stops '%s' %08x\n", sound.c_str(), bits(fade_out)); }
        void stop_later(uint32_t, float, float) override {}
    };
    explicit Scripted(const std::vector<std::string>& part) {
        const auto way = [&](game::Way which, game::CComponent& to) { entity.ways[static_cast<size_t>(which)] = &to; };
        entity.name = StringId("thing");
        const auto add = [&](auto& each) { each.entity = &entity, each.number = int(entity.parts.size()), entity.parts.append(&each); };
        add(movement), add(sounds), add(model);
        entity.on = part[1] == "1", entity.waits_for_group = part[2] == "1";
        if (part[3] == "1") entity.group = &group;
        entity.was_placed = entity.was_turned = false;
        way(game::Way::kMovement, movement);
        if (part[4] == "1") way(game::Way::kAudio, sounds);
        if (part[5] != "0") way(game::Way::kModelUpdater, model);
        model.hidden = part[5] == "2", sounds.is_enabled = part[6] == "1";
        game::game_entities().m_stepped.add(entity.name, &entity);
        on_screen_now = {0, 0};
        show();
    }
    ~Scripted() {
        if (auto* const its = dynamic_cast<game::CTriggerComponent*>(extra.get())) its->m_inside.clear();
        game::game_entities().m_going.clear(), game::game_entities().m_stepped.forget(entity), entity.parts.clear(), entity.group = nullptr;
    }
    void show() {
        uint32_t words[sizeof(game::ObjectPlace) / 4];
        std::memcpy(words, &entity.place, sizeof words);
        std::printf("entity");
        for (const uint32_t each : words) std::printf(" %08x", each);
        std::printf(" in %08x on %d placed %d turned %d goes %d\n", bits(entity.seconds_left), entity.on, entity.was_placed, entity.was_turned, entity.is_going);
    }
    bool obey(const std::vector<std::string>& part) {
        if (part[0] == "screen") {
            on_screen_now = {std::stoi(part[1]), std::stoi(part[2])};
            return true;
        }
        if (part[0] == "part") {             // of level_functions.py: a fourth
            const bool on = part[3] == "1";
            if (part[2] == "TRIGGER") extra = std::make_unique<game::CColliderTriggerComponent>();
            else if (part[2] == "SPAWNGROUP") extra = std::make_unique<game::CSpawnGroupComponent>();
            else if (part[2] == "SPAWNPOINT") extra = std::make_unique<game::CSpawnPointComponent>();
            else if (part[2] == "HAZAROUSPOOL") extra = std::make_unique<Pool>();
            else extra = std::make_unique<game::CComponent>();
            extra_settings.name = StringId(part[1].c_str());
            extra->entity = &entity, extra->settings = &extra_settings, extra->is_enabled = on;
            if (auto* const its = dynamic_cast<game::CSpawnGroupComponent*>(extra.get())) its->m_makes_none = on;
            if (auto* const its = dynamic_cast<game::CHazarousPoolComponent*>(extra.get())) its->m_is_there = on;
            if (auto* const its = dynamic_cast<game::CSpawnPointComponent*>(extra.get()); its && on) its->m_last = game::EntityHandle(&entity);
            entity.parts.append(extra.get());
            game::game_entities().m_boss = game::EntityHandle(on ? &entity : nullptr);
            show_part();
            return true;
        }
        if (part[0] == "inside") {           // of level_functions.py: who is in the trigger
            auto* const its = dynamic_cast<game::CTriggerComponent*>(extra.get());
            crawler.name = StringId("crawler");
            for (const char each : part.size() > 1 ? part[1] : "") {
                if (each == 't' || each == 'n') entity.actor_class = each == 't' ? &crawler : nullptr;
                const bool is_there = each != 'g' && each != '0';
                if (its) its->m_inside.push_back({game::EntityHandle(!is_there ? nullptr : each == 's' ? game::game_entities().find(StringId("samus"), game::EntityLists::kAsScripts) : &entity), {}});
            }
            return true;
        }
        if (part[0] != "matrix") return false;
        Matrix to;
        for (size_t i = 0; i < 16; ++i) reinterpret_cast<float*>(&to)[i] = std::bit_cast<float>(uint32_t(std::stoul(part[1 + i])));
        entity.place.m_matrix = to, entity.place.m_known = game::ObjectPlace::kMatrix;
        show();
        return true;
    }
    void show_part() const {
        const auto* const group = dynamic_cast<const game::CSpawnGroupComponent*>(extra.get());
        const auto* const pool = dynamic_cast<const game::CHazarousPoolComponent*>(extra.get());
        const char* const said = group ? group->m_makes_none ? "1" : "0" : pool ? pool->m_is_there ? "1" : "0" : !dynamic_cast<const game::CTriggerComponent*>(extra.get()) ? "-" : extra->is_enabled ? "1" : "0";
        std::printf("part %s crossing %d\n", said, int(game::g_sub_areas->preferred()));
    }
    game::CEntity entity;
    std::unique_ptr<game::CComponent> extra;
    game::CCharClass crawler;
    game::CCharClassComponent extra_settings;
    game::ScenarioEntities group{game::game_entities()};
    Part movement, model;
    Sounds sounds;
};

}  // namespace

// Where a place is on the screen: entity_scripts.py says it.
bool msr::game::find_on_screen(const Vector3&, uint32_t, ScreenPoint& point) { return point = on_screen_now, true; }

int main() {
    game::g_drawer = static_cast<game::Drawer*>(std::calloc(1, sizeof(game::Drawer)));   // only its number for a view aslant is looked at
    game::g_frame_drawing = new game::FrameDrawing;   // where stages look for their passes: there are none
    game::g_frame_drawing->m_scene = new game::Scene;
    crt::set_game_float_mode();
    build_classes();
    lua::hooks.print = [](const char* text) { std::printf("%s", text); };
    // What the original tells its own two hooks, and its caller's buffer. It says nothing of a main that fails.
    on_report = [](const Report& report) {
        if (report.kind == Report::kLoadFailed && !report.detail.empty())
            std::printf("load error: %s\n", report.detail.c_str());
        else if (report.kind == Report::kCallFailed && !report.name.ends_with(".main"))
            std::printf("call error: %s\n", report.detail.c_str());
    };
    std::unique_ptr<ScriptHost> host;
    std::unique_ptr<DelayedCalls> delayed;
    std::unique_ptr<game::MenuManager> menus;
    std::unique_ptr<game::GameObject> object;   // for slow motion's end
    std::map<std::string, std::unique_ptr<CTypedObject>> objects;
    std::unique_ptr<game::CEntity> samus, waits;   // of script_items.py: she with what she has, and one who isn't in play yet
    game::CCharClassComponent has_settings;
    std::unique_ptr<game::CInventoryComponent> has;
    std::unique_ptr<Thing> thing;               // of thing_scripts.py
    std::unique_ptr<Scripted> scripted;         // of entity_scripts.py
    std::unique_ptr<Start> level_start;         // of level_start.py
    const auto stop = [&] {
        delayed.reset();
        if (lua::g_state)
            lua_close(lua::g_state);
        lua::g_state = nullptr;
    };
    const auto forget_samus = [&] {             // the lists would delete her
        if (samus) game::game_entities().m_stepped.forget(*samus), samus->parts.clear();
        for (const char* const camera : {"CAM_A", "CAM_B"}) game::delete_script_camera(StringId(camera));
        if (waits) game::game_entities().m_waiting.clear();
        samus.reset(), has.reset(), waits.reset();
    };
    std::unique_ptr<game::SubAreas> areas;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::vector<std::string> part;
        std::istringstream words(line);
        for (std::string word; std::getline(words, word, '\t');)
            part.push_back(word);
        const std::string& what = part[0];
        lua_State* L = lua::g_state;
        if (what == "file") {
            cartridge[part[1]] = from_hex(part[2]);
            continue;
        }
        if (what == "read") {
            reading.format = part[1];
            reading.skipped = std::stoi(part[2]);
            reading.more_allowed = part[3] == "1";
            continue;
        }
        if (what == "new") {
            thing.reset(), scripted.reset(), level_start.reset();
            stop();
            forget_samus();
            objects.clear();
            cartridge.clear();
            properties.values.clear();
            game::g_husks.clear();
            areas = std::make_unique<game::SubAreas>();
            game::g_sub_areas = areas.get();
            L = lua::g_state = lua::new_state();
            lua::open_libraries(L);
            add_game_to_scripts(L);
            const auto read_file = [](const std::string& path, std::string* data) {
                const auto found = cartridge.find(path);
                std::printf("opens %s\n", path.c_str());
                if (found == cartridge.end())
                    return false;
                *data = found->second;
                return true;
            };
            host = std::make_unique<ScriptHost>(read_file);
            menus = std::make_unique<game::MenuManager>(read_file);
            game::MenuStage& stage = menus->m_stages.append(StringId("here"), game::MenuStage());
            stage.m_number = 3;
            stage.m_pixel_width = 0.0025f;
            stage.m_pixel_height = 0.004f;
            menus->m_screen_scale = {1.0f, 1.5f};
            game::g_menus = menus.get();
            g_script_host = host.get();
            delayed = std::make_unique<DelayedCalls>();
            g_delayed_calls = delayed.get();
            object = std::make_unique<game::GameObject>();
            game::g_game = object.get(), game::g_drawer->m_slanted_view = 1;
            object->m_saved_board.set_file(String("game"), String(".bmssv"));
            object->m_profile_board.set_file(String("pkprfl"), String(".bmssv"));
            lua_pushcfunction(L, test_read);
            lua_setfield(L, LUA_GLOBALSINDEX, "TestRead");
        } else if (what == "load") {
            std::printf("load %d\n", static_cast<int>(host->load(part[1], part[2], part[3] == "1")));
        } else if (what == "loadfile") {
            std::printf("load %d\n", static_cast<int>(host->load_by_file_name(part.size() > 1 ? part[1] : "", part.back() == "1")));
        } else if (what == "run") {
            std::printf("ran %d\n", host->run_file(part[1], nullptr, true));
        } else if (what == "does") {
            std::printf("ran %d\n", host->run_file(part[1], nullptr, true));
            scripted->show();
            if (scripted->extra) scripted->show_part();
        } else if (what == "unload") {
            host->unload(part[1]);
        } else if (what == "unloadall") {
            host->unload_all();
        } else if (what == "call") {
            std::vector<std::string> texts;
            const auto values = values_of({part.begin() + 2, part.end()}, texts);
            std::printf("call %d\n", call_with(part[1].c_str(), values));
        } else if (what == "answer") {
            if (find_function(L, part[1].c_str())) {
                const Answer answer = call_pushed(L, 0, "");
                std::printf("answer %d %d %d\n", answer.worked, answer.given, answer.number);
            } else {
                std::printf("no function\n");
            }
        } else if (what == "update") {
            delayed->update(std::bit_cast<float>(static_cast<uint32_t>(std::stoul(part[1], nullptr, 16))), part[2] == "1");
        } else if (what == "clear") {
            delayed->clear();
        } else if (what == "slowend") {
            object->end_slow_motion();
        } else if (what == "presets") {
            for (const CTypedObject* preset : game::g_camera_presets)
                show_fields(*preset);
        } else if (what == "packages") {
            for (const char* name : {"PLAYER", "GAME", "x", "12", "", "Nobody"}) {
                const auto* package = object->m_saved_board.section(name_hash(name)).package;
                if (package)
                    std::printf("package of %s: %s %u\n", name, package->name.c_str(), package->ids.size());
                else
                    std::printf("package of %s: none\n", name);
            }
        } else if (what == "board") {
            game::Blackboard& board = object.get()->*std::map<std::string, game::Blackboard game::GameObject::*>{
                {"profile", &game::GameObject::m_profile_board}, {"now", &game::GameObject::m_board}, {"checkpoint", &game::GameObject::m_checkpoint_board},
                {"saved", &game::GameObject::m_saved_board}, {"volatile", &game::GameObject::m_volatile_board}}.at(part[1]);
            for (size_t i = 2; i < part.size(); ++i) {
                if (!board.has_section(name_hash(part[i])))
                    continue;
                const game::Section& section = board.section(name_hash(part[i]));
                std::printf("section %s %d", part[i].c_str(), section.changed);
                for (const auto& entry : section.values.entries())
                    std::printf(" %08x%c", entry.id, entry.kind);
                std::printf("\n");
            }
        } else if (what == "kept") {
            std::printf("path %s\n", object->m_data_path.c_str());
            for (const auto& [scenario, section] : object->s_blackboard_sections)
                std::printf("section %s %s\n", scenario.c_str(), section.c_str());
            for (const game::Husk& husk : game::g_husks)
                std::printf("husk %s %s %s %d\n", husk.map.c_str(), husk.place.c_str(), husk.name.c_str(), husk.m3C);
            std::printf("camera %d %s\n", areas->m_camera_is_held, areas->m_camera_held_in.c_str());
            for (const game::CameraChange& change : areas->m_camera_changes)
                std::printf("change %s %s %08x %08x\n", change.m_from.c_str(), change.m_to.c_str(), bits(change.m_seconds), bits(change.m_interp));
        } else if (what == "shapes") {
            const auto& shapes = game::touch_shapes();
            for (const auto& [name, shape] : shapes.all()) {
                std::printf("shape %s %d %d %08x %08x %08x %08x", name.c_str(), shape->m_is_closed, shapes.find(name.hash()) == shape.get(),
                            bits(shape->m_least_x), bits(shape->m_least_y), bits(shape->m_most_x), bits(shape->m_most_y));
                for (const Vector3& p : shape->m_points)
                    std::printf(" %08x %08x %08x", bits(p.x), bits(p.y), bits(p.z));
                std::printf("\n");
            }
        } else if (what == "sheets") {
            const auto& sheets = game::sprite_sheets();
            for (const auto* one = sheets.m_sheets.first(); one; one = one->next) {
                std::printf("sheet %s %u %u\n", one->name.c_str(), one->value->m_width, one->value->m_height);
                for (const auto* item = one->value->m_items.first(); item; item = item->next) {
                    std::printf("item %s on %s", item->name.c_str(), item->value->m_sheet->m_is_gone ? "a gone one" : item->value->m_sheet->m_name.c_str());
                    for (const game::SpriteFrame& f : item->value->m_frames)
                        std::printf(" %08x %08x %08x %08x %08x", bits(f.u), bits(f.v), bits(f.width), bits(f.height), bits(f.angle));
                    std::printf("\n");
                }
            }
            std::printf("items");
            for (const auto* one = sheets.m_items.first(); one; one = one->next)
                std::printf(" %s", one->name.c_str());
            std::printf("\n");
        } else if (what == "symbols") {
            int number = 0;
            for (const game::SymbolTable* const table : menus->m_symbols.tables())
                if (const int i = number++; table)
                    std::printf("symbols %d %s %d %d\n", i, table->m_name.c_str(), table->m_first, table->m_count);
                else
                    std::printf("symbols %d none\n", i);
        } else if (what == "object") {
            objects[part[1]].reset(class_table().find(StringId(part[2].c_str()))->code->create());
            push_object(L, *objects[part[1]]);
            lua_setfield(L, LUA_GLOBALSINDEX, part[1].c_str());
        } else if (what == "widget") {
            push_widget(L, *objects[part[2]]);
            lua_setfield(L, LUA_GLOBALSINDEX, part[1].c_str());
        } else if (what == "compose") {
            const CTypedObject* const made = game::make_composition(String(part[1].c_str()), String(part[2].c_str()), part[3] == "1" ? &properties : nullptr);
            std::string name = "none";
            for (const auto& [one, object] : objects)
                if (object.get() == made) name = one;
            std::printf("composed %s\n", name.c_str());
        } else if (what == "listen") {
            listen();
        } else if (what == "inventory") {
            samus = std::make_unique<game::CEntity>();
            has = std::make_unique<game::CInventoryComponent>();
            samus->name = StringId("samus");
            has_settings.name = StringId("INVENTORY");
            has->entity = samus.get();
            has->settings = &has_settings;
            samus->parts.append(has.get());
            samus->ways[static_cast<size_t>(game::Way::kInventory)] = has.get();
            game::EntityLists& lists = game::game_entities();
            lists.m_stepped.add(samus->name, samus.get());
            waits = std::make_unique<game::CEntity>();
            waits->name = StringId("waits");
            lists.m_waiting.push_back(waits.get());
            lists.m_first_player = game::EntityHandle(samus.get());
            if (part[1] == "1") lists.m_player = game::EntityHandle(samus.get());
            level_start = std::make_unique<Start>(*samus);
        } else if (has && items_command(*has, part)) {
        } else if (what == "thing") {
            thing = std::make_unique<Thing>(*samus);
            thing->show();
        } else if (what == "gone") {
            thing.reset();
        } else if (what == "entity") {
            scripted = std::make_unique<Scripted>(part);
        } else if (scripted && scripted->obey(part)) {
        } else if (thing && thing->obey(part)) {
        } else if (level_start && level_start->obey(L, part)) {
        } else if (what == "destroy") {
            objects.erase(part[1]);
        } else {
            std::fprintf(stderr, "no such command: %s\n", what.c_str());
            return 2;
        }
        std::printf("stack %d", lua_gettop(L));
        for (const auto& script : host->scripts())
            std::printf(" %s:%d", script.name.c_str(), script.loads);
        std::printf("\n");
    }
    thing.reset(), scripted.reset(), level_start.reset();
    forget_samus();
    stop();
    return 0;
}

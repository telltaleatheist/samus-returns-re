// Our entities on the requests of tests/world/entities.py and those beside it, which have the original's side. stdin: a command to a line; stdout: what
// each does. The components are doubles, each a class of its own that says what it is asked and leaves the rest to CComponent.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/file/pack_manager.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/actor_class_parts.h"
#include "game/world/actor_classes.h"
#include "game/world/bee_swarm.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_parts.h"
#include "game/world/collision_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/glowfly_parts.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"
#include "game/world/omega_ai.h"
#include "game/world/players.h"
#include "game/world/queen_plasma_arc.h"
#include "game/world/scenario.h"
#include "game/world/scene_model_animation.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"
#include "game/world/swarm_controller.h"
#include "game/world/tsumuri_trail.h"
#include "../collision/say_shapes.h"
#include "no_actions.h"

// The animation is a double, too, which has no actions.
bool msr::game::action_has(const CEntity&, const char*) { return false; }

using namespace msr;
using namespace msr::game;

namespace {
ClassTable table, without_doubles;
bool reading_files = false;                   // actor files are read as if there were no doubles, which have no settings' classes
unsigned bits(float value) { return std::bit_cast<uint32_t>(value); }

constexpr int kDoubles = 256, kFunctions = 160;
struct Known { std::string name; std::vector<int> functions; };
std::array<Known, kDoubles> known;
std::array<CClass, kDoubles> records;
std::vector<std::string> functions;

void show_stream(MemoryStream& stream) {
    std::vector<uint8_t> bytes(stream.size());
    MemoryStream copy;
    if (stream.size()) copy.write(stream);
    copy.move_to(0);
    copy.read(bytes.data(), copy.size());
    for (const uint8_t byte : bytes) std::printf("%02x", byte);
}

float game_time = 0;
std::unique_ptr<EntityLists> kept_lists;
std::unique_ptr<Scenario> scenario;           // of entity_steps.py and scenario_list.py
const ScenarioEntities* the_scenario = nullptr;   // the same, also as it ends
std::vector<CEntity*> every;                  // null once deleted
std::vector<EntityHandle> handles;            // of the same
std::unique_ptr<EntityStore> store;           // of entity_store.py
std::unique_ptr<LevelShapes> level_shapes;    // with real colliders only
bool real_collision = false, quiet = false;
std::map<const CComponent*, std::vector<std::string>> plans;   // what a part does in its next steps
void act(const std::string& what);

// The actor files, for the scenario to look for.
struct Kept : file::Storage {
    std::map<std::string, std::vector<uint8_t>> files;
    std::map<std::string, std::function<void()>> before;   // what is done once such a file is wanted
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        if (const auto found = before.find(path); found != before.end()) found->second();
        if (!files.contains(path)) return file::Status::NotFound;
        *out = files[path];
        return file::Status::Ok;
    }
    file::Status size(const std::string& path, uint64_t* out) override {
        if (!files.contains(path)) return file::Status::NotFound;
        *out = files[path].size();
        return file::Status::Ok;
    }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

std::vector<uint8_t> from_hex(const std::string& text) {
    std::vector<uint8_t> data;
    for (size_t i = 0; i + 1 < text.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(text.substr(i, 2), nullptr, 16)));
    return data;
}

struct CanHide {
    virtual ~CanHide() = default;
    virtual void hide(bool hides) = 0;
};

template <int I> class Double final : public CComponent, public CanHide {
 public:
    const CClass* get_class() const override { return &records[I]; }
    ~Double() override {
        say("end");
        plans.erase(this);
    }
    void take_settings(CCharClassComponent* given, bool its_own) override { say("take"), CComponent::take_settings(given, its_own); }
    void start() override { say("start"), CComponent::start(); }
    void prepare() override { say("prepare"), CComponent::prepare(); }
    void set_params(MemoryStream& given) override { say("params"), CComponent::set_params(given); }
    void set_scenario_params(MemoryStream& given) override { say("scenario"), CComponent::set_scenario_params(given); }
    void set_trigger_params(MemoryStream& given) override { say("trigger"), CComponent::set_trigger_params(given); }
    void pre_begin_play() override { say("pre"), CComponent::pre_begin_play(); }
    void begin_play() override { say("begin"), CComponent::begin_play(); }
    void turned_on() override { say("on"), CComponent::turned_on(); }
    void turned_off() override { say("off"), CComponent::turned_off(); }
    void renew() override { say("renew"), CComponent::renew(); }
    void put_away() override { say("away"); }
    void set_visible(bool visible) override { say(visible ? "shown" : "hidden"); }
    void begins_to_play(CEntity* before) override {
        std::printf("plays after %d\n", before ? 1 : 0);
        say("plays"), CComponent::begins_to_play(before);
    }
    void stops_playing(CEntity*) override { say("stops"); }
    void player_is_reset(Blackboard&) override { say("reset"); }
    void level_changed() override { say("level"); }
    void entered(ScenarioEntities& given) override { say(&given == the_scenario ? "entered" : "entered another"); }
    void left(ScenarioEntities& given) override { say(&given == the_scenario ? "left" : "left another"); }
    bool is_out_of_view() const override { return hidden; }
    void step(float delta) override {
        std::printf("step %s %s %08x %d\n", name(), settings->name.c_str(), bits(delta), kept_lists->m_player_is_stepping);
        CComponent::step(delta);
        if (const auto plan = plans.find(this); plan != plans.end()) {
            const std::string next = plan->second.front();
            plan->second.erase(plan->second.begin());
            if (plan->second.empty()) plans.erase(plan);
            act(next);
        }
    }
    void hide(bool hides) override { hidden = hides; }
    void correct_place(Vector3& place) override {
        say_at("correct", place);
        if (place.x > 0) place = {place.y, place.z, place.x};
    }
    void placed(const Vector3& at) override { say_at("placed", at); }
    void turned(const Vector3& angles) override { say_at("turned", angles); }
    int32_t call(FunctionCall& given) override {
        std::printf("call %s %s %s %s %d ", name(), settings->name.c_str(), given.part.c_str(), given.function.c_str(), given.m30);
        show_stream(given.arguments);
        std::printf("\n");
        const int32_t answer = CComponent::call(given);
        std::printf("answer %d\n", answer);
        return answer;
    }

 private:
    bool hidden = false;
    const char* name() const { return records[I].name; }
    void say(const char* what) const { if (!quiet) std::printf("%s %s %s\n", what, name(), settings ? settings->name.c_str() : "-"); }
    void say_at(const char* what, const Vector3& v) const { std::printf("%s %s %08x %08x %08x\n", what, name(), bits(v.x), bits(v.y), bits(v.z)); }
};

template <int F> void call_named(CTypedObject& object, MemoryStream& given) {
    std::printf("function %s %s ", object.get_class()->name, functions[F].c_str());
    show_stream(given);
    std::printf("\n");
}
using Call = void (*)(CTypedObject&, MemoryStream&);
template <int... F> constexpr std::array<Call, sizeof...(F)> calls_of(std::integer_sequence<int, F...>) { return {call_named<F>...}; }
constexpr auto kCalls = calls_of(std::make_integer_sequence<int, kFunctions>());

template <int I> CTypedObject* create() {
    auto* const made = new Double<I>;
    made->set_defaults();
    return made;
}
template <int I> void declare(CClass& of) {
    for (const int f : known[I].functions)
        if (const StringId id(functions[f].c_str()); !of.function(id)) of.functions->push_back({id, "", nullptr, kCalls[f]});
}
template <int... I> constexpr std::array<ClassCode, sizeof...(I)> codes_of(std::integer_sequence<int, I...>) {
    return {ClassCode{create<I>, declare<I>, nullptr, 0}...};
}
constexpr auto kCodes = codes_of(std::make_integer_sequence<int, kDoubles>());
std::array<ClassCode, kDoubles> codes = kCodes;

void show(const CEntity& e) {
    const ObjectPlace& p = e.place;
    std::printf("entity %s %s %d %d %d %d %08x %08x %08x %08x %08x %08x %08x %08x %08x %u", e.name.c_str(), e.actor_class->name.c_str(), e.actor_class->users, e.m118,
                e.waits_for_group, e.on, bits(e.mC0), bits(e.mC4), bits(e.mC8), bits(e.mCC.x), bits(e.mCC.y), bits(e.mCC.z), bits(e.mD8), bits(e.mDC),
                bits(e.drift_factor), p.m_known);
    for (const auto& row : p.m_matrix.rows)
        for (const float number : row) std::printf(" %08x", bits(number));
    for (const Vector3& v : {p.m_angles, p.m_scale}) std::printf(" %08x %08x %08x", bits(v.x), bits(v.y), bits(v.z));
    std::printf("\n");
    std::map<const CComponent*, int> places;
    int count = 0;
    for (const CComponent* const part : e.parts) {
        places[part] = count++;
        std::printf("part %s %s %d %d %08x %08x %d %d %08x %d %d\n", part->get_class()->name, part->settings->name.c_str(), part->entity == &e, part->order,
                    bits(part->interval), bits(part->m14), part->is_enabled, part->enabled(), bits(part->m20), part->draws_debug, part->m25);
    }
    std::printf("ways");
    for (const CComponent* const way : e.ways) std::printf(" %d", way ? places.at(way) : -1);
    std::printf("\n");
}

int place_of(const CEntity* entity) { return entity ? static_cast<int>(std::find(every.begin(), every.end(), entity) - every.begin()) : -1; }
void show_scenario(const EntityLists& lists) {
    std::printf("scenario");
    for (const auto* const list : {&scenario->m_inside, &scenario->m_arriving, &scenario->m_leaving}) {
        for (const EntityHandle& handle : *list) std::printf(" %d", place_of(handle.get()));
        std::printf(" |");
    }
    std::printf(" going");
    for (const CEntity* const entity : lists.m_going) std::printf(" %d", place_of(entity));
    for (const auto& group : lists.m_enemy_groups) {
        std::printf(" |");
        for (const CEntity* const entity : group) std::printf(" %d", place_of(entity));
    }
    std::printf(" turn %u player %d\n", lists.m_enemy_turn, place_of(lists.m_player.get()));
    for (const CEntity* const e : every) {
        if (!e) continue;
        std::printf("one %d %d %d %d %d %d %08x %08x %u %u", place_of(e), e->is_going, e->on, e->group == scenario.get(), e->sleeps, e->steps_always, bits(e->owed),
                    bits(e->seconds_left), e->steps_taken, e->steps_out_of_view);
        for (const CComponent* const part : e->parts) std::printf(" %d:%08x:%08x", part->is_enabled, bits(part->m14), bits(part->stepped_at));
        std::printf("\n");
    }
}

void show(const EntityLists& lists) {
    for (size_t i = 0; i < every.size(); ++i)
        if (!handles[i].get()) every[i] = nullptr;
    std::printf("lists stepped");
    for (uint32_t i = 0; i < lists.m_stepped.m_names.size(); ++i)
        std::printf(" %s=%d", lists.m_stepped.m_names.begin()[i].c_str(), place_of(lists.m_stepped.m_entities.begin()[i]));
    std::printf(" idle");
    for (uint32_t i = 0; i < lists.m_idle.m_names.size(); ++i)
        std::printf(" %s=%d", lists.m_idle.m_names.begin()[i].c_str(), place_of(lists.m_idle.m_entities.begin()[i]));
    std::printf(" enemies");
    for (const CEntity* const entity : lists.m_enemies) std::printf(" %d", place_of(entity));
    std::printf(" leaving");
    for (const EntityHandle& handle : lists.m_leaving) std::printf(" %d", place_of(handle.get()));
    std::printf(" waiting");
    for (const CEntity* const entity : lists.m_waiting) std::printf(" %d", place_of(entity));
    std::printf(" marks");
    for (const CEntity* const entity : every) entity ? std::printf(" %s:%d%d", entity->name.c_str(), entity->is_new, entity->steps_with_enemies) : std::printf(" -");
    std::printf("\n");
    if (scenario) show_scenario(lists);
}

void show_kept_by_name() {
    const auto say = [](const Vector3& v) { std::printf(" %08x %08x %08x", bits(v.x), bits(v.y), bits(v.z)); };
    const auto name = [](const StringId& of) { return of.c_str()[0] ? of.c_str() : "-"; };
    for (const LevelPoint& point : scenario->m_points) std::printf("point %s", name(point.name)), say(point.at), say(point.angles), std::printf("\n");
    for (const LevelPath& path : scenario->m_paths) {
        std::printf("path %s", name(path.name));
        for (const auto& path_line : path.lines) {
            std::printf(" |");
            for (const Vector3& at : path_line) say(at);
        }
        std::printf("\n");
    }
    for (const LevelShape& one : scenario->m_shapes) {
        said_shapes::said.clear();
        said_shapes::say_shape(one.shape.get());
        std::printf("named %s\n%s", one.name.c_str(), said_shapes::said.c_str());
    }
    for (const CLogicCamera& camera : scenario->m_cameras) {
        std::printf("camera %s %s %d", name(camera.name), name(camera.controller), camera.is_static);
        say(camera.position), say(camera.direction);
        for (const float number : {camera.fov_x, camera.min_extra_z_distance, camera.max_extra_z_distance, camera.default_interpolation}) std::printf(" %08x", bits(number));
        std::printf("\n");
    }
}

// Of players.py. The three, as `every` has them, and which packs are there.
int say_script(lua_State* state) { return std::printf("script %s\n", lua_tostring(state, lua_upvalueindex(1))), 0; }
void show_players(EntityLists& lists, const ActorClasses& classes, const file::PackManager& packs) {
    every.clear(), handles.clear();
    for (const EntityHandle* const player : {&lists.m_first_player, &lists.m_second_player, &lists.m_third_player}) {
        CEntity* const one = player->get();
        every.push_back(one), handles.emplace_back(one);
        if (!one) { std::printf("nobody\n"); continue; }
        show(*one);
        std::printf("player %u %u %d %d\n", one->m38, one->mE4, one->steps_with_enemies, one == lists.m_player.get());
        for (const CComponent* const part : one->parts)
            if (const auto* const its = dynamic_cast<const CCollisionComponent*>(part)) {
                std::printf("layers");
                for (const ColliderRow& row : its->m_rows) std::printf(" %s=%x", row.m_name.c_str(), row.m_collider->m_layers);
                std::printf("\n");
            }
    }
    std::printf("files");
    for (const char* const file : {"samus", "morphball", "samuszerolow"})
        if (const CCharClass* const of = classes.find(StringId(file))) std::printf(" %s:%d", file, of->users);
    std::printf("\npacks");
    for (const char* const fusion : {"", "_fusion"})
        for (const char* const suit : {"common", "power", "varia", "gravity"})
            if (const std::string name = std::string(suit) + fusion; packs.is_mounted(StringId(("packs/players/" + name + ".pkg").c_str()))) std::printf(" %s", name.c_str());
    for (const char* const own : {"samus", "samus_discardables"})
        if (packs.is_mounted(StringId((std::string("packs/players/") + own + ".pkg").c_str()))) std::printf(" %s", own);
    std::printf("\n");
}

// Of entity_store.py: what the store has, and how many use each actor file.
void show_store(const ActorClasses& classes) {
    std::printf("store");
    for (const auto* node = store ? store->kept().first() : nullptr; node; node = node->next) {
        std::printf(" %s:%d", node->key.c_str(), node->value->at_rest);
        for (const EntityStore::Row& row : node->value->rows) std::printf(" %s=%d", row.entity->name.c_str(), row.at_rest);
    }
    const CEntity* const boss = kept_lists->m_boss.get();
    const auto at = std::find(every.begin(), every.end(), boss);
    std::printf("\nboss %d", !boss ? -1 : static_cast<int>(at - every.begin()));
    std::printf("\nclasses");
    for (const auto* node = classes.first(); node; node = node->next) std::printf(" %s:%d", node->key.c_str(), node->value->users);
    std::printf("\n");
}

// What a part does in its step, or the test between two.
void act(const std::string& what) {
    std::istringstream words(what);
    std::string name;
    size_t which = 0;
    int more = 0;
    words >> name >> which >> more;
    CEntity* const one = which < handles.size() ? handles[which].get() : every.at(which);   // one deleted in this same step is gone
    if (!one) return;
    if (name == "add") kept_lists->add(one);
    if (name == "remove") kept_lists->remove(one);
    if (name == "delete_later") kept_lists->delete_later(*one);
    if (name == "scenario_add") scenario->add(one);
    if (name == "scenario_remove") scenario->remove(one);
    if (name == "scenario_later") scenario->remove_later(*one);
    if (name == "turn") one->turn(more != 0);
    if (name == "enable") one->parts[static_cast<uint32_t>(more) / 2]->enable(more % 2 != 0);
}

// An actor file that isn't there as a spawn point asks for it, and has come when the point gives it back: who uses it by then keeps it.
template <typename Files>
bool gives_back_what_it_had(Files& files, const file::Registry& devices, const std::vector<uint8_t>& data) {
    const std::string late = "actors/characters/late/charclasses/late.bmsad";
    ActorClasses classes(devices);
    CSpawnPointComponent point;
    point.makes = StringId("late");
    point.use_file();
    files[late] = data;
    const CCharClass* const its = classes.use(point.makes);
    point.let_file_go();
    bool right = its && classes.find(point.makes) == its && its->users == 1;
    point.use_file();
    right = right && its->users == 2;
    point.let_file_go();
    right = right && its->users == 1;
    files.erase(late);
    return right;
}

Vector3 read_vector(std::istringstream& words) {
    uint32_t w[3]{};
    for (uint32_t& word : w) words >> std::hex >> word >> std::dec;
    return {std::bit_cast<float>(w[0]), std::bit_cast<float>(w[1]), std::bit_cast<float>(w[2])};
}

}  // namespace

namespace msr {
const ClassTable& class_table() { return reading_files ? without_doubles : table; }   // in place of the one in classes.cpp
}  // namespace msr

int main() {
    for (CClass* const own : std::initializer_list<CClass*>{
             &CCharClassComponent::s_class, &CCharClassModelUpdaterComponent::s_class, &CCharClassAnimationComponent::s_class, &CCharClassFXComponent::s_class,
             &CCharClassCollisionComponent::s_class, &CCharClassMenuAnimationChangeComponent::s_class,
             &CCharClassGrabComponent::s_class, &CCharClassSceneModelAnimationComponent::s_class,
             &CCharClassBillboardComponent::s_class, &CCharClassSwarmControllerComponent::s_class, &CCharClassFlockingSwarmControllerComponent::s_class,
             &CCharClassBeeSwarmControllerComponent::s_class, &CComponent::s_class}) {
        own->build();
        table.add(own);
        without_doubles.add(own);
    }
    for (CClass* const own : std::initializer_list<CClass*>{&CBillboardCollisionComponent::s_class, &CBillboardLifeComponent::s_class, &CGlowflyAnimationComponent::s_class, &COmegaAttackComponent::s_class, &CStalactiteMovement::s_class, &CManicMinerBotAttackComponent::s_class,
                                                                 &CTsumuriAcidDroolCollision::s_class, &CQueenPlasmaArcCollision::s_class}) own->build(), without_doubles.add(own);   // their settings are of a class that isn't named after them
    lua::g_state = luaL_newstate();
    std::map<std::string, std::unique_ptr<CCharClass>> actors;
    Kept rom, save;
    std::unique_ptr<file::Files> files;
    std::unique_ptr<ActorClasses> classes;
    kept_lists = std::make_unique<EntityLists>(game_time);
    std::unique_ptr<CEntity> entity;
    std::string line;
    int doubles = 0;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name, more;
        words >> what >> name;
        EntityLists& lists = *kept_lists;
        if (what == "actor") {
            words >> more;
            const std::vector<uint8_t> data = from_hex(more);
            rom.files["actors/" + name + ".bmsad"] = data;
            auto& actor = actors[name] = std::make_unique<CCharClass>();
            reading_files = true;
            if (!actor->read(data)) return 3;
            reading_files = false;
            actor->name = StringId(name.c_str());   // as ActorClasses::use leaves it
            actor->users = 1;
        } else if (what == "file") {
            words >> more;
            rom.files[name] = from_hex(more);
        } else if (what == "real") {       // level.py: no double for it
            if (name != CCollisionComponent::s_class.name) return 4;
            real_collision = true;
        } else if (what == "function") {   // of the class that comes next
            known[static_cast<size_t>(doubles)].functions.push_back(static_cast<int>(functions.size()));
            functions.push_back(name);
        } else if (what == "class") {      // its parent comes before it
            const auto i = static_cast<size_t>(doubles++);
            bool creates = false;
            words >> more >> creates;
            known[i].name = name;
            if (!creates) codes[i].create = nullptr;
            const CClass* parent = &CComponent::s_class;
            for (const CClass& other : records)
                if (other.name && more == other.name) parent = &other;
            records[i] = {known[i].name.c_str(), parent, &codes[i]};
        } else if (what == "classes") {
            files = file::start_files(&rom, &save);
            classes = std::make_unique<ActorClasses>(files->devices);
            reading_files = true;
            for (const auto& [name_of, actor] : actors) classes->load(StringId(name_of.c_str()), ("actors/" + name_of + ".bmsad").c_str());
            reading_files = false;
            if (real_collision) CCollisionComponent::s_class.build(), table.add(&CCollisionComponent::s_class);
            for (int i = 0; i < doubles; ++i) {
                records[static_cast<size_t>(i)].build();        // of the real one's too, for the doubles that derive from it
                if (!real_collision || known[static_cast<size_t>(i)].name != CCollisionComponent::s_class.name) table.add(&records[static_cast<size_t>(i)]);
            }
        } else if (what == "factors") {
            auto& t = CTunableAbilityPhaseDisplacement::s_tunable;
            for (float* const factor : {&t.alpha_factor, &t.gamma_factor, &t.zeta_factor, &t.omega_factor, &t.queen_factor, &t.ridley_factor, &t.manic_miner_bot_factor})
                *factor = std::stof(name), words >> name;
        } else if (what == "make") {
            int flags = 0;
            words >> more >> flags;
            entity.reset(make_entity(lists, more.c_str(), actors.at(name).get(), static_cast<uint8_t>(flags)));
            show(*entity);
        } else if (what == "put" || what == "face") {   // `name`: whether its movement may correct it
            const Vector3 given = read_vector(words);
            what == "put" ? entity->put_at(given, name == "1") : entity->face(given);
            show(*entity);
        } else if (what == "matrix") {     // as if it had been given one, with its place
            for (auto& row : entity->place.m_matrix.rows)
                for (float& number : row) number = std::bit_cast<float>(static_cast<uint32_t>(std::stoul(name, nullptr, 16))), words >> name;
            entity->place.m_known = ObjectPlace::kMatrix;
        } else if (what == "fresh") {      // another game object
            quiet = true;
            store.reset();
            scenario.reset();
            kept_lists = std::make_unique<EntityLists>(game_time);
            quiet = false;
            every.clear();
            handles.clear();
            plans.clear();
            g_time_speed = 1.0f;
        } else if (what == "new") {
            int flags = 0;
            words >> flags >> more;
            every.push_back(make_entity(lists, more.c_str(), actors.at(name).get(), static_cast<uint8_t>(flags)));
            handles.emplace_back(every.back());
            show(lists);
        } else if (what == "find") {
            int flags = 0;
            words >> flags;
            const CEntity* const found = lists.find(StringId(name == "-" ? "" : name.c_str()), static_cast<uint8_t>(flags));
            std::printf("found %d\n", found ? static_cast<int>(std::find(every.begin(), every.end(), found) - every.begin()) : -1);
        } else if (what == "settle") {
            lists.settle();
            show(lists);
        } else if (what == "add" || what == "remove" || what == "delete" || what == "rename" || what == "going") {
            CEntity*& one = every[static_cast<size_t>(std::stoi(name))];
            words >> more;
            if (what == "add") lists.add(one);
            if (what == "remove") lists.remove(one);
            if (what == "delete") delete one, one = nullptr;
            if (what == "rename") one->name = StringId(more.c_str());
            if (what == "going") one->is_going = more != "0", one->mE4 = more == "2";
            show(lists);
        } else if (what == "group") {
            static ScenarioEntities some(lists);
            entity->group = name == "1" ? &some : nullptr;
        } else if (what == "scenario") {   // entity_steps.py from here on
            if (real_collision) level_shapes = std::make_unique<LevelShapes>(), g_level_shapes = level_shapes.get(), g_step_count = 0;
            scenario = std::make_unique<Scenario>(lists, StringId("level"), StringId("scenario"));
            the_scenario = lists.m_scenario = scenario.get();
            game_time = 0;
        } else if (what == "list") {       // scenario_list.py from here on: a level's list, and the actor files it may ask for
            const std::vector<uint8_t> data = from_hex(name);
            const std::unique_ptr<uint8_t[]> exact(new uint8_t[data.size()]);   // a sanitizer sees a read past it
            std::copy(data.begin(), data.end(), exact.get());
            while (words >> more) classes->find(StringId(more.c_str()))->users = 1;
            std::printf("read %d\n", scenario->read_list({exact.get(), data.size()}, *classes));
            for (const float number : scenario->m318) std::printf(" %08x", bits(number));
            for (const CCharClass* const one : scenario->m_classes) std::printf(" %s:%d", one->name.c_str(), one->users);
            std::printf("\n");
            for (const EntityHandle& handle : scenario->m_actors) {
                every.push_back(handle.get());
                handles.push_back(handle);
                show(*handle.get());
                std::printf("actor %d %d %d\n", handle.get()->steps_with_enemies, handle.get()->was_placed, handle.get()->was_turned);
            }
            show_kept_by_name();
            for (const auto& [group, members] : scenario->m_groups) {
                std::printf("group %s", group.c_str());
                for (const EntityHandle& handle : members) std::printf(" %d", place_of(handle.get()));
                std::printf("\n");
            }
        } else if (what == "loose") {      // sub-areas, each the names that stand in, and those of each setup
            SubAreas areas;
            std::vector<uint8_t> file(8);    // one with as many of both
            std::vector<std::vector<std::string>> given;
            for (std::string area = name; !area.empty(); area.clear(), words >> area) {
                for (char& letter : area) letter = letter == ';' || letter == ',' ? ' ' : letter;
                std::istringstream names(area);
                for (given.emplace_back(); names >> area;) given.back().push_back(area == "-" ? "" : area);
            }
            const auto count = [&](size_t of) { for (int i = 0; i < 4; ++i) file.push_back(static_cast<uint8_t>(of >> 8 * i)); };
            count(given.size());
            for (const auto& names : given) {
                file.push_back(0), count(names.size() / 3);
                for (size_t i = 0; i < names.size() / 3; ++i) file.insert(file.end(), 1 + 5 + 3 * 4 + 1 + 1, 0);
            }
            if (!areas.read(file, StringId("s"), nullptr)) return 1;
            for (size_t i = 0; i < given.size(); ++i) {
                SubArea& area = areas.areas()[static_cast<uint32_t>(i)];
                area.m_actors = StringId(given[i][0].c_str()), area.m_area_actors = StringId(given[i][1].c_str());
                size_t at = 2;
                for (SubAreaSetup& setup : area.m_setups)
                    for (StringId SubAreaSetup::*its : {&SubAreaSetup::m_actors, &SubAreaSetup::m_area_actors, &SubAreaSetup::m_setup_actors})
                        setup.*its = StringId(given[i][at++].c_str());
            }
            gather_loose_actors(areas, *scenario);
            auto groups = scenario->m_groups;
            std::sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return std::string(a.first.c_str()) < b.first.c_str(); });
            for (const auto& [group, members] : groups) {
                std::printf("group %s", group.c_str());
                for (const EntityHandle& handle : members) std::printf(" %d", place_of(handle.get()));
                std::printf("\n");
            }
        } else if (what == "players") {    // players.py from here on: the game's difficulty and what is forced
            static GameObject& game = *new GameObject;   // its end is the program's
            struct Now {                       // the game, as a player's suit is looked for through it
                ~Now() { g_game->m_entities = nullptr, g_game = nullptr; }
            } const now;
            g_game = &game, game.m_entities = &lists;
            if (name == "new") {
                lua_createtable(lua::g_state, 0, 2);
                for (const char* const callback : {"OnNewPlayerCreated", "OnPlayerReinit"}) {
                    lua_pushstring(lua::g_state, callback);
                    lua_pushcclosure(lua::g_state, say_script, 1);
                    lua_setfield(lua::g_state, -2, callback);
                }
                lua_setglobal(lua::g_state, "guicallbacks");
                for (const char* const fusion : {"", "_fusion"})
                    for (const char* const suit : {"common", "power", "varia", "gravity"}) rom.files[std::string("packs/players/") + suit + fusion + ".pkg"].resize(12);
                for (const char* const own : {"samus", "samus_discardables"}) rom.files[std::string("packs/players/") + own + ".pkg"].resize(12);
                // The three files are read here, after the players before are gone.
                rom.before["packs/players/samus_discardables.pkg"] = [&classes] {
                    reading_files = true;
                    for (const char* const file : {"samus", "morphball", "samuszerolow"})
                        if (!classes->find(StringId(file))) classes->load(StringId(file), "");
                    reading_files = false;
                };
                mount_player_packs(game, *files->manager, true, false);
            } else if (name == "gone") {
                drop_players(lists, *classes);
            } else if (name == "reset") {
                reset_players(lists, game.m_board);
            } else if (name == "level") {
                tell_player_of_level(lists);
            } else if (name == "play") {
                words >> more;
                let_play(lists, every[static_cast<size_t>(std::stoi(more))]);
            } else if (name == "layers") {
                for (const CEntity* const one : every)
                    if (auto* const its = one ? dynamic_cast<CCollisionComponent*>(one->way(Way::kCollision)) : nullptr)
                        for (ColliderRow& row : its->m_rows) row.m_collider->m_layers = 0x55;
            } else {
                words >> game.m_fusion_is_forced >> game.m_hard_is_forced;
                game.m_profile_board.set(StringId("SETTINGS").hash(), StringId("Difficulty"), int32_t{std::stoi(name)});
                make_players(game, lists, *classes, *files->manager);
                std::printf("fusion %d hard %d\n", game.m_fusion, game.m_hard);
            }
            show_players(lists, *classes, *files->manager);
        } else if (what == "store") {      // entity_store.py from here on; `more`: which actor file, mostly
            words >> more;
            CCharClass* const of = name == "new" || name == "spawn" ? nullptr : classes->find(StringId(more.c_str()));
            int number = 0;
            if (name == "new") {           // its actor files: name, users, how many are stored or - for what the file says
                std::vector<std::array<std::string, 3>> rows;
                for (std::array<std::string, 3> row{more}; !row[0].empty(); row = {}, words >> row[0]) words >> row[1] >> row[2], rows.push_back(row);
                classes.reset();
                reading_files = true;
                if (!gives_back_what_it_had(rom.files, files->devices, rom.files["actors/" + rows[0][0] + ".bmsad"]))
                    return std::fprintf(stderr, "an actor file's use that failed is given back\n"), 1;
                classes = std::make_unique<ActorClasses>(files->devices);
                for (const auto& row : rows) classes->use(StringId(row[0].c_str()), ("actors/" + row[0] + ".bmsad").c_str());
                reading_files = false;
                for (const auto& row : rows) {
                    CCharClass& its = *classes->find(StringId(row[0].c_str()));
                    its.users = std::stoi(row[1]);
                    if (row[2] != "-") its.is_stored = row[2] != "0", its.stored = std::stoi(row[2]);
                }
                store = std::make_unique<EntityStore>(lists, *classes);
            } else if (name == "make") {
                store->make(*of, words >> number && number);
            } else if (name == "list") {
                List<CCharClass*> list;
                for (list.append(of); words >> more;) list.append(classes->find(StringId(more.c_str())));
                store->make_all(list);
            } else if (name == "each") {
                store->make_of_each_class();
            } else if (name == "take") {
                words >> number;
                every.push_back(make_entity(lists, "asked", of, static_cast<uint8_t>(number)));
                handles.emplace_back(every.back());
                if (every.back()) show(*every.back()), std::printf("used %u %d\n", every.back()->mE4, every.back()->is_new);
            } else if (name == "back") {
                CEntity* const one = every[static_cast<size_t>(std::stoi(more))];
                scenario->remove(one);
                const bool done = store->put_back(*one);
                std::printf("back %d\n", done);
            } else if (name == "used") {
                std::printf("some %d\n", store->delete_used(StringId(more.c_str())));
            } else if (name == "forget") {
                store->forget(StringId(more.c_str()));
            } else if (name == "unused") {
                store->forget_unused();
            } else if (name == "leaves") {
                scenario->empty(), lists.delete_those_going(), scenario->empty(), lists.settle();
            } else if (name == "waiting") {
                lists.delete_those_waiting();
            } else if (name == "let") {
                classes->let_go(StringId(more.c_str()));
            } else if (name == "place") {
                CEntity& one = *every[static_cast<size_t>(std::stoi(more))];
                one.put_at(read_vector(words), false);
                one.face(read_vector(words));
            } else if (name == "spawn") {  // a spawn point enters or leaves; the actor file; which
                static std::unique_ptr<CSpawnPointComponent> of_the_store;
                if (!of_the_store) of_the_store = std::make_unique<CSpawnPointComponent>();
                CSpawnPointComponent& point = *of_the_store;     // the same one leaves that entered
                point.makes = StringId(more == "-" ? "" : more.c_str());
                words >> more;
                more == "enters" ? point.entered(*scenario) : point.left(*scenario);
            } else {                       // its end, and of what was in use
                store.reset();
                lists.delete_those_going();
            }
            show(lists);
            show_store(*classes);
        } else if (what == "first") {      // the game's first player, or the second
            words >> more;
            (more == "0xf0" ? lists.m_first_player : lists.m_second_player) = every[static_cast<size_t>(std::stoi(name))];
        } else if (what == "damaged") {
            quiet = true;
            const std::vector<uint8_t> data = from_hex(name);
            const std::unique_ptr<uint8_t[]> exact(new uint8_t[data.size()]);
            std::copy(data.begin(), data.end(), exact.get());
            const bool read = Scenario(lists, StringId("level"), StringId("scenario")).read_list({exact.get(), data.size()}, *classes);
            lists.settle();
            quiet = false;
            std::printf("damaged %d\n", read);
        } else if (what == "end") {        // of the scenario
            scenario.reset();
            lists.settle();
            show(lists);
        } else if (what == "enemy") {
            actors.at(name)->not_enemy = {};
            actors.at(name)->mE4 = {};
        } else if (what == "act") {
            act(line.substr(4));
            show(lists);
        } else if (what == "plan") {       // the part's number, then what it does
            int part = 0;
            words >> part;
            std::getline(words >> std::ws, more);
            plans[every[static_cast<size_t>(std::stoi(name))]->parts[static_cast<uint32_t>(part)]].push_back(more);
        } else if (what == "player") {
            lists.m_player = every[static_cast<size_t>(std::stoi(name))];
        } else if (what == "camera") {     // its first part passes for one
            CEntity& one = *every[static_cast<size_t>(std::stoi(name))];
            one.ways[static_cast<size_t>(Way::kCamera)] = one.parts[0];
        } else if (what == "speed") {
            g_time_speed = std::bit_cast<float>(static_cast<uint32_t>(std::stoul(name, nullptr, 16)));
        } else if (what == "interval") {
            int part = 0;
            words >> part >> more;
            every[static_cast<size_t>(std::stoi(name))]->parts[static_cast<uint32_t>(part)]->interval = std::bit_cast<float>(static_cast<uint32_t>(std::stoul(more, nullptr, 16)));
        } else if (what == "one") {        // its numbers that nothing ported sets
            CEntity& one = *every[static_cast<size_t>(std::stoi(name))];
            uint32_t left = 0;
            words >> one.sleeps >> one.may_wake >> one.steps_always >> std::hex >> left;
            one.seconds_left = std::bit_cast<float>(left);
        } else if (what == "hide") {
            for (const Way way : {Way::kModelUpdater, Way::kBillboard})
                if (CComponent* const part = every[static_cast<size_t>(std::stoi(name))]->way(way)) words >> std::ws, dynamic_cast<CanHide&>(*part).hide(words.peek() == '1');
        } else if (what == "actors" || what == "group_of") {
            ScenarioEntities::Handles* list = &scenario->m_actors;
            if (what == "group_of") list = &scenario->m_groups.emplace_back(StringId(name.c_str()), ScenarioEntities::Handles()).second;
            for (size_t which; words >> which;) list->emplace_back(every[which]);
        } else if (what == "turn_group") {
            words >> more;
            const bool done = scenario->turn_group(StringId(name.c_str()), more == "1");
            std::printf("done %d\n", done);
            show(lists);
        } else if (what == "turn_but") {
            std::string staying;
            int spawns = 0;
            words >> more >> staying >> spawns;
            const bool done = scenario->turn_group(StringId(name.c_str()), more == "1", StringId(staying.c_str()), spawns);
            std::printf("done %d\n", done);
            show(lists);
        } else if (what == "step") {       // with the camera, in the main menu, in a cutscene; the seconds and the time
            static bool cutscene;
            const Vector3 numbers = read_vector(words);
            cutscene = name[2] == '1';
            game_time = numbers.y;
            ++g_step_count;
            lists.step(numbers.x, name[0] == '1', name[1] == '1', [] { return cutscene; }, [] {}, [](const CEntity&, const CEntity&) { std::puts("ear"); });
            show(lists);
        } else if (what == "space") {      // level.py: what stands in the level's space
            const Space& space = level_shapes->m_space;
            std::printf("space %zu %u", space.m_colliders.size(), space.m_in_tree.size());
            for (const ColliderGroup& group : space.m_groups) std::printf(" %u", group.m_colliders.size());
            std::printf("\n");
            for (const Collider* const one : space.m_colliders) {
                std::printf("collider %s %x %d %d", one->m_name.c_str(), one->m_layers, one->m_in_tree, one->m_bounds_are_old);
                for (const auto& row : one->m_place.rows)
                    for (const float number : row) std::printf(" %08x", bits(number));
                std::printf("\n");
            }
        } else if (what == "turn") {
            entity->turn(name == "1");
            show(*entity);
        } else if (what == "enable") {
            words >> more;
            entity->parts[static_cast<uint32_t>(std::stoi(name))]->enable(more == "1");
            show(*entity);
        } else if (what == "ask") {
            words >> more;
            FunctionCall given;
            given.part = StringId(name == "-" ? "" : name.c_str());
            given.function = StringId(more.c_str());
            entity->call(given);
            std::printf("asked ");
            show_stream(given.arguments);
            std::printf("\n");
        } else if (what == "drop") {
            const CCharClass* const of = entity->actor_class;
            entity.reset();
            std::printf("users %d\n", of->users);
        }
    }
    quiet = true;
    scenario.reset();
    kept_lists.reset();
    return 0;
}

// The files of our sub-areas on the requests of tests/world/sub_area_files.py, which has the original's side. stdin: a command to a line, "-" for an empty
// name; stdout: what each does and leaves.
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>

#include "game/engine/game_object.h"
#include "game/file/pack_manager.h"
#include "game/world/actor_classes.h"
#include "game/world/entity.h"
#include "game/world/scenario_entities.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading_steps.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"

#include "printing_cartridge.h"

using namespace msr;
using namespace msr::game;

namespace {

std::vector<uint8_t> bytes(const std::string& hex) {
    std::vector<uint8_t> data;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return data;
}

void say(const char* what, const StringId& name) { std::printf("%s %s\n", what, name.c_str()); }

void show(const char* what, const List<StringId>& names) {
    std::printf("%s", what);
    for (const StringId& name : names) std::printf(" [%s]", name.c_str());
    std::printf("\n");
}

void show(const char* what, const SubAreaFiles& files) {
    std::printf("%s\n", what);
    show("actor files", files.m_actor_files), show("cutscenes", files.m_cutscenes), show("packs", files.m_packs);
}

void add_names(const List<StringId>& from, List<StringId>& to) {
    for (const StringId& name : from) to.append(name);
}

}  // namespace

namespace msr::game {
void use_camera_shape(const StringId&) {}
void stop_camera_shape(const StringId&) {}
void settle_camera_shapes() {}
void let_effects_go() { std::puts("effects"); }
void drop_cutscene(const StringId& name) { say("drops", name); }
void load_cutscene(const StringId& name) { say("loads", name); }
void let_stored_entities_go(const StringId& name) { say("ends", name); }
void forget_stored_entities(const StringId& name) { say("forgets", name); }
void let_all_stored_entities_go() { std::puts("ends all"); }
void store_entities(const List<CCharClass*>& of) {
    std::printf("stores");
    for (const CCharClass* const one : of) std::printf(" %s", one ? one->name.c_str() : "-");
    std::printf("\n");
}
void delete_entities_going() { std::puts("deletes"); }
void stop_level_sounds() { std::puts("sounds"); }
void stop_filmed_camera() {}
void end_filmed_camera() {}
void settle_scenario() { std::puts("settles"); }
void free_put_off_drawing() { std::puts("drawing"); }
}  // namespace msr::game

int main() {
    build_classes();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));   // whose level a point looks for its group in: none
    new (&g_game->m_board) Blackboard;                                       // and what is kept of whether it is on: nothing
    Cartridge rom("rom:/"), save("data:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<ActorClasses> actors;
    std::unique_ptr<SubAreas> areas;
    std::unique_ptr<EntityLists> lists;
    std::unique_ptr<ScenarioEntities> scenario;
    std::map<std::string, std::unique_ptr<CEntity>> points;
    std::map<std::string, std::unique_ptr<CCharClassComponent>> settings;
    std::map<std::string, file::FilePtr> held;
    std::vector<std::string> names;
    std::string line;
    const float game_time = 0;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name, more;
        words >> what >> name >> more;
        if (what == "new") {
            scenario.reset(), points.clear(), settings.clear(), lists.reset();
            held.clear(), areas.reset(), actors.reset(), files.reset();
            rom.files.clear(), names.clear();
        } else if (what == "file") {
            rom.files[name] = {"whole", bytes(more)};
        } else if (what == "name") {
            names.push_back(name);
        } else if (what == "boot") {
            files = file::start_files(&rom, &save);
            actors = std::make_unique<ActorClasses>(files->devices);
            lists = std::make_unique<EntityLists>(game_time);
            scenario = std::make_unique<ScenarioEntities>(*lists);
            areas = std::make_unique<SubAreas>();
            std::printf("table %d\n", files->table_read);
        } else if (what == "areas") {
            const auto& data = rom.files.at("maps/levels/level/" + name + "/" + name + ".bmssa").data;
            std::printf("areas %d\n", areas->read(data, StringId(name.c_str()), nullptr));
        } else if (what == "point") {      // name, kind, what the level's list tells it
            std::string told;
            words >> told;
            std::unique_ptr<CComponent> part;
            if (more == "plain") part = std::make_unique<CSpawnPointComponent>();
            if (more == "swarm") part = std::make_unique<CFleechSwarmSpawnPointComponent>();
            if (more == "other") part = std::make_unique<CComponent>();
            auto& its = settings[name] = std::make_unique<CCharClassComponent>();
            its->name = StringId(more == "none" ? "ELSE" : "SPAWNPOINT");
            if (!part) part = std::make_unique<CSpawnPointComponent>();
            part->take_settings(its.get(), false);
            CEntity& entity = *(points[name] = std::make_unique<CEntity>());
            entity.name = StringId(name.c_str());
            entity.add(std::move(part));
            if (auto* const point = dynamic_cast<CSpawnPointComponent*>(entity.parts[0])) {
                MemoryStream given;
                const std::vector<uint8_t> data = bytes(told);
                given.write(data.data(), static_cast<uint32_t>(data.size()));
                given.move_to(0);
                point->set_scenario_params(given);
                say("makes", point->makes);
            }
        } else if (what == "makes") {
            FunctionCall given;
            given.function = StringId("CharClass");
            given.m30 = true;
            given.arguments.write(more.c_str(), static_cast<uint32_t>(more.size()) + 1);
            auto& point = dynamic_cast<CSpawnPointComponent&>(*points.at(name)->parts[0]);
            std::printf("answer %d\n", point.call(given));
            say("makes", point.makes);
        } else if (what == "group") {
            auto& group = scenario->make_group(StringId(name.c_str()));
            for (std::string each = more; !each.empty() && each != "-"; each.clear(), words >> each) group.emplace_back(points.at(each).get());
        } else if (what == "enter") {
            const SubAreaState& state = areas->begin()[std::stoi(name)];
            areas->plan_files(state, scenario.get(), files->manager->sets());
            show("go", areas->going()), show("come", areas->coming());
            areas->change_files(*files->manager, *actors);
        } else if (what == "drop") {
            areas->drop_files(*files->manager);
        } else if (what == "open") {
            file::FilePtr file;
            std::printf("found %d\n", files->devices.open_file(name, &file));
            if (file) held[name] = std::move(file);
        } else if (what == "close") {
            held.erase(name);
        } else if (what == "use") {
            std::printf("used %d\n", actors->use(StringId(name.c_str())) != nullptr);
        } else if (what == "let_go") {
            if (CCharClass* const one = actors->find(StringId(name.c_str()))) actors->let_go(*one);
        } else if (what == "mount") {
            std::printf("good %d\n", files->manager->mount(StringId(name.c_str())));
        }
        if (what != "enter" && what != "drop" && what != "use" && what != "let_go" && what != "open" && what != "close" && what != "mount") continue;
        show("loaded", areas->loaded());
        for (const auto& pack : files->packs->packs()) std::printf("pack %s %d %d %d\n", pack->name.c_str(), pack->mounts, pack->open_files, pack->locked);
        for (const std::string& known : names)
            if (const CCharClass* const one = actors->find(StringId(known.c_str()))) std::printf("actor %s %d\n", known.c_str(), one->users);
    }
}

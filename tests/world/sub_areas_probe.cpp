// Our reader of a level's sub-areas on what tests/world/sub_areas.py sends: a scenario, the names of its music, what the blackboard has and the file,
// each with its length. The answer is a length and a text that says what the manager holds then, or "damaged".
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "game/data/file_reader.h"
#include "game/engine/blackboard.h"
#include "game/world/sub_areas.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kSection = 0x1234;
std::string said, used;

void say(const char* what, std::initializer_list<const StringId*> names) {
    said += what;
    const char* between = "";
    for (const StringId* name : names) said += std::string(between) + name->c_str(), between = "|";
}

void say_names(const List<StringId>& names) {
    said += "names";
    for (const StringId& name : names) said += std::string("|") + name.c_str();
    said += "\n";
}

void say_states(const char* what, SubAreas& all) {
    for (const SubAreaState& state : all) say(what, {&state.m_area->m_name, &state.m_setup}), said += "\n";
}

void say_all(SubAreas& all) {
    for (const SubArea& a : all.areas()) {
        say("area ", {&a.m_name, &a.m_actors, &a.m_blocks, &a.m_scenery, &a.m_area_lights, &a.m_area_actors, &a.m_pack, &a.m_setup_key});
        said += "\n";
        for (const SubAreaSetup& s : a.m_setups) {
            say("setup ", {&s.m_name, &s.m_look, &s.m_sound, &s.m_scenery, &s.m_area_lights, &s.m_lights, &s.m_area_actors, &s.m_setup_actors, &s.m_actors,
                           &s.m_blocks, &s.m_walls, &s.m_pack});
            said += s.m_cameras_wait ? "|1\n" : "|0\n";
            say_names(s.m_actor_files), say_names(s.m_cameras), say_names(s.m_cutscenes);
        }
    }
    say_states("state ", all);
}

void read_music(data::FileReader file, List<MusicOfKind>& music) {
    music.resize(file.take<uint32_t>());
    for (MusicOfKind& kind : music) {
        kind.m_kind = StringId(file.text());
        kind.m_setups.resize(file.take<uint32_t>());
        for (MusicOfSetup& setup : kind.m_setups) {
            setup.m_setup = StringId(file.text());
            setup.m_areas.resize(file.take<uint32_t>());
            for (MusicOfArea& area : setup.m_areas) area.m_area = StringId(file.text());
        }
    }
}

bool part(std::vector<uint8_t>& bytes) {
    uint32_t size;
    if (std::fread(&size, 4, 1, stdin) != 1) return false;
    bytes = std::vector<uint8_t>(size);   // exactly as long, so that a sanitizer sees a read past the end
    return std::fread(bytes.data(), 1, size, stdin) == size;
}

}  // namespace

namespace msr::game {
void use_camera_shape(const StringId& name) { used += std::string("camera ") + name.c_str() + "\n"; }
void settle_camera_shapes() { used += "settled\n"; }
}  // namespace msr::game

int main() {
    SubAreas all;   // the same one for all, as in the game
    std::vector<uint8_t> scenario, names, kept, file;
    while (part(scenario) && part(names) && part(kept) && part(file)) {
        said.clear(), used.clear();
        List<MusicOfKind> music;
        read_music(data::FileReader(names), music);
        Blackboard board;
        for (data::FileReader texts(kept); texts.at() < kept.size();) {
            const StringId key(texts.text());
            board.set(kSection, key, String(texts.text()));
        }
        if (all.read(file, StringId(reinterpret_cast<const char*>(scenario.data())), music.empty() ? nullptr : &music)) {
            say_all(all);
            all.start(board, kSection);
            say_states("started ", all);
            said += used;
            std::set<std::string> shapes{"no such shape"};
            for (const SubArea& area : all.areas())
                for (const SubAreaSetup& setup : area.m_setups)
                    for (const StringId& each : setup.m_cameras) shapes.insert(each.c_str());
            for (const std::string& each : shapes) {
                const SubAreaState* const its = all.with_camera(StringId(each.c_str()));
                said += "where " + each + " is: " + (its ? std::to_string(its - all.begin()) : "nowhere") + "\n";
            }
        } else {
            said = all.areas().empty() && all.begin() == all.end() ? "damaged\n" : "damaged, but not emptied\n";
        }
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
}

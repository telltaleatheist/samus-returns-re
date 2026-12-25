// Entering our sub-areas and turning their parts on and off, as tests/world/sub_area_parts.py asks: a file, then a text with a command to a line, each
// with its length. What the level is asked to do is only said here. The answer is a length and a text.
#include <algorithm>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

#include "game/script/script_host.h"
#include "game/world/sub_areas.h"

using namespace msr;
using namespace msr::game;

namespace {

std::string said;
int asked = 0;
bool plays_file = false, files_change = false;
float change = 1;

void say(std::initializer_list<const char*> words) {
    const char* between = "";
    for (const char* word : words) said += std::string(between) + word, between = "|";
    said += "\n";
}

// Every third time it isn't done yet.
bool turned(const char* what, const StringId& name, bool on, const StringId* staying) {
    say({what, name.c_str(), on ? "1" : "0", staying ? "but" : "all", staying ? staying->c_str() : ""});
    return ++asked % 3 != 1;
}

void show(const SubAreaState& s) {
    say({"state", s.m_actors.c_str(), s.m_scenery.c_str(), s.m_blocks.c_str(), s.m_area_lights.c_str(), s.m_lights.c_str(), s.m_area_actors.c_str(),
         s.m_setup_actors.c_str(), std::to_string(s.m_kept).c_str(), std::to_string(s.m_is_on).c_str()});
}

void run(SubAreas& all, std::istream& lines) {
    std::string what;
    uint32_t which, a, b, c;
    while (lines >> what >> which >> a >> b >> c) {
        SubAreaState& state = all.begin()[which];
        const SubAreaState* const other = &all.begin()[(which + 1) % (all.end() - all.begin())];
        if (what == "enter") plays_file = b & 1, files_change = b & 2, all.enter(state, a);
        if (what == "step") change = float(a) / 4, all.step();
        if (what == "unseen") all.leave_before();
        if (what == "turn") said += std::to_string(state.turn(static_cast<SubAreaPart>(a), b, c & 1, c & 2 ? other : nullptr)) + "\n";
        if (what == "all") state.turn_all(a, b, c & 1, c & 2 ? other : nullptr);
        const SubAreaState* const first = std::ranges::find(all, state.m_area->m_name, [](const SubAreaState& s) { return s.m_area->m_name; });
        if (what == "hold" && (b || first == all.now())) all.keep(state.m_area->m_name, a, b);
        if (what == "keep") state.m_kept = a;
        if (what == "follow" || what == "camera") {
            std::vector<StringId> shapes;
            for (const SubAreaSetup& setup : state.m_area->m_setups) shapes.insert(shapes.end(), setup.m_cameras.begin(), setup.m_cameras.end());
            const StringId shape = a < shapes.size() ? shapes[a] : StringId("no such shape");
            plays_file = false, files_change = b & 2;
            if (what == "follow") say({"goes on", all.follow_camera(shape) ? "1" : "0"});
            else if (b & 1) all.hold_camera(shape);
            else all.let_camera_go();
            say({"camera", all.m_camera_is_held ? "1" : "0", all.m_camera_held_in.c_str(), all.now()->m_area->m_name.c_str()});
        }
        if (what == "blank")
            for (SubAreaSetup& setup : state.m_area->m_setups) setup.m_area_lights = setup.m_lights = setup.m_area_actors = setup.m_setup_actors = StringId();
        if (what == "lost") {
            state.m_setup = StringId("nowhere");
            for (SubAreaSetup& setup : state.m_area->m_setups) setup.m_name = StringId("Gone");
        }
        for (const SubAreaState& each : all) show(each);
        say({"crossing", std::to_string(static_cast<uint32_t>(all.crossing())).c_str()});
    }
}

bool part(std::vector<uint8_t>& bytes) {
    uint32_t size;
    if (std::fread(&size, 4, 1, stdin) != 1) return false;
    bytes.resize(size);
    return std::fread(bytes.data(), 1, size, stdin) == size;
}

}  // namespace

namespace msr::game {
void use_camera_shape(const StringId&) {}
void settle_camera_shapes() {}
void enter_surroundings(const SubAreaState& state, bool at_once) {
    const SubAreaSetup* const setup = state.setup();
    say({"surroundings", setup ? setup->m_look.c_str() : "", setup ? setup->m_sound.c_str() : "", state.m_area->m_name.c_str(), state.m_setup.c_str(), at_once ? "1" : "0"});
}
bool camera_plays_file() { return plays_file; }
bool plan_sub_area_files(SubAreas&, const SubAreaState& to) {
    say({"plan", to.m_area->m_name.c_str()});
    return files_change;
}
void change_sub_area_files(SubAreas& all) { say({"packs", all.now()->m_area->m_name.c_str()}); }
float slow_camera() {
    say({"slowed"});
    return change;
}
void fade_into_sub_area(const SubAreaState& from, const SubAreaState& to) { say({"fades", from.m_area->m_name.c_str(), to.m_area->m_name.c_str()}); }
void use_level_walls(const StringId& name) { say({"walls", name.c_str()}); }
bool turn_scenery_group(const StringId& name, bool on, const StringId* staying) { return turned("scenery", name, on, staying); }
bool turn_actor_group(const StringId& name, bool on, const StringId* staying) { return turned("actors", name, on, staying); }
bool turn_block_group(const StringId& name, bool on, const StringId* staying) { return turned("blocks", name, on, staying); }
void settle_level_shapes() { say({"settled"}); }
}  // namespace msr::game

namespace msr::script {
bool call(const char* name, std::initializer_list<ScriptValue> values) {
    said += name;
    for (const ScriptValue& value : values) {
        const auto* const text = std::get_if<const char*>(&value);
        const auto* const flag = std::get_if<bool>(&value);
        said += std::string("|") + (text ? *text : flag ? (*flag ? "1" : "0") : "?");
    }
    said += "\n";
    return true;
}
}  // namespace msr::script

int main() {
    std::vector<uint8_t> file, commands;
    while (part(file) && part(commands)) {
        said.clear();
        change = 1;
        SubAreas all;
        g_sub_areas = &all;
        if (!all.read(file, StringId("s0_Test"), nullptr)) return 1;
        std::istringstream lines(std::string(commands.begin(), commands.end()));
        run(all, lines);
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
}

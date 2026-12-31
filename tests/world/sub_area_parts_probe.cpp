// Entering our sub-areas and turning their parts on and off, as tests/world/sub_area_parts.py asks: a file, then a text with a command to a line, each
// with its length. What the level is asked to do is only said here. The answer is a length and a text.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "game/engine/game_steps.h"
#include "game/script/script_host.h"
#include "game/tunables/world_tunables.h"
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

std::string hex(float x) {
    char text[9];
    std::snprintf(text, sizeof text, "%08x", std::bit_cast<uint32_t>(x));
    return text;
}

// Who plays, and what a faded crossing did.
struct Samus {
    CrossingPlayer is;
    int mode = 1;
    float forced = 0;
    bool deaf = false, led = false, safe = false;
    float effects = 1, gains = 0;                      // where their volume goes, and by how much in a second; here it never gets there

    // 0: nobody plays; 1: Samus, 2: the ball, 3: without controls, 4: moving in the air.
    void is_there(int to, int x, int y, int how) {
        mode = to;
        is = {mode != 0, mode != 2, mode != 3, {float(x), float(y), 0}, {0, float(how % 3 - 1) * 1.5f, 0}, float(how / 3 % 3 - 1) * 0.75f};
    }
    void show() const {
        say({"her", hex(is.place.x).c_str(), hex(is.place.y).c_str(), hex(is.place.z).c_str(), hex(is.angles.y).c_str(), hex(0).c_str(), hex(forced).c_str(), hex(0).c_str(),
             deaf ? "1" : "0", led ? "1" : "0", safe ? "1" : "0", hex(effects).c_str(), hex(gains).c_str()});
    }
};
std::unique_ptr<Samus> her;
CrossingFade fade;
SubAreas* all_of_them = nullptr;
const StringId* aims_at = nullptr;                    // the shape that the camera finds when it starts again
StringId kept_shape, regions[2];                       // the camera's, and another where it is

// Every third time it isn't done yet.
bool group_turned(const char* what, const StringId& name, bool on, const StringId* staying) {
    say({what, name.c_str(), on ? "1" : "0", staying ? "but" : "all", staying ? staying->c_str() : ""});
    return ++asked % 3 != 1;
}

void show(const SubAreaState& s) {
    say({"state", s.m_actors.c_str(), s.m_scenery.c_str(), s.m_blocks.c_str(), s.m_area_lights.c_str(), s.m_lights.c_str(), s.m_area_actors.c_str(),
         s.m_setup_actors.c_str(), std::to_string(s.m_kept).c_str(), std::to_string(s.m_is_on).c_str()});
}

void run(SubAreas& all, std::istream& lines) {
    std::string what;
    uint32_t which;
    int a, b, c;
    while (lines >> what >> which >> a >> b >> c) {
        if (what == "player") her->is_there(int(which), a, b, c), which = 0;
        SubAreaState& state = all.begin()[which % (all.end() - all.begin())];
        std::vector<StringId> shapes;
        for (const SubAreaSetup& setup : state.m_area->m_setups) shapes.insert(shapes.end(), setup.m_cameras.begin(), setup.m_cameras.end());
        const bool has_shape = size_t(a) < shapes.size();
        if (what == "walks") {
            her->is.place.x += float(a);
            her->is.place.y += float(b);
        }
        if (what == "fade" && all.crossing() == SubAreas::Crossing::kFaded) fade = {a == 0, a < 2};
        if (what == "aims") aims_at = has_shape ? &(kept_shape = shapes[size_t(a)]) : nullptr;
        const SubAreaState* const other = &all.begin()[(which + 1) % (all.end() - all.begin())];
        const bool fades = all.crossing() == SubAreas::Crossing::kFaded;   // sub_area_parts.py says why
        if (what == "enter") plays_file = !fades && b & 1, files_change = fades || b & 2, all.enter(state, a);
        if (what == "step") {
            change = float(a) / 4;
            CTunableSubAreaManager::s_tunable.max_lights_fade_in_time = a ? 0.3f : 0, CTunableSubAreaManager::s_tunable.max_lights_fade_out_time = a ? 0.15f : 0;
            for (int i = 0; i < b; ++i) all.step(std::bit_cast<float>(0x3D088889));
        }
        const bool is_first = std::ranges::find(all, state.m_area->m_name, [](const SubAreaState& s) { return s.m_area->m_name; }) == &state;
        // A setup of its own, by number; into it again or not; which shapes the camera is in.
        if (what == "setup" && is_first && std::ranges::any_of(state.m_area->m_setups, [&](const SubAreaSetup& s) { return s.m_name == state.m_setup; })) {
            const auto& setups = state.m_area->m_setups;
            for (int i = 0; i < 2; ++i) regions[i] = StringId(size_t(c / (i ? 8 : 1) % 8) < shapes.size() ? shapes[size_t(c / (i ? 8 : 1) % 8)].c_str() : "");
            plays_file = false, files_change = fades || b & 4;
            all.change_setup(state.m_area->m_name, setups.begin()[uint32_t(a) % setups.size()].m_name, b & 1, b & 2);
        }
        if (what == "prefers") all.prefer(static_cast<SubAreas::Crossing>(a));
        if (what == "area" && is_first) all.turn_area(state.m_area->m_name, a, b);
        if (what == "unseen") all.leave_before();
        if (what == "turn") said += std::to_string(state.turn(static_cast<SubAreaPart>(a), b, c & 1, c & 2 ? other : nullptr)) + "\n";
        if (what == "all") state.turn_all(a, b, c & 1, c & 2 ? other : nullptr);
        const SubAreaState* const first = std::ranges::find(all, state.m_area->m_name, [](const SubAreaState& s) { return s.m_area->m_name; });
        if (what == "hold" && (b || first == all.now())) all.keep(state.m_area->m_name, a, b);
        if (what == "keep") state.m_kept = a;
        if (what == "follow" || what == "camera") {
            const StringId shape = has_shape ? shapes[size_t(a)] : StringId("no such shape");
            plays_file = false, files_change = b & 2 || (fades && what == "camera");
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
        her->show();
        if (all.crossing() == SubAreas::Crossing::kFaded) {
            const SubAreas::Walk& walk = all.walk();
            say({"walk", hex(walk.from.x).c_str(), hex(walk.from.y).c_str(), hex(walk.from.z).c_str(), hex(walk.farthest.x).c_str(), hex(walk.farthest.y).c_str(),
                 hex(walk.farthest.z).c_str(), hex(std::bit_cast<float>(walk.steps_left)).c_str()});
        }
    }
}

// Ours alone: a smooth crossing back begun in the middle of a faded one, and the level's end there. She has her controls again, and the picture comes back.
bool cut_short(SubAreas& all) {
    const std::string kept = said;
    const int asked_before = asked;
    const auto free = [] { return !her->deaf && !her->led && her->effects == 1; };
    her->is_there(1, 50, 50, 0);
    aims_at = nullptr, plays_file = false, fade = {};
    SubAreaState &one = all.begin()[0], *other = nullptr;
    for (SubAreaState& each : all) if (each.m_area->m_name != one.m_area->m_name) other = &each;
    if (!other) return true;
    all.drop_crossing(), all.prefer(SubAreas::Crossing::kNone);
    files_change = false, all.enter(one, true), all.drop_crossing();
    files_change = true, all.enter(*other, false);
    if (all.crossing() != SubAreas::Crossing::kFaded || free()) return false;
    said.clear();
    files_change = false, all.enter(one, false);
    if (all.crossing() != SubAreas::Crossing::kSmooth || !free() || said.find("camera part|1") == std::string::npos || said.find("fades in") == std::string::npos) return false;
    fade = {}, files_change = true, all.enter(*other, false);
    if (free()) return false;
    all.drop_crossing();
    said = kept, asked = asked_before;
    return free() && all.crossing() == SubAreas::Crossing::kNone;
}

bool part(std::vector<uint8_t>& bytes) {
    uint32_t size;
    if (std::fread(&size, 4, 1, stdin) != 1) return false;
    bytes.resize(size);
    return std::fread(bytes.data(), 1, size, stdin) == size;
}

}  // namespace

namespace msr::game {
void use_camera_shape(const StringId& name) { say({"camera shape", name.c_str(), "1"}); }
void stop_camera_shape(const StringId& name) { say({"camera shape", name.c_str(), "0"}); }
void settle_camera_shapes() { say({"camera shapes settled"}); }
void keep_setup(const StringId& key, const StringId& setup) { say({"keeps", key.c_str(), setup.c_str()}); }
StringId camera_region() { return regions[0]; }
StringId other_camera_region() { return regions[1]; }
void enter_surroundings(const SubAreaState& state, bool at_once, bool again) {
    if (again) say({"again"});
    const SubAreaSetup* const setup = state.setup();
    say({"surroundings", setup ? setup->m_look.c_str() : "", setup ? setup->m_sound.c_str() : "", state.m_area->m_name.c_str(), state.m_setup.c_str(), at_once ? "1" : "0"});
}
void end_music_before(const StringId& area, const StringId& setup) { say({"music of the one before ends", area.c_str(), setup.c_str()}); }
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
CrossingPlayer crossing_player() { return her->mode ? her->is : CrossingPlayer{}; }
void put_crossing_player(const Vector3& to) { her->is.place = to; }
void face_crossing_player(const Vector3& angles) { her->is.angles = angles; }
void deafen_crossing_player(bool deaf) { if (her->mode && her->mode != 3) her->deaf = deaf; }
void guard_crossing_player(bool guarded) { if (her->mode) her->safe = guarded; }
void set_sound_volume(SoundGroup group, float volume, float seconds) {
    if (group == kSoundGroup0) her->effects = volume, her->gains = (volume - 1) / seconds;
}
void lead_crossing_player(float stick_x) { her->led = true, her->forced = stick_x; }
void free_crossing_player() { if (her->mode) her->led = false, her->forced = 0; }
void relax_crossing_player() { if (her->mode != 4) say({"steps", "3d088889"}); }
Vector3 stop_crossing_camera() {
    say({"camera part", "0", hex(0).c_str(), hex(0).c_str(), "7f7fffff"});
    return {0, 0, 0};
}
void start_crossing_camera() {
    say({"camera part", "1", hex(0).c_str(), hex(1).c_str(), hex(-1).c_str()});
    if (aims_at) all_of_them->follow_camera(*aims_at);
}
CrossingFade crossing_fade() { return fade; }
void fade_crossing_out() { say({"fades out"}), fade = {true, true}; }
void fade_crossing_in() { say({"fades in"}); }
void use_level_walls(const StringId& name) { say({"walls", name.c_str()}); }
bool turn_scenery_group(const StringId& name, bool on, const StringId* staying) { return group_turned("scenery", name, on, staying); }
void add_differing_lights(const StringId& first, const StringId& second, bool of_second, std::vector<uint32_t>& names) {
    say({"lights", first.c_str(), second.c_str(), of_second ? "1" : "0"});
    names.push_back((of_second ? second : first).hash());
}
void set_light_strength(uint32_t name, float strength) { say({"light", hex(std::bit_cast<float>(name)).c_str(), hex(strength).c_str()}); }
bool turn_actor_group(const StringId& name, bool on, const StringId* staying) { return group_turned("actors", name, on, staying); }
bool turn_block_group(const StringId& name, bool on, const StringId* staying) { return group_turned("blocks", name, on, staying); }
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
        CTunableSubAreaManager::s_tunable.max_lights_fade_in_time = 0.3f, CTunableSubAreaManager::s_tunable.max_lights_fade_out_time = 0.15f;
        SubAreas all;
        g_sub_areas = all_of_them = &all;
        her = std::make_unique<Samus>();
        her->is_there(1, 100, 100, 0);
        fade = {}, aims_at = nullptr;
        if (!all.read(file, StringId("s0_Test"), nullptr)) return 1;
        std::istringstream lines(std::string(commands.begin(), commands.end()));
        run(all, lines);
        if (!cut_short(all)) return 2;
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
}

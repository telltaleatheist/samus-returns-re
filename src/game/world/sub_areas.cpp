#include "game/world/sub_areas.h"

#include <string>

#include "game/base/small_letters.h"
#include "game/base/string.h"
#include "game/data/file_reader.h"
#include "game/engine/blackboard.h"

namespace msr::game {

SubAreas* g_sub_areas = nullptr;

namespace {

constexpr size_t kHead = 8;   // what the file is, and its version: nothing looks at them

// @ 0x00708168
const StringId& default_setup() {
    static const StringId name("Default");
    return name;
}
// @ 0x0070816C: the music of a sub-area without its own, and the kind of music that counts here
const StringId& default_music() {
    static const StringId name("default");
    return name;
}

StringId id(const std::string& text) { return StringId(text.c_str()); }

// 0x00146C24, 0x0015DF20
StringId pack_of(const StringId& scenario, const StringId& area, const StringId& setup) {
    return id(in_small_letters(std::string("SubArea_") + scenario.c_str() + "_" + area.c_str() + "_" + setup.c_str()));
}

void take(data::FileReader& file, StringId& name) { name = StringId(file.text()); }

void take(data::FileReader& file, List<StringId>& names) {
    const uint32_t count = file.take<uint32_t>();
    for (uint32_t i = 0; i < count && file.good(); ++i) names.append(StringId(file.text()));
}

void take(data::FileReader& file, SubAreaSetup& setup) {
    take(file, setup.m_look), take(file, setup.m_sound), take(file, setup.m_scenery), take(file, setup.m_actors), take(file, setup.m_blocks);
    take(file, setup.m_cameras), take(file, setup.m_actor_files), take(file, setup.m_cutscenes);
    take(file, setup.m_walls);
    setup.m_cameras_wait = file.flag();
}

void fill_from(const SubAreaSetup& from, SubAreaSetup& setup) {
    // The names that begin with lg_, ssg_ and subarea_ are never empty.
    for (StringId SubAreaSetup::*name : {&SubAreaSetup::m_look, &SubAreaSetup::m_sound, &SubAreaSetup::m_scenery, &SubAreaSetup::m_actors, &SubAreaSetup::m_blocks,
                                        &SubAreaSetup::m_walls})
        if ((setup.*name).empty()) setup.*name = from.*name;
    for (List<StringId> SubAreaSetup::*names : {&SubAreaSetup::m_actor_files, &SubAreaSetup::m_cutscenes, &SubAreaSetup::m_cameras})
        if ((setup.*names).empty()) setup.*names = from.*names;
}

}  // namespace

void SubArea::set_name(const StringId& name, const StringId& scenario) {
    const std::string text = name.c_str();
    m_name = name;
    m_actors = id("eg_SubArea_" + text);
    m_scenery = id("sg_SubArea_" + text);
    m_blocks = id("bg_SubArea_" + text);
    m_setup_key = id(text + "_CurrentSetupId");
    m_pack = pack_of(scenario, name, default_setup());
    m_area_lights = id("lg_" + text);
    m_area_actors = id("ssg_" + text);
}

SubAreaSetup* SubArea::find(const StringId& setup) {
    for (SubAreaSetup& each : m_setups)
        if (each.m_name == setup) return &each;
    return nullptr;
}

const SubAreaSetup* SubAreaState::setup() const {
    if (!m_area) return nullptr;
    const SubAreaSetup* const its = m_area->find(m_setup);
    return its ? its : m_area->find(default_setup());
}

SubAreaState* SubAreas::with_camera(const StringId& shape) {
    for (SubAreaState& state : m_states) {
        const SubAreaSetup* const its = state.setup();
        if (!its || its->m_cameras_wait) continue;
        for (const StringId& each : its->m_cameras)
            if (each == shape) return &state;
    }
    return nullptr;
}

StringId group_of_part(const SubArea& area, const SubAreaSetup* setup, SubAreaPart part) {
    struct Names {
        StringId SubAreaSetup::*of_setup;
        StringId SubArea::*of_area;              // null for those that nothing sets
    };
    static constexpr Names kNames[kSubAreaPartCount] = {
        {}, {&SubAreaSetup::m_area_lights, &SubArea::m_area_lights}, {&SubAreaSetup::m_lights, nullptr}, {&SubAreaSetup::m_area_actors, &SubArea::m_area_actors},
        {&SubAreaSetup::m_setup_actors, nullptr}, {&SubAreaSetup::m_scenery, &SubArea::m_scenery}, {&SubAreaSetup::m_actors, &SubArea::m_actors},
        {&SubAreaSetup::m_blocks, &SubArea::m_blocks}};
    const Names& names = kNames[part];
    if (!setup || !names.of_setup) return StringId();
    const StringId& its = setup->*names.of_setup;
    return its.empty() && names.of_area ? area.*names.of_area : its;
}

bool SubAreas::read(data::Bytes bytes, const StringId& scenario, const List<MusicOfKind>* music) {
    m_now = m_before = nullptr;                                   // the end of 0x001619AC
    m_crossing = Crossing::kNone;
    m_turning = {}, m_camera_change = 0;                          // FIX (A): the original keeps these, with what it turns of a sub-area that is gone
    m_areas.clear();
    m_states.clear();
    data::FileReader file(bytes);
    file.skip(kHead);
    // FIX (A): each sub-area has bytes of its own; the original makes room for any number.
    const uint32_t count = file.take<uint32_t>();
    if (count > bytes.size()) file.spoil();
    if (file.good()) m_areas.resize(count);                       // at once: the states point to them
    for (SubArea& area : m_areas) {
        area.set_name(StringId(file.text()), scenario);
        const std::string area_text = area.m_name.c_str();
        const uint32_t setups = file.take<uint32_t>();
        for (uint32_t i = 0; i < setups && file.good(); ++i) {
            area.m_setups.resize(i + 1);
            SubAreaSetup& setup = area.m_setups[i];
            take(file, setup.m_name);
            const std::string both = area_text + "_" + setup.m_name.c_str();
            take(file, setup);
            setup.m_pack = pack_of(scenario, area.m_name, setup.m_name);
            setup.m_area_lights = id("lg_" + area_text);
            setup.m_lights = id("lg_" + both);
            setup.m_area_actors = id("ssg_" + area_text);
            setup.m_setup_actors = id("ssg_" + both);
        }
        const SubAreaSetup* standard = nullptr;                   // the last one of that name
        for (const SubAreaSetup& setup : area.m_setups)
            if (setup.m_name == default_setup()) standard = &setup;
        if (standard)
            for (SubAreaSetup& setup : area.m_setups)
                if (&setup != standard) fill_from(*standard, setup);
        SubAreaState state;
        state.m_area = &area, state.m_setup = default_setup();
        m_states.append(state);
    }
    if (!file.good()) {                                           // FIX (A): the original goes on with what the memory held
        m_states.clear();
        m_areas.clear();
        return false;
    }
    if (music) add_setups_of(*music);
    return true;
}

void SubAreas::add_setups_of(const List<MusicOfKind>& music) {
    const MusicOfKind* kind = music.begin();
    while (kind != music.end() && !(kind->m_kind == default_music())) ++kind;
    if (kind == music.end()) return;
    for (const MusicOfSetup& setup : kind->m_setups) {
        if (setup.m_setup == default_setup()) continue;
        for (const MusicOfArea& its : setup.m_areas) {
            if (its.m_area == default_music()) continue;
            SubArea* area = m_areas.begin();
            while (area != m_areas.end() && !(area->m_name == its.m_area)) ++area;
            if (area == m_areas.end() || area->find(setup.m_setup) || !area->find(default_setup())) continue;
            area->m_setups.resize(area->m_setups.size() + 1);
            SubAreaSetup& added = area->m_setups[area->m_setups.size() - 1];
            added = *area->find(default_setup());                 // its pack's name too, which ends in "default"
            added.m_name = setup.m_setup;
        }
    }
}

void SubAreas::start(Blackboard& board, uint32_t section) {
    for (SubAreaState& state : m_states) {
        String kept("Default");
        state.m_setup = board.get(section, state.m_area->m_setup_key, &kept) ? StringId(kept.c_str()) : default_setup();
    }
    for (const SubAreaState& state : m_states) {
        const SubAreaSetup* const setup = state.setup();
        if (!setup || setup->m_cameras_wait) continue;            // FIX (A): the original reads through null without a default setup
        for (const StringId& camera : setup->m_cameras) use_camera_shape(camera);
        settle_camera_shapes();
    }
}

}  // namespace msr::game

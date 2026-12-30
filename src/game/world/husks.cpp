#include "game/world/husks.h"

#include <algorithm>
#include <cstring>

#include "game/engine/blackboard.h"
#include "game/script/arguments.h"

namespace msr::game {

std::deque<Husk> g_husks;
Husk* g_husk_in_use = nullptr;
bool g_husk_is_shown = false, g_husk_is_chosen = false;

namespace {

// Leaves the text alone when the property isn't there, is no text or is empty.
void take(const script::Properties& fields, const char* name, String* text) {
    const StringId id(name);
    for (const auto& [known, held] : fields.values)
        if (known == id) {
            if (const auto* given = std::get_if<std::string>(&held); given && !given->empty())
                text->set(given->c_str());
            return;
        }
}

const StringId kGame("GAME"), kCurrentHusk("CurrentHusk");

// Whether both are the same level, or parts of one area. @ 0x0033523C
bool are_near(const char* one, const char* other) {
    static constexpr const char* kAreas[][3] = {{"s020_area2", "s025_area2b", "s028_area2c"}, {"s030_area3", "s033_area3b", "s036_area3c"}, {"s040_area4", "s050_area5"},
                                                {"s060_area6", "s065_area6b", "s067_area6c"}};
    if (!std::strcmp(one, other)) return true;
    for (const auto& area : kAreas) {
        const auto has = [&](const char* map) { return std::any_of(std::begin(area), std::end(area), [&](const char* part) { return part && !std::strcmp(part, map); }); };
        if (has(one) && has(other)) return true;
    }
    return false;
}

}  // namespace

// FIX (A): the original has room for 38 and writes past them.
void add_husk(const script::Properties& fields) {
    Husk& husk = g_husks.emplace_back();
    take(fields, "sMap", &husk.map);
    take(fields, "sSG", &husk.place);
    take(fields, "sHusk", &husk.name);
}

void clear_husk_flags() {
    for (Husk& husk : g_husks) husk.m3C = false;
    if (g_husk_in_use) light_husk(*g_husk_in_use, false, true);
    g_husk_in_use = nullptr;
    husk_was_shown();
}

bool choose_husk(const char* here) {
    if (g_husk_is_chosen) return true;
    const auto its = std::find_if(g_husks.begin(), g_husks.end(), [here](const Husk& husk) { return are_near(husk.map.c_str(), here) && !husk.m3C; });
    if (its == g_husks.end()) return false;
    g_husk_in_use = &*its;
    return g_husk_is_chosen = true;
}

const Husk* light_chosen_husk(Blackboard& now) {
    if (g_husk_is_shown || !g_husk_in_use) return nullptr;
    g_husk_is_shown = true;
    now.set(kGame.hash(), kCurrentHusk, String(g_husk_in_use->name.c_str()));
    light_husk(*g_husk_in_use, true, true);
    return g_husk_in_use;
}

void husk_was_shown() { g_husk_is_shown = g_husk_is_chosen = false; }

void take_husks_back(Blackboard& from) {
    clear_husk_flags();
    String in_use("");
    from.get(kGame.hash(), kCurrentHusk, &in_use);
    for (Husk& husk : g_husks) {
        from.get(kGame.hash(), StringId(husk.name.c_str()), &husk.m3C);
        if (!*in_use.c_str() || !(husk.name == in_use.c_str())) continue;
        g_husk_in_use = &husk;
        light_husk(husk, true, true);
    }
}

void keep_husks(Blackboard& to) {
    for (const Husk& husk : g_husks)
        if (husk.m3C) to.set(kGame.hash(), StringId(husk.name.c_str()), true);
    to.set(kGame.hash(), kCurrentHusk, String(g_husk_in_use ? g_husk_in_use->name.c_str() : ""));
}

bool meet_metroid_of_husk(Blackboard& now, const char* map, const char* place) {
    if (!*place) return false;
    const auto its = std::find_if(g_husks.begin(), g_husks.end(), [&](const Husk& husk) { return husk.place == place && are_near(husk.map.c_str(), map); });
    if (its == g_husks.end() || its->m3C) return false;
    its->m3C = true;
    if (g_husk_in_use != &*its) return false;
    light_husk(*its, false, true);
    g_husk_in_use = nullptr;
    now.set(kGame.hash(), kCurrentHusk, String(""));
    return true;
}

}  // namespace msr::game

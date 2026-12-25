#include "game/world/husks.h"

#include "game/script/arguments.h"

namespace msr::game {

std::vector<Husk> g_husks;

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
}

}  // namespace msr::game

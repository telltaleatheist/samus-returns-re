// What stands around test_kept_things.py's cases: a level's blocks and covers, and the husks with their entities. In a file of its own, as the test's glue would have
// to lay out every class of these headers.
#define private public
#include "game/world/blocks.h"
#undef private
#include <cstdio>
#include <cstring>
#include <new>

#include "game/collision/space.h"
#include "game/world/husks.h"
#include "game/world/sub_areas.h"

void told(const char* what);                              // the glue's
uint32_t said_of(const char* what);
void without_counting(void (*does)());

namespace msr::game {
namespace {

alignas(16) char blocks_room[sizeof(Blocks)], blocks_of[40][sizeof(Block)], space_room[16];

void tell(const char* form, auto... values) {
    char text[200];
    std::snprintf(text, sizeof text, form, values...);
    told(text);
}
void copy_text(String& to, const char* form, uint32_t which) {
    char text[40];
    std::snprintf(text, sizeof text, form, which);
    to.set(text);
}

}  // namespace

Blocks* g_level_blocks;

static Blocks& blocks_of_case() {
    auto* const its = new (blocks_room) Blocks(reinterpret_cast<Space&>(space_room));
    for (uint32_t i = 0, count = said_of("blocks"); i < count; ++i) {
        auto* const block = new (blocks_of[i]) Block;
        block->m_state = BlockState(said_of("state"));
        its->m_for_good.push_back(block);
    }
    for (uint32_t i = 0, count = said_of("covers"); i < count; ++i) {
        char name[20];
        std::snprintf(name, sizeof name, "sg_%u", i);
        its->m_covers.push_back({StringId(name), said_of("gone") != 0});
    }
    return *its;
}
static void tell_covers() {
    const Blocks& its = reinterpret_cast<Blocks&>(blocks_room);
    uint32_t there = 0xFFFFFFFF;
    for (uint32_t i = 0; i < its.m_covers.size() && i < 32; ++i) there &= ~(uint32_t(its.m_covers[i].is_gone) << i);
    tell("covers %08X", there);
}
static void put_away(Blocks& its) {                      // what is still there counts as lost
    std::vector<Block*>().swap(its.m_for_good);
    std::vector<Blocks::Cover>().swap(its.m_covers);
}
void take_back_of_case(Blackboard& from, uint32_t section) {
    Blocks& its = blocks_of_case();
    its.take_back(from, section);
    tell_covers();
    put_away(its);
}
void keep_of_case(Blackboard& to, uint32_t section) {
    Blocks& its = blocks_of_case();
    its.keep(to, section);
    put_away(its);
}
void Blocks::set_state(Block& block, BlockState state, bool quiet) { tell("block %d %d %d", int((reinterpret_cast<char*>(&block) - blocks_of[0]) / sizeof(Block)), int(state), quiet); }
bool turn_scenery_group(const StringId& name, bool on, const StringId*) {
    tell("scenery %s %d", name.c_str(), on);
    return said_of("scenery") != 2;
}

void husks_of_case(const char* const* maps) {
    g_husks.clear();
    for (uint32_t i = 0, count = said_of("husks"); i < count; ++i) {
        Husk& husk = g_husks.emplace_back();
        husk.map.set(maps[said_of("map")]);
        copy_text(husk.place, "SG_%u", said_of("place"));
        copy_text(husk.name, "Husk_%u", i);
        husk.m3C = said_of("met") != 0;
    }
    const uint32_t in_use = said_of("in use");
    g_husk_in_use = in_use ? &g_husks[in_use - 1] : nullptr;
    g_husk_is_shown = said_of("shown") != 0, g_husk_is_chosen = said_of("chosen") != 0;
}
void tell_husks() {
    for (const Husk& husk : g_husks) tell("husk %d", husk.m3C);
    tell("in use %s", g_husk_in_use ? g_husk_in_use->name.c_str() : "");
    tell("shown %d chosen %d", g_husk_is_shown, g_husk_is_chosen);
    without_counting([] { std::deque<Husk>().swap(g_husks); });   // in GCC's library an empty one has memory too
}
void light_husk(const Husk& husk, bool on, bool restarts) { tell("light %s %d %d", husk.name.c_str(), on, restarts); }

}  // namespace msr::game

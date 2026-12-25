// Our blocks as tests/world/blocks.py asks: a level's sub-areas, its blocks and a text with a command to a line, each with its length. What the blocks do to
// the scenery and to what is seen of them is only said here. The answer is a length and a text.
#include <bit>
#include <cstdio>
#include <cstring>
#include <deque>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/space.h"
#include "game/graphics/item_pools.h"
#include "game/world/blocks.h"
#include "game/world/sub_areas.h"

using namespace msr;
using namespace msr::game;

namespace {

std::string said;
int asked = 0;
float now = 0;
bool may = true;
std::deque<PoolItem> items;   // each that was ever shown

void add(const char* form, auto... values) {
    char text[200];
    std::snprintf(text, sizeof text, form, values...);
    said += text;
}
void words(const void* from, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t*>(from) + 4 * i, 4);
        add(" %08x", word);
    }
}
uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }

void show(const Blocks& all) {
    for (const auto& one : all.m_groups) {
        const BlockGroup& group = *one;
        const Collider& collider = group.m_collider;
        const auto& walls = static_cast<const PolygonsShape&>(*collider.m_shape);
        add("group %u on %d there %d at", group.m_id, group.m_on, collider.m_space != nullptr);
        words(&group.m_origin, 3);
        add(" size %u %u collider %04x %d %d %d old %d %d\n", group.m_columns, group.m_rows, collider.m_layers, collider.m8A, collider.m_in_tree, collider.m_bounds_grow,
            collider.m_bounds_are_old, walls.m_bounds_are_old);
        for (const Block& block : group.m_blocks) {
            add("block %d %u %u state %d", int(block.m_kind), block.m_column, block.m_row, int(block.m_state));
            words(&block.m_back_in, 5);
            add(" cover %08x %08x at", block.m_cover.hash(), block.m_shared_cover.hash());
            words(&block.m_at, 2);
            add(" %d", block.m39);
            if (const PoolItem* const item = block.m_item) {
                said += " seen";
                words(&item->m_place, 16);
                words(&item->m_bounds.m_radius, 12);
                add(" %d", item->m_bounds.m_has_none);
            }
            said += "\n";
        }
        for (const Polygon& polygon : walls.m_polygons) {
            add("wall %08x %d %d", bits(polygon.m18), polygon.m_closed, polygon.m_bounds_are_old);
            for (const Polygon::Corner& corner : polygon.m_corners) add(" %08x,%08x,%u", bits(corner.at.x), bits(corner.at.y), corner.m_surface);
            said += "\n";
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
void use_camera_shape(const StringId&) {}
void settle_camera_shapes() {}

// Every third time it isn't done yet.
bool turn_scenery_group(const StringId& name, bool on, const StringId*) {
    add("scenery %08x %d 0\n", name.hash(), on);
    return asked++ % 3 != 1;
}
void turn_scenery_at_once(const StringId& name, bool on) { add("scenery %08x %d 1\n", name.hash(), on); }

PoolItem* show_block(BlockKind kind, const Matrix& place) {
    if (kind == BlockKind::kScrewAttack) return nullptr;
    add("show %d", int(kind));
    words(&place, 16);
    said += "\n";
    PoolItem& item = items.emplace_back();
    item.m_index = int32_t(items.size() - 1);
    item.m_bounds.m_radius = item.m_bounds.m14[1] = item.m_bounds.m14[3] = 60.0f + float(kind);
    return &item;
}
void hide_block(PoolItem& item) { add("hide %d\n", item.m_index); }
void block_has_changed(const Block& block, BlockState from, bool quiet) {
    add("changed %u %td %d %d", block.m_group->m_id, &block - block.m_group->m_blocks.data(), int(from), int(block.m_state));
    if (block.m_state != BlockState::kCovered) add(" %d", quiet);
    said += "\n";
}
bool block_may_come_back(const Block&) { return may; }
float seconds_of_blocks() { return now; }
}  // namespace msr::game

int main() {
    crt::set_game_float_mode();
    std::vector<uint8_t> areas, file, commands;
    while (part(areas) && part(file) && part(commands)) {
        said.clear(), items.clear();
        asked = 0, may = true;
        size_t told = 0;
        SubAreas sub_areas;
        Space space(StringId("space"), false);   // it would find the bounds at once
        {
            Blocks all(space);
            if (areas.size() && !sub_areas.read(areas, StringId("s0_Test"), nullptr)) return 1;
            std::istringstream lines(std::string(commands.begin(), commands.end()));
            if (all.read(file)) {
                show(all);
                std::string line, what, name, staying;
                while (std::getline(lines, line)) {
                    std::istringstream from(line);
                    from >> what;
                    said += line + "\n";
                    if (what == "covers") {
                        all.put_covers_on();
                    } else if (what == "loose") {
                        all.gather_loose(sub_areas);
                    } else if (what == "turn" || what == "TURN") {
                        int on = 0;
                        staying.clear();
                        from >> name >> on >> staying;
                        const StringId id(name == "-" ? "" : name.c_str());
                        bool done;
                        do {
                            done = staying.empty() ? all.turn_group(id, on) : all.turn_group(id, on, StringId(staying.c_str()));
                            add("turned %d\n", done);
                        } while (!done && what == "TURN");
                    } else if (what == "state") {
                        size_t group = 0, block = 0;
                        int state = 0, quiet = 0;
                        from >> group >> block >> state >> quiet;
                        all.set_state(all.m_groups[group]->m_blocks[block], BlockState(state), quiet);
                    } else if (what == "grown") {
                        size_t group = 0, block = 0;
                        float left = 0;
                        from >> group >> block >> left;
                        all.m_groups[group]->m_blocks[block].m_grows_in = left;
                    } else if (what == "time") {
                        from >> now >> may;
                    }
                    show(all);
                }
            } else {
                said = "damaged\n";
            }
            told = said.size();   // what they give back as they go isn't compared
        }
        const uint32_t size = static_cast<uint32_t>(told);
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
}

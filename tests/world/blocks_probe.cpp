// Our blocks as tests/world/blocks.py asks: a level's sub-areas, shapes that may stand in the way, its blocks and a text with a command to a line, each with its
// length. What the blocks do to the scenery is only said here. The answer is a length and a text.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/space.h"
#include "game/engine/blackboard.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene_objects.h"
#include "game/world/blocks.h"
#include "game/world/level_shapes.h"
#include "game/world/nav_mesh.h"
#include "game/world/sub_areas.h"

using namespace msr;
using namespace msr::game;

namespace {

std::string said;
int asked = 0;
float now = 0;
DrawnModel* models[kBlockKinds];
SceneLayer* layer = nullptr;
Space* in_space = nullptr;
const Hanging* hanging = nullptr;

// One for each kind but one: a mesh with eight corners. That of another kind isn't one for the pool.
void make_models() {
    layer = new SceneLayer(true);
    for (uint32_t kind = 0; kind < kBlockKinds; ++kind) {
        if (BlockKind(kind) == BlockKind::kScrewAttack) continue;
        auto* const object = new ModelObject;
        auto* const mesh = static_cast<ObjectMesh*>(std::calloc(1, sizeof(ObjectMesh)));   // only its corners are looked at
        for (uint32_t i = 0; i < 8; ++i) mesh->m_corners[i] = {i & 1 ? float(50 + kind) : -50.0f, i & 2 ? 40.0f : -50.0f, i & 4 ? 30.0f : -float(kind)};
        object->m_nodes.resize(1);
        object->m_nodes[0].m_mesh = mesh;
        models[kind] = new DrawnModel;
        models[kind]->m_drawn = object;
        models[kind]->m_in_pool = BlockKind(kind) != BlockKind::kSuperMissile;
    }
}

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
    const LargeItemPool& pool = *g_large_items;
    add("pool %u taken", layer->m_second_items);
    for (uint32_t i = 0; i < pool.m_taken + 3; ++i) add(" %td", pool.m_free[i] - pool.m_items);
    said += " used";
    for (uint32_t i = 0; i < pool.m_used_count; ++i) add(" %td", pool.m_used[i] - pool.m_items);
    said += "\n";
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
            add(" %d gives", block.m39);
            words(&block.m_gives_in, 2);
            add(" open %d", block.m_fills->m_open);
            if (const PoolItem* const item = block.m_item) {
                add(" seen %td %u %u", item - pool.m_items, uint32_t(item->m_index), uint32_t(item->m_used_index));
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
float g_time_speed = 1.0f;
void use_camera_shape(const StringId&) {}
void settle_camera_shapes() {}

// Every third time it isn't done yet.
bool turn_scenery_group(const StringId& name, bool on, const StringId*) {
    add("scenery %08x %d 0\n", name.hash(), on);
    return asked++ % 3 != 1;
}
void turn_scenery_at_once(const StringId& name, bool on) { add("scenery %08x %d 1\n", name.hash(), on); }

PoolItem* show_block(BlockKind kind, const Matrix& place) {
    DrawnModel* const model = models[uint32_t(kind)];
    return model ? add_large_item(*layer, *model, place, true) : nullptr;
}
void hide_block(PoolItem& item) { drop_large_item(*layer, item); }
void block_group_has_turned(BlockGroup&, bool) {}
void block_has_changed(const Block& block, BlockState from, bool quiet) {
    add("changed %u %td %d %d", block.m_group->m_id, &block - block.m_group->m_blocks.data(), int(from), int(block.m_state));
    if (block.m_state != BlockState::kCovered) add(" %d", quiet);
    said += "\n";
}
bool block_may_come_back(const Block& block) { return block_has_room(block, *in_space, hanging); }
float seconds_of_blocks() { return now; }
}  // namespace msr::game

int main() {
    crt::set_game_float_mode();
    make_models();
    std::vector<uint8_t> areas, bodies, file, commands;
    while (part(areas) && part(bodies) && part(file) && part(commands)) {
        said.clear();
        delete g_large_items;
        g_large_items = new LargeItemPool;
        g_large_items->reset();
        layer->m_second_items = 0;
        asked = 0, hanging = nullptr, g_time_speed = 1.0f;
        bool there = true;
        Hanging hangs{};
        size_t told = 0;
        SubAreas sub_areas;
        LevelShapes shapes;
        if (!shapes.read_walls(bodies)) return 1;
        Space& space = shapes.m_space;
        in_space = &space;
        {
            Blocks all(space);
            if (areas.size() && !sub_areas.read(areas, StringId("s0_Test"), nullptr)) return 1;
            std::istringstream lines(std::string(commands.begin(), commands.end()));
            std::vector<std::unique_ptr<NavPolygon>> ways;
            NavMesh mesh;
            struct : NavListener {
                void polygon_changed(uint16_t number) override { add("told of %u\n", number); }
            } hears;
            mesh.listen(hears), mesh.listen(hears);      // once is enough
            if (all.read(file)) {
                for (const auto& group : all.m_groups)
                    for (Block& block : group->m_blocks) {
                        block.m_fills = ways.emplace_back(std::make_unique<NavPolygon>()).get();
                        block.m_fills->m_open = false, block.m_fills->m_mesh = &mesh, block.m_fills->m_number = static_cast<uint16_t>(ways.size());
                    }
                show(all);
                std::string line, what, name, staying;
                while (std::getline(lines, line)) {
                    std::istringstream from(line);
                    from >> what;
                    said += line + "\n";
                    if (what == "covers") {
                        Blackboard board;
                        if (uint32_t whole = 0; from >> whole) board.set_bits(1, StringId("PB_AND_SM_0"), whole);
                        all.take_back(board, 1);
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
                    } else if (what == "back") {
                        uint32_t group = 0;
                        from >> group;
                        all.put_back(group);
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
                        from >> now;
                    } else if (what == "speed") {
                        from >> g_time_speed;
                    } else if (what == "step") {
                        float delta = 0;
                        from >> delta;
                        if (there) all.step(delta);
                    } else if (what == "stand") {
                        size_t group = 0, block = 0;
                        from >> group >> block;
                        all.stand_on(all.m_groups[group]->m_blocks[block]);
                    } else if (what == "touch") {
                        size_t group = 0;
                        Vector3 at{}, toward{};
                        from >> group >> at.x >> at.y;
                        const bool goes = bool(from >> toward.x >> toward.y);
                        BlockGroup& its = *all.m_groups[group];
                        const Block* const found = its.touched(at, goes ? &toward : nullptr);
                        add("touched %td\n", found ? found - its.m_blocks.data() : -1);
                    } else if (what == "body") {
                        size_t which = 0;
                        int inside = 0;
                        float x = 0, y = 0;
                        from >> which >> inside >> x >> y;
                        Collider& body = *shapes.m_walls[which].m_collider;
                        body.m_place.rows[0][3] = x, body.m_place.rows[1][3] = y;
                        body.m_bounds_are_old = true;
                        if (inside && !body.m_space) space.add(body);
                        if (!inside && body.m_space) space.remove(body);
                    } else if (what == "sort") {
                        space.sort();
                    } else if (what == "samus") {
                        uint32_t is = 0;
                        from >> is >> hangs.at.x >> hangs.at.y;
                        there = (is & 1) && !(is & 16);
                        hangs.climbs = is & 8;
                        hanging = (is & 7) == 7 ? &hangs : nullptr;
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

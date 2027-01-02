// The map of the lower screen: where Samus is on it, where she has been, and how that is kept. How it looks: minimap_drawing.h. docs/minimap.md.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "game/minimap/map_files.h"
#include "game/world/entity.h"

namespace msr::game {

class Blackboard;

// A square of the map's grid, whether there is anything in it or not.
struct MinimapCell {
    static constexpr uint32_t k3dsSize = 8;
    enum : uint8_t { kBeenThere = 1, kScanned = 2 };
    MinimapSquare* m_square = nullptr;         // +0x00
    uint8_t m_state = 0;                       // +0x04, those bits. From 4 on it lights up after the Scan Pulse: 4 to 7, then 8 to 11, each with the same two bits below

    bool been_there() const { return m_state & kBeenThere; }
};

// A square that lights up, for a time. One square may be there more than once.
struct LitSquare {
    static constexpr uint32_t k3dsSize = 0x0C;
    MinimapCell* m_cell = nullptr;             // +0x00
    float m_seconds = -1;                      // +0x04, until it is done
    bool m_is_steady = true;                   // +0x08, something was known of it
    float m_progress = 1;                      // ours alone: how far it is, by which the original colors it at each step
};

// A map and what is known of it. The original's CMinimapScenario, vtable 0x006E5384, without what draws it.
class MinimapScenario {
 public:
    explicit MinimapScenario(MinimapData&& data);              // @ 0x001B0F20, with the grid of 0x001CA41C
    MinimapScenario(MinimapScenario&&) = default;              // the squares stay where they are

    MinimapCell* cell(int32_t column, int32_t row);            // null outside. @ 0x001F68A4
    MinimapSquare* square_at(int32_t column, int32_t row);     // null also where there is none
    // Been there or not. @ 0x00204B2C
    void set_seen(MinimapCell& cell, bool seen);
    void light(MinimapCell& cell, float seconds, bool is_steady) { m_lit.push_back({&cell, seconds, is_steady}); }   // @ 0x0020FAA0
    void visit_all();                                          // @ 0x004E6494, inline in 0x004E6C6C
    void visit_and_scan_all(bool is_shown);                    // @ 0x004E6DE4, with 0x004A355C
    // Into its section of the board, if anything has changed, and back. What isn't there, or is of another size, is as at the start of a game. @ 0x0018D56C, 0x0018D72C
    void keep(Blackboard& board);
    void take_back(Blackboard& board);

    // The signs, of the map on the screen alone. docs/minimap.md, "Signs"
    void make_pictures();                                      // @ 0x0016A954
    void update(MinimapCell& cell);                            // each shows what became of it, if she has been there or it was scanned. @ 0x001F5AEC
    void update_items(MinimapCell& cell);                      // @ 0x001CCF2C
    void open_way(MinimapSquare& square, uint8_t way);         // @ 0x001AFF74
    void open_way_between(int32_t column, int32_t row);        // from there to the right. @ 0x004E67F0
    void find_metroid(const StringId& entity);                 // @ 0x001F6750
    void see_or_update(MinimapCell& cell);
    // The one that the Metroid finder takes, of those that are left; null: none is. `size`: of a Metroid's sign. In 0x004E7034
    const MinimapSign* nearest_metroid(const Vector2& from, const Vector2& size) const;
    MinimapCell* cell_with(uint32_t kind, const StringId& entity);
    MinimapCell* cell_with_husk(const StringId& entity);       // @ 0x0018D360
    // The player's pins. docs/minimap.md, "Pins"
    int32_t count_free_pins() const;                           // @ 0x004E6794
    uint8_t pin_at(int32_t column, int32_t row) const;         // its kind; 0: none. @ 0x004E665C
    bool has_pin_at(int32_t column, int32_t row) const;        // also in the first square of all as long as one is free, for a free one says 0, 0. @ 0x004E6750
    bool can_hold_pin(int32_t column, int32_t row);            // she knows a square there, and has none in it. In 0x00489134
    void add_pin(int32_t column, int32_t row, uint8_t kind);   // nothing if none is free. @ 0x004EDE94
    void remove_pin(int32_t column, int32_t row);              // @ 0x004E5BA0
    void remove_pins();                                        // all of them. @ 0x004E5DA0
    std::pair<uint32_t, uint32_t> count_items() const;         // all, and those taken. @ 0x005CB974

    // What the Scan Pulse lights up. docs/minimap.md, "The Scan Pulse"
    void send_wave(int32_t column, int32_t row);               // the 81 squares about that one, the nearer the sooner. In 0x004E802C, 0x004E9B5C
    void step_lit(float seconds);                              // @ 0x004EDA44
    void settle_lit();                                         // each is colored as far as it is. In 0x004E9B5C
    void take_wave_back();                                     // what it lit up is as it was. @ 0x004EB870
    void keep_wave();                                          // it is known once it has lit up. In 0x004E7EA8
    void end_lights();                                         // at once, all of them. @ 0x0018DCC4

    MinimapData m_data;                                        // +0x134
    bool m_cells_changed = true;                               // +0x138
    bool m_pins_changed = true;                                // +0x139
    std::vector<MinimapCell> m_cells;                          // +0x13C, row after row
    std::vector<LitSquare> m_lit;                              // +0x154
    // The ten pins that a player can put on it: columns, rows, kinds.
    static constexpr size_t kPins = 10;
    static constexpr std::array<uint8_t, 5> kPinKinds{0x81, 0x82, 0x84, 0x88, 0x90};   // as the lower screen has them from left to right: each is another color
    std::array<uint8_t, kPins> m_pin_columns{};                // +0x1CC
    std::array<uint8_t, kPins> m_pin_rows{};                   // +0x1D6
    std::array<uint8_t, kPins> m_pin_kinds{};                  // +0x1E0, from 0x80 on: it is on the map
    uint32_t m_level = 0;                                      // +0x20C, which of its levels she is in
    float m_wave_clock = -1;                                   // +0x210, from 1 on down to -0.5; -1: none was sent

 private:
    bool step_one(LitSquare& one, float seconds);              // true: it is done. @ 0x004EF484
    void know_scanned(MinimapCell& cell);                      // one that was at 4 to 7. In 0x001B1144, 0x004EF484
    void go_on(size_t& at, float seconds);                     // steps the one there; the last takes the place of one that is done
    static bool has_sign_of(const MinimapCell& cell, const StringId& entity);
    void find_pictures();                                      // @ 0x001CBC24
    void find_picture(const MinimapSquare& square, MinimapSign& sign);
    const StringId& look_of(const MinimapSquare& square, bool is_taken) const;
    bool is_on_screen() const;
    // What a sign of each kind shows, and whether it is there.
    bool update_sphere(const MinimapCell& cell, MinimapSign& sign);
    void update_item(const MinimapCell& cell, MinimapSign& sign);
    bool update_door(const MinimapSquare& square, const MinimapSign& sign);
    bool update_shield(const MinimapCell& cell, MinimapSign& sign);
    bool update_metroid(MinimapSign& sign);
    void update_seal(MinimapSign& sign);
    void update_elevator(const MinimapCell& cell, MinimapSign& sign);
    void update_teleporter(MinimapSign& sign);
    void know_what_it_is(const MinimapSign& sign);
    void open_ways(MinimapSquare& square);

    size_t grid() const { return static_cast<size_t>(m_data.m_columns) * static_cast<size_t>(m_data.m_rows); }
};

// The original's CMinimap, vtable 0x006E6120, without what draws it. The pause menu has the one of play.
class Minimap {
 public:
    static constexpr int32_t kNowhere = -0x7FFFFFFF;

    Minimap();                                                 // @ 0x00511D68
    ~Minimap();                                                // keeps its maps first. @ 0x00506E7C
    Minimap(const Minimap&) = delete;
    Minimap& operator=(const Minimap&) = delete;

    // A level begins: its map, of those of its group, which are read when they are another's than before. `level` is the level's section in the blackboards. @ 0x00150980
    void show(const String& group, const StringId& level, const OpenFile& open);
    void put_away();                                           // a level ends. @ 0x00150F94
    // Where she is by now, and what she sees by that. `level`: the hash of the level's section. Of 0x00511B24 and 0x00506F30
    void step(float seconds, uint32_t level);
    void step_flashes(float seconds);                          // alone, while our whole map holds the game still

    void keep(Blackboard& board);                              // all of them. @ 0x0018F934
    void take_back(Blackboard& board);                         // @ 0x005106AC
    MinimapScenario* find(const StringId& level);              // the map that has it. @ 0x00506DA0
    const StringId* area() const { return m_shown ? &m_shown->m_data.m_levels.front() : nullptr; }   // the first level of the map that is shown, whose name stands for its area. Of 0x00270C3C

    // The Scan Pulse's wave: it goes along with her until it is done or broken off.
    void begin_wave();                                         // not within four squares of the map's edge. @ 0x004E802C
    void move_wave(int32_t column, int32_t row);               // she is there now. @ 0x004E9B5C
    void pause_wave();                                         // the pause menu opens: what was lit is as it will be, or as it was. @ 0x0050867C, and in 0x0049EF60, 0x0047281C, 0x004967E4
    void resume_wave();                                        // play goes on: it is sent out anew from where she is, with the clock that it had. @ 0x00492E30, 0x004EBDE8
    void leave_wave() { m_wave_is_on = false, m_kept_wave_clock = -1; }   // it stays where it is. In 0x0049E3F4
    void wave_is_done();                                       // @ 0x004E7EA8
    void end_wave(bool all_lights);                            // @ 0x004EB7FC
    void stop_wave_clock();                                    // @ 0x004ED9F0
    float pulse_alpha() const;                                 // of the square that shows how far it reaches, 9 by 9 of the map's. @ 0x00508C7C
    void step_lights(float seconds) { if (m_shown) m_shown->step_lit(seconds); }

    void lock(bool locked) { m_is_locked = locked; }           // it stays where it is. @ 0x00508660, 0x0050885C
    void follow_camera(float seconds);                         // it shows where the camera is, once it has gone there. @ 0x0051053C
    void go_back_to_her(float seconds);                        // @ 0x00510704
    void show_seal(const StringId& seal);                      // it goes to that one's square in two seconds, and stays there. @ 0x0051002C
    void show_husk(const StringId& husk);                      // the same for a husk. @ 0x0051019C
    void show_square(int32_t column, int32_t row);             // in 0x0051002C
    // Where it looks: as her mark's place, of the square in its middle. Hers, but while it shows the camera or a square. Of 0x00506F30
    Vector2 looks_at() const;
    // Where her mark is: it stays there while the map goes back to her, when m_last_column is nowhere.
    int32_t her_column() const { return m_last_column == kNowhere ? m_mark_column : m_last_column; }
    int32_t her_row() const { return m_last_row == kNowhere ? m_mark_row : m_last_row; }

    std::optional<Vector2> middle_of_her_square() const;       // in the level; none without a square. @ 0x00204BF0

    // The square of the seal that she has enough DNA for flashes, until she uses it or the map is put away. Whether that begins now. @ 0x0016B914
    bool flash_seal();
    bool flash_husk();                                         // that of the husk that shines, until its Metroid is met. @ 0x0016BD84
    void end_flash(bool of_seal);                              // once it is at its faintest, if it is of that kind. @ 0x0050FF9C
    const MinimapSign* flashing_sign() const;                  // whose place it is about, or null

    // The Metroid finder marks one Metroid at a time. The mark is kept in the game's blackboard, and flashes when its map is shown until that Metroid is beaten or flees. docs/minimap.md, "The Metroid finder"
    static bool has_mark();                                    // on whichever map
    const MinimapSign* metroid_to_mark() const;                // the nearest to her; null: none is left here
    bool mark_metroid();                                       // whether one is marked now that wasn't before. @ 0x004E7034
    void show_mark();                                          // @ 0x0016C32C
    void metroid_is_gone(const StringId& entity);              // so is its mark, once it is at its faintest. @ 0x001F58B0, 0x00204CD4

    // The legend: which signs she knows.
    static void know(const StringId& sign, bool known, bool if_it_was_seen = false, bool if_it_was_used = false);   // @ 0x001E472C
    static void use(const StringId& sign);                     // @ 0x00508B60
    static void know_doors(const MinimapCell& cell);           // @ 0x0051030C
    MinimapCell* cell_at(Vector2 place);                       // where that is in the level, or null. @ 0x001CEE98
    void find_poison(const StringId* drained);                 // in which squares the pool's poison is; `drained`: it goes down just now. @ 0x0016BF5C
    // That pool goes down: its squares lose their color row by row from the top, and another's that takes its place fills up from below. docs/minimap.md, "A pool that goes down"
    void pool_begins_to_drain(const StringId& pool);
    void pool_drains(float left, float lasts);                 // each step, in seconds: a row is next, or not yet. @ 0x00509054
    void pool_is_drained();                                    // at once for what is left. In 0x00509054
    bool is_poisoned(const MinimapSquare& square) const;       // as it looks: not yet otherwise in a row whose turn hasn't come
    // What happens in play.
    void door_opens(const Vector3& middle, bool for_charge, bool stays_open);
    void cover_breaks(const Vector3& place, float hit_at, bool both_sides);
    void item_is_taken(const Vector3& place);
    void item_is_uncovered(const Vector3& place);
    void way_is_open(const Vector2& place);
    void seal_has_changed();
    void station_has_changed(const StringId& name);   // a Teleport Station is switched on. In 0x003FACBC

    String m_group{""};                                        // +0x134
    Vector2 m_middle{0, 0};                                    // +0x190, where it looks while it isn't at her
    Vector2 m_goes_to{0, 0};                                   // +0x198, and where to, or as it goes back where from
    int32_t m_mark_column = kNowhere;                          // ours alone: where her mark was as the map began to go back
    int32_t m_mark_row = kNowhere;                             // ours alone: the same, its row
    float m_flashes_for = -1;                                  // +0x208, in seconds; below 0: nothing does
    const MinimapSquare* m_flashing = nullptr;                 // ours alone: in which square. The original keeps the place of the sign there, +0x20C
    bool m_flash_ends = false;                                 // +0x214
    bool m_flash_is_seal = false;                              // +0x215, or a husk's. That of the last one, too
    float m_mark_flashes_for = -1;                             // +0x21C, the same for the mark of the Metroid finder
    const MinimapSign* m_marked = nullptr;                     // ours alone: whose it is. The original keeps its place, +0x220
    const MinimapSquare* m_marked_in = nullptr;                // ours alone: the square of that sign
    bool m_mark_ends = false;                                  // +0x228
    const MinimapSquare* m_last = nullptr;                     // +0x184, where she was
    int32_t m_last_column = kNowhere;                          // +0x188
    int32_t m_last_row = kNowhere;                             // +0x18C
    std::vector<MinimapScenario> m_maps;                       // +0x1D4
    MinimapScenario* m_shown = nullptr;                        // +0x1D8
    bool m_jumps = false;                                      // +0x229, she was put somewhere: what lies between isn't seen
    bool m_follows_camera = false;                             // +0x22A
    bool m_shows_square = false;                               // +0x22B, for the HUD
    int32_t m_square_column = 0;                               // +0x22C
    int32_t m_square_row = 0;                                  // +0x230
    bool m_is_locked = false;                                  // +0x274
    EntityHandle m_instead;                                    // +0x278, whom it shows in her place for one step
    float m_moves_for = 0;                                     // +0x284, in seconds, of which two pass in one
    float m_moves_by = 0;                                      // +0x288, 1 through how long all of the way takes
    bool m_stays_there = false;                                // +0x28C, with the camera
    bool m_first_poison = false;                               // +0x2B4, squares that look 4 are poisoned
    bool m_second_poison = false;                              // +0x2B5, and those that look 8
    std::vector<std::vector<const MinimapSquare*>> m_pool_rows;   // ours alone: what changes at each step. The original has the squares of each level's pools written out
    size_t m_pool_step = 0;                                    // +0x2B8, how many of those are done
    bool m_wave_is_on = false;                                 // +0x2BC
    float m_kept_wave_clock = -1;                              // ours alone: what the original's menu keeps at its +0x25D0 while it is open
    bool m_pulse_is_hidden = false;                            // ours alone: the pause menu is open
    bool m_shows_pulse = false;                                // +0x1F4, how far the Scan Pulse reaches
    bool m_pulse_stays = false;                                // +0x1F6, there, and not about her
    int32_t m_pulse_column = 0;                                // +0x1F8, where the last wave went out from
    int32_t m_pulse_row = 0;                                   // +0x1FC
    float m_pulse_seconds = 0;                                 // +0x200

 private:
    bool can_send_wave() const;                                // not within four squares of the map's edge
    void look_around(const CEntity& player, float seconds, uint32_t level);
    void see_between(int32_t column, int32_t row);
    void see_corner(int32_t column, int32_t row);
    void see(int32_t column, int32_t row);
    bool update_if_seen(MinimapCell& cell);
};

// The pause menu's, or null. @ 0x001AE614, 0x001AE62C
extern Minimap* g_minimap;

}  // namespace msr::game

// What the signs and the hidden ways of the map show, and when that changes. docs/minimap.md, "Signs".
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/blackboard.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/minimap/minimap.h"
#include "game/minimap/minimap_drawing.h"
#include "game/world/entity_lists.h"
#include "game/world/husks.h"
#include "game/world/inventory_component.h"

namespace msr::game {

using crt::canonical;

namespace {

const StringId kLegend("Legend");
const StringId kItem("itemenabled"), kItemHeat("itemenabledheat"), kItemPoison("itemenabledpoison"), kTaken("itemdisabled"), kTakenHeat("itemdisabledheat"), kTakenPoison("itemdisabledpoison");
const StringId kSphere("itemsphere"), kEnergyCloud("spenergycloud"), kTeleporter("teleporter"), kTeleporterOff("teleporteroff"), kSeal("systemmechdna"), kSealOff("systemmechdnaoff");
const StringId kMetroid("Metroid_A"), kDeadMetroid("Metroid_B"), kOpenLeft("doorpowerleft"), kOpenRight("doorpowerright"), kClosedRight("doorclosedright");
const StringId kElevator("elevatorfull"), kLongElevator("elevatorfulllength"), kHusk("husk");

Blackboard& board() { return g_game->m_board; }

std::string_view text_of(const String& of) { return of.c_str() ? of.c_str() : ""; }
bool has(std::string_view text, std::string_view part) { return text.find(part) != text.npos; }
bool is_empty(const StringId& name) { return !*name.c_str(); }

bool kept(const StringId& section, const std::string& name) {
    bool its = false;
    board().get(section.hash(), StringId(name.c_str()), &its);
    return its;
}
bool kept(const char* section, const char* name) { return kept(StringId(section), std::string(name)); }
int32_t kept_number(const StringId& section, const StringId& name, int32_t otherwise) {
    board().get(section.hash(), name, &otherwise);
    return otherwise;
}

std::string of_entity(std::string_view entity, const char* what) { return "entity_" + std::string(entity) + what; }

// The legend has a door only as it looks from the left, and a door that has nothing on it is shown as the other half has it. @ 0x001E3D54
std::string to_right(std::string_view kind) { return std::string(kind.substr(0, kind.size() < 4 ? 0 : kind.size() - 4)) + "right"; }
std::string to_left(std::string_view kind) { return std::string(kind.substr(0, kind.size() < 5 ? 0 : kind.size() - 5)) + "left"; }
std::string in_legend(const MinimapSign& door) { return door.m_is & MinimapSign::kDoorOnRight ? std::string(text_of(door.m_kind)) : to_right(text_of(door.m_kind)); }

void show(MinimapSign& sign, const StringId& picture) {
    if (sign.m_has_picture) sign.m_shows = picture;
}

std::string name_of_secret(const MinimapSquare& square) {
    char name[32];
    std::snprintf(name, sizeof name, "secretX%dY%dID%x", square.m_column, square.m_row, square.m_walls);
    return name;
}

// Missiles, bombs and beams that a door asks for, but not where they lie.
bool asks_for_weapon(std::string_view kind) {
    return (has(kind, "missile") || has(kind, "bomb") || has(kind, "wave") || has(kind, "spazer") || has(kind, "plasma")) && !has(kind, "item") && !has(kind, "powerup");
}

// What the seal of that name asks for, or an empty text.
std::string text_in(const char* section, const char* name) {
    String its{""};
    board().get(StringId(section).hash(), StringId(name), &its);
    return std::string(text_of(its));
}

}  // namespace

// --- what is there from the start ---

// @ 0x001CBC24, less where on the screen each is. FIX (A), here and below: for a place outside the map or without a square the original reads through null.
void MinimapScenario::find_pictures() {
    const auto add = [this](int32_t column, int32_t row, const char* entity, const char* text, const char* level) {
        MinimapSquare* const its = square_at(column, row);
        if (!its) return;
        MinimapSign& sign = its->m_signs.emplace_back();
        sign.m_entity.set(entity), sign.m_text = StringId(text), sign.m_kind.set("itemsphere");
        sign.m_level = StringId(level), sign.m_is = MinimapSign::kItemSphere;
    };
    // The ball that a boss drops lies where he is beaten, so all three places of his have a sign; and one item is stolen.
    if (m_data.m_name == StringId("s020_area2|s025_area2b|s028_area2c")) {
        add(32, 22, "LE_PowerUp_SpringBallA", "ITEM_SPRING_BALL", "s020_area2");
        add(33, 22, "LE_PowerUp_SpringBallB", "ITEM_SPRING_BALL", "s020_area2");
        add(34, 22, "LE_PowerUp_SpringBallC", "ITEM_SPRING_BALL", "s020_area2");
    }
    if (m_data.m_name == StringId("s070_area7")) add(23, 26, "LE_PowerUp_PowerBomb_ItemTheft", "ITEM_FAKE_POWER_BOMB", "s070_area7");
    for (MinimapSquare& square : m_data.m_squares)
        for (MinimapSign& sign : square.m_signs) find_picture(square, sign), sign.m_placed_as = sign.m_picture;
}

void MinimapScenario::find_picture(const MinimapSquare& square, MinimapSign& sign) {
    const std::string_view kind = text_of(sign.m_kind);
    const StringId its(sign.m_kind.c_str());
    sign.m_layer = 1;
    if (kind == "elevator") {
        sign.m_layer = -1;
        sign.m_is |= MinimapSign::kElevator;
        const bool goes_up = text_of(sign.m_entity).ends_with("up");
        if (!goes_up) sign.m_is |= MinimapSign::kDoorOnRight;
        sign.m_picture = square_at(square.m_column, square.m_row + (goes_up ? 2 : -2)) ? kElevator : kLongElevator;
        return;
    }
    if (!has(kind, "door")) {
        sign.m_picture = its;
        if (kind == "itemsphere" || kind == "itemspherehspec") sign.m_is |= MinimapSign::kItemSphere;
        else if (has(kind, "item_") || its == kItem || its == kItemHeat || its == kItemPoison) sign.m_is |= MinimapSign::kItem;
        else if (its == kTeleporter) sign.m_is |= MinimapSign::kTeleporter;
        else if (its == kMetroid) sign.m_is |= MinimapSign::kMetroid;
        else if (its == kSeal) sign.m_is |= MinimapSign::kSeal;
        return;
    }
    // A plain half of a door looks as the one across from it, if that asks for a weapon. At the map's edge it has no picture.
    sign.m_layer = 0;
    const bool on_left = has(kind, "left");
    if ((on_left || has(kind, "right")) && !has(kind, "closed") && !asks_for_weapon(kind)) {
        if (const MinimapCell* const across = cell(square.m_column + (on_left ? 1 : -1), square.m_row)) {
            sign.m_picture = its;
            if (across->m_square)
                for (const MinimapSign& other : across->m_square->m_signs)
                    if (asks_for_weapon(text_of(other.m_kind))) sign.m_picture = StringId((on_left ? to_left(text_of(other.m_kind)) : to_right(text_of(other.m_kind))).c_str());
        }
    } else {
        sign.m_picture = its;
    }
    if (has(text_of(sign.m_entity), "Shield")) sign.m_is |= MinimapSign::kDoorWithShield;
    else if (has(kind, "charge")) sign.m_is |= MinimapSign::kDoorForCharge;
    sign.m_is |= kind[kind.size() - 2] == 'f' ? MinimapSign::kDoor : MinimapSign::kDoor | MinimapSign::kDoorOnRight;
}

// The map comes onto the screen. @ 0x0016A954, less all that is drawn.
void MinimapScenario::make_pictures() {
    for (MinimapSquare& square : m_data.m_squares) {
        for (MinimapSign& sign : square.m_signs) {
            sign.m_has_picture = !is_empty(sign.m_picture) && !(sign.m_picture == kHusk);
            sign.m_shows = !sign.m_has_picture ? StringId("") : sign.m_picture == kLongElevator ? kElevator : sign.m_picture;
            sign.m_is_shown = sign.m_is_dim = false;
        }
        const auto both = [&square](uint8_t bits) { return (square.m_walls & bits) == bits; };
        square.m_ways = 0;
        if (!both(0x11) && !both(0x22) && !both(0x44) && !both(0x88)) continue;
        const StringId name(name_of_secret(square).c_str());
        square.m_ways = static_cast<uint8_t>(kept_number(m_data.m_name, name, 0));
        board().set(m_data.m_name.hash(), name, int32_t{square.m_ways});
    }
    for (MinimapCell& each : m_cells) update(each);
}

// --- what each kind shows ---

// @ 0x001E34E0, 0x001E3458
const StringId& MinimapScenario::look_of(const MinimapSquare& square, bool is_taken) const {
    const uint8_t looks = square.m_looks;
    if (!(looks & 1)) {
        if (looks & 2) return is_taken ? kTakenHeat : kItemHeat;
        if ((looks & 4 && g_minimap->m_first_poison) || (looks & 8 && g_minimap->m_second_poison)) return is_taken ? kTakenPoison : kItemPoison;
    }
    return is_taken ? kTaken : kItem;
}

// An ability. False while nothing of it is to be seen. @ 0x001CD418
bool MinimapScenario::update_sphere(const MinimapCell& cell, MinimapSign& sign) {
    static const StringId kSpringBall("ITEM_SPRING_BALL"), kSpaceJump("ITEM_SPACE_JUMP"), kStolen("ITEM_FAKE_POWER_BOMB"), kPowerBombs("ITEM_WEAPON_POWER_BOMB_MAX");
    const CEntity* const player = game_entities().m_player.get();
    const auto* const items = player ? static_cast<const CInventoryComponent*>(player->way(Way::kInventory)) : nullptr;
    if (!items) return true;
    const auto lies_here = [&cell] {
        static const StringId kArea("s020_area2");
        return kept("s020_area2", "BattleFinished") && kept_number(kArea, StringId("springballiconX"), -1) == cell.m_square->m_column &&
               kept_number(kArea, StringId("springballiconY"), -1) == cell.m_square->m_row;
    };
    bool is_shown = !(sign.m_text == kSpringBall) || lies_here();
    if (std::bit_cast<int32_t>(items->amount(sign.m_text)) < std::bit_cast<int32_t>(1.0f)) {
        if (sign.m_text == kSpaceJump && !kept("s050_area5", "ChaseFinished")) is_shown = false;
        if (sign.m_text == kStolen && kept("s070_area7", "ManicMinerBotStealOrbPlayed")) is_shown = false;
        if (sign.m_text == kPowerBombs && !kept("s070_area7", "BattleFinished")) is_shown = false;
        show(sign, StringId(sign.m_kind.c_str()));
        Minimap::know(kSphere, false);
        return is_shown;
    }
    if (!(sign.m_kind == kSphere.c_str()) && kept("s000_surface", "AeionAdquired")) {
        show(sign, kEnergyCloud);
        Minimap::know(kEnergyCloud, false);
    } else {
        show(sign, look_of(*cell.m_square, true));
    }
    Minimap::know(kSphere, true);
    Minimap::know(kTaken, true);
    return is_shown;
}

// A tank. Before she has been there it is one whose kind isn't known; one that a block hides stays so until that breaks. @ 0x001CD118, with 0x001E4474
void MinimapScenario::update_item(const MinimapCell& cell, MinimapSign& sign) {
    constexpr int32_t kHidden = 5;
    const StringId its(sign.m_kind.c_str());
    if (kept(sign.m_level, of_entity(text_of(sign.m_entity), "_enabled"))) {
        show(sign, look_of(*cell.m_square, true));
        Minimap::know(its, true);
        Minimap::know(kTaken, true);
        return;
    }
    if (!cell.been_there() || (sign.m2C == kHidden && !kept(sign.m_level, std::string(text_of(sign.m_entity)) + "_unveiled"))) {
        show(sign, look_of(*cell.m_square, false));
        Minimap::know(kItem, false);
        return;
    }
    if (sign.m2C != kHidden && (sign.m_shows == kItem || sign.m_shows == kItemHeat || sign.m_shows == kItemPoison)) Minimap::know(kItem, true);
    Minimap::know(its, false);
    show(sign, its);
}

// A door is no longer shown once what its text names is kept, and takes the half across from it along. @ 0x001E3FCC
bool MinimapScenario::update_door(const MinimapSquare& square, const MinimapSign& sign) {
    const auto is_gone = [&sign] { return !is_empty(sign.m_text) && kept(sign.m_level, std::string(sign.m_text.c_str())); };
    if (!is_gone()) return true;
    if (MinimapSquare* const across = square_at(square.m_column + (sign.m_is & MinimapSign::kDoorOnRight ? -1 : 1), square.m_row))
        for (MinimapSign& other : across->m_signs)
            if (!is_empty(other.m_text) && has(text_of(other.m_kind), "door") && !has(text_of(other.m_kind), "queen")) other.m_is_shown = false;
    return false;
}

// One with a cover, or that asks for a charged shot, is a plain door once that has been shot at. @ 0x001CAA80
// Left out: what it does for a sign without a picture, as both that call it ask for one before.
bool MinimapScenario::update_shield(const MinimapCell& cell, MinimapSign& sign) {
    const MinimapSquare& square = *cell.m_square;
    const bool on_right = sign.m_is & MinimapSign::kDoorOnRight;
    std::string_view entity = text_of(sign.m_entity);
    if (sign.m_is & MinimapSign::kDoorForCharge && entity.size() >= 2) {                    // of a side of the door, "...left" or "...right"
        const size_t side = entity[entity.size() - 2] == 'f' ? 4 : 5;
        entity = entity.substr(0, entity.size() < side ? 0 : entity.size() - side);         // FIX (A): of a shorter name the original reads on
    }
    const bool is_broken = kept(sign.m_level, of_entity(entity, "_dead"));
    if (cell.been_there()) Minimap::know(StringId(in_legend(sign).c_str()), is_broken);
    if (is_broken) {
        const StringId &mine = on_right ? kOpenRight : kOpenLeft, &others = on_right ? kOpenLeft : kOpenRight;
        sign.m_picture = mine, sign.m_shows = mine;
        if (MinimapSquare* const across = square_at(square.m_column + (on_right ? -1 : 1), square.m_row))
            for (MinimapSign& other : across->m_signs)
                if (has(text_of(other.m_kind), "door") && !has(text_of(other.m_kind), "closed")) show(other, others), other.m_picture = others;
    } else if (cell.been_there()) {
        sign.m_picture = sign.m_shows = StringId(sign.m_kind.c_str());
    }
    return update_door(square, sign);
}

namespace {

// An arena's name is between the first and the last "_" of its Metroid's.
std::string arena_of(std::string_view entity) {
    const size_t first = entity.find('_'), last = entity.rfind('_');
    return "Arena_" + std::string(first == entity.npos ? entity : first == last ? entity.substr(first + 1) : entity.substr(first + 1, last - first - 1));
}

}  // namespace

// A Metroid is on the map once she has come near it. @ 0x001CB8CC
bool MinimapScenario::update_metroid(MinimapSign& sign) {
    const std::string_view entity = text_of(sign.m_entity);
    bool all_dead = false, is_there = true;
    const bool knows_arena = board().get(sign.m_level.hash(), StringId((arena_of(entity) + "_AllDead").c_str()), &all_dead);
    if (!knows_arena) board().get(sign.m_level.hash(), StringId(of_entity(entity, "_enabled").c_str()), &is_there);
    const StringId& picture = all_dead || !is_there ? kDeadMetroid : kMetroid;
    show(sign, picture);
    const bool is_shown = kept(sign.m_level, of_entity(entity, "_discovered"));
    if (is_shown && !knows_arena) Minimap::know(picture, true);
    return is_shown;
}

// The one that she has begun to feed. @ 0x001CB700
void MinimapScenario::update_seal(MinimapSign& sign) {
    const std::string now = text_in("GAME", "CurrentDNAMechID");
    const bool is_it = !now.empty() && sign.m_level == StringId(text_in("GAME", "CurrentDNAMechScenario").c_str()) && now == text_of(sign.m_entity);
    show(sign, is_it ? kSeal : kSealOff);
    Minimap::know(is_it ? kSeal : kSealOff, false);
}

// One where she has been is bright, and so is its other end. Inline at 0x001F5AEC
void MinimapScenario::update_elevator(const MinimapCell& cell, MinimapSign& sign) {
    sign.m_is_dim = !cell.been_there();
    if (sign.m_is_dim) return;
    if (MinimapSquare* const end = square_at(cell.m_square->m_column, cell.m_square->m_row + (sign.m_is & MinimapSign::kDoorOnRight ? -2 : 2)))
        for (MinimapSign& other : end->m_signs)
            if (other.m_has_picture && other.m_shows == kElevator) other.m_is_dim = false;
}

// It works once two are known: a section has its own id besides. Inline at 0x001F5AEC
void MinimapScenario::update_teleporter(MinimapSign& sign) {
    static const StringId kPlaces("teleport_locations");
    String level{""};
    const bool works = board().get(kPlaces.hash(), StringId(sign.m_entity.c_str()), &level) && board().section(kPlaces.hash()).values.entries().size() > 2;
    show(sign, works ? kTeleporter : kTeleporterOff);
    Minimap::know(works ? kTeleporter : kTeleporterOff, false);
}

// --- when ---

bool MinimapScenario::is_on_screen() const { return g_minimap && g_minimap->m_shown == this; }

// @ 0x001F5AEC. The light over an ability's sign is glowing_signs().
void MinimapScenario::update(MinimapCell& cell) {
    if (!cell.m_square || !(cell.m_state & (MinimapCell::kBeenThere | MinimapCell::kScanned)) || !is_on_screen()) return;
    for (MinimapSign& sign : cell.m_square->m_signs) {
        if (!sign.m_has_picture) continue;
        const std::string_view kind = text_of(sign.m_kind);
        const bool is_plain = has(kind, "power") && !has(kind, "bomb");
        bool is_shown = true;
        if (sign.m_is & MinimapSign::kItemSphere) is_shown = update_sphere(cell, sign);
        else if (sign.m_is & MinimapSign::kItem) update_item(cell, sign);
        else if (sign.m_is & MinimapSign::kTeleporter) update_teleporter(sign);
        else if (sign.m_is & (MinimapSign::kDoorWithShield | MinimapSign::kDoorForCharge) && !is_plain) is_shown = update_shield(cell, sign);
        else if (has(kind, "door") && !has(kind, "queen") && !is_empty(sign.m_text)) is_shown = update_door(*cell.m_square, sign);
        else if (sign.m_is & MinimapSign::kElevator) update_elevator(cell, sign);
        else if (sign.m_is & MinimapSign::kMetroid) is_shown = update_metroid(sign);
        else if (sign.m_is & MinimapSign::kSeal) update_seal(sign);
        if (sign.m_is & MinimapSign::kDoor && !cell.been_there()) is_shown = false;
        if (is_shown) know_what_it_is(sign);
        sign.m_is_shown = is_shown;
    }
    if (cell.been_there()) open_ways(*cell.m_square);
}

// Of a square's signs only the items. @ 0x001CCF2C
void MinimapScenario::update_items(MinimapCell& cell) {
    if (!cell.m_square || !(cell.m_state & (MinimapCell::kBeenThere | MinimapCell::kScanned))) return;
    for (MinimapSign& sign : cell.m_square->m_signs) {
        if (!sign.m_has_picture) return;
        bool is_shown = true;
        if (sign.m_is & MinimapSign::kItemSphere) is_shown = update_sphere(cell, sign);
        else if (sign.m_is & MinimapSign::kItem) update_item(cell, sign);
        if (is_shown) know_what_it_is(sign);
        sign.m_is_shown = is_shown;
    }
}

// @ 0x001CF464
void MinimapScenario::know_what_it_is(const MinimapSign& sign) {
    const std::string_view kind = text_of(sign.m_kind);
    if (kind == "doorpowerright" || kind == "doorpowerleft") return Minimap::know(kOpenRight, false, false, true);
    if (kind == "doorclosedright" || kind == "doorclosedleft") return Minimap::know(kClosedRight, true);
    for (const char* const each : {"energyrecharge", "ammorecharge", "savestation", "spenergybestowalstatue", "spenergycloud"})
        if (kind == each) return Minimap::know(StringId(each), false);
}

namespace {

// The four sides of a square: the bit of its way, that of the same way from the other side, and where that is.
constexpr struct {
    uint8_t mine, others;
    int32_t column, row;
} kSides[] = {{8, 4, 1, 0}, {4, 8, -1, 0}, {1, 2, 0, 1}, {2, 1, 0, -1}};

bool has_ways(const MinimapSquare& square) { return square.m_walls >> 4; }

}  // namespace

// Ways that nothing hides are open as she comes by, on both sides. Of the square across only what is kept of it stays open besides. The end of 0x001F5AEC
// The original takes the square below for the one above, and the other way around.
void MinimapScenario::open_ways(MinimapSquare& square) {
    const auto kept_of = [this](const MinimapSquare& of) { return static_cast<uint8_t>(kept_number(m_data.m_name, StringId(name_of_secret(of).c_str()), 0)); };
    uint8_t open = 0;
    for (const auto& side : kSides) {
        if (!(square.m_walls & side.mine << 4) || square.m_walls & side.mine) continue;
        open |= side.mine;
        MinimapSquare* const across = square_at(square.m_column + side.column, square.m_row - side.row);
        if (across && has_ways(*across)) across->m_ways = side.others | kept_of(*across);
    }
    if (open) square.m_ways = open | kept_of(square);
}

// A way that something hid is there from now on. @ 0x001AFF74, less that a square where she hasn't been stays dark
void MinimapScenario::open_way(MinimapSquare& square, uint8_t way) {
    const StringId name(name_of_secret(square).c_str());
    const int32_t now = (kept_number(m_data.m_name, name, 0) & 0xFF) | way;
    if (has_ways(square)) square.m_ways = static_cast<uint8_t>(now);
    board().set(m_data.m_name.hash(), name, now);
}

// @ 0x004E67F0, and 0x004EBD54 to the right
void MinimapScenario::open_way_between(int32_t column, int32_t row) {
    MinimapSquare *const left = square_at(column, row), *const right = square_at(column + 1, row);
    if (!left || !right) return;
    open_way(*left, 8);
    open_way(*right, 4);
}

// The square of a Metroid that she comes near is as one that she has seen. @ 0x001F6750
void MinimapScenario::find_metroid(const StringId& entity) {
    for (const MinimapSquare& square : m_data.m_squares)
        if (MinimapCell* const its = square.has_a(MinimapSign::kMetroid) ? cell(square.m_column, square.m_row) : nullptr; its && has_sign_of(*its, entity)) see_or_update(*its);
}

void MinimapScenario::see_or_update(MinimapCell& cell) {
    if (cell.been_there()) update(cell);
    else set_seen(cell, true);
}

bool MinimapScenario::has_sign_of(const MinimapCell& cell, const StringId& entity) {
    return cell.m_square && std::ranges::any_of(cell.m_square->m_signs, [&entity](const MinimapSign& sign) { return sign.m_entity == entity.c_str(); });
}

// The first by the order of the squares: the original has a list of them. @ 0x0018DA68
MinimapCell* MinimapScenario::cell_with(uint32_t kind, const StringId& entity) {
    for (const MinimapSquare& square : m_data.m_squares)
        if (MinimapCell* const its = square.has_a(kind) ? cell(square.m_column, square.m_row) : nullptr; its && has_sign_of(*its, entity)) return its;
    return nullptr;
}

MinimapCell* MinimapScenario::cell_with_husk(const StringId& entity) {
    for (const MinimapSquare& square : m_data.m_squares) {
        if (std::ranges::none_of(square.m_signs, [](const MinimapSign& sign) { return sign.m_kind == kHusk.c_str(); })) continue;
        if (MinimapCell* const its = cell(square.m_column, square.m_row); its && has_sign_of(*its, entity)) return its;
    }
    return nullptr;
}

namespace {

enum class Marking { kNever, kByDistance, kFirst };

// Where it is in its arena just now, or, without one, alive. The Omega Metroid of Area 7 and the Queen only once she met them, and the first larva before all others.
Marking can_be_marked(const MinimapSign& sign) {
    static const StringId kArea7("s070_area7"), kArea10("s100_area10");
    const std::string arena = arena_of(text_of(sign.m_entity));
    if (String now; board().get(sign.m_level.hash(), StringId((arena + "_SG").c_str()), &now))
        return !kept(sign.m_level, arena + "_AllDead") && now == sign.m_entity.c_str() ? Marking::kByDistance : Marking::kNever;
    bool is_there = true;
    board().get(sign.m_level.hash(), StringId(of_entity(text_of(sign.m_entity), "_enabled").c_str()), &is_there);
    if (!is_there) return Marking::kNever;
    const auto is_known = [](const char* what) { return kept(GameObject::blackboard_section_of(g_game->m_scenario), std::string(what)); };
    if ((sign.m_level == kArea7 && sign.m_entity == "SG_Omega_001" && !is_known("OmegaDiscovered")) || (sign.m_level == kArea10 && sign.m_entity == "SG_Queen" && !is_known("QueenDiscovered"))) return Marking::kNever;
    return sign.m_level == kArea10 && sign.m_entity == "SG_Larva_001" ? Marking::kFirst : Marking::kByDistance;
}

}  // namespace

// By the places on the map.
const MinimapSign* MinimapScenario::nearest_metroid(const Vector2& from, const Vector2& size) const {
    const MinimapSign* found = nullptr;
    float least = std::numeric_limits<float>::max();
    for (const MinimapSquare& each : m_data.m_squares) {
        if (!each.has_a(MinimapSign::kMetroid)) continue;
        const MinimapSquare& square = *m_cells[size_t(each.m_row) * size_t(m_data.m_columns) + each.m_column].m_square;   // the last that is there
        for (const MinimapSign& sign : square.m_signs) {
            const Marking its = sign.m_is & MinimapSign::kMetroid ? can_be_marked(sign) : Marking::kNever;
            if (its == Marking::kNever) continue;
            if (its == Marking::kFirst) found = &sign, least = -1;
            const Vector2 at = sign_place(m_data, square, sign, size);
            const float across = canonical(from.x - at.x), down = canonical(from.y - at.y), far = canonical(canonical(across * across) + canonical(down * down));
            if (far < least) found = &sign, least = far;
        }
    }
    return found;
}

// @ 0x005CB974. The tanks that the map's files have, and those of them that were taken.
std::pair<uint32_t, uint32_t> MinimapScenario::count_items() const {
    uint32_t all = 0, taken = 0;
    for (const MinimapSquare& square : m_data.m_squares)
        for (const MinimapSign& sign : square.m_signs) {
            if (!(sign.m_is & MinimapSign::kItem) || sign.m_kind == kItemPoison.c_str()) continue;   // that one isn't an item yet as the files are read
            ++all;
            taken += kept(sign.m_level, of_entity(text_of(sign.m_entity), "_enabled"));
        }
    return {all, taken};
}

// --- the legend, and what happens in play ---

// The legend's section has 1 for a sign that was on the map, 2 for one that she knows, and -1 for one that she knows before it was on the map. @ 0x001E472C
void Minimap::know(const StringId& sign, bool known, bool if_it_was_seen, bool if_it_was_used) {
    int32_t to = 2;
    if (!known || if_it_was_seen) {
        const int32_t now = kept_number(kLegend, sign, 0);
        if (now == 2) return;
        if (!if_it_was_used || known || now != -1) {
            if (!if_it_was_seen) to = 1;
            else if (now != 1) return;
        }
    }
    board().set(kLegend.hash(), sign, to);
}

// @ 0x00508B60
void Minimap::use(const StringId& sign) {
    if (kept_number(kLegend, sign, 0) != 2) board().set(kLegend.hash(), sign, int32_t{-1});
}

// Doors with a cover in a square where she hasn't been. @ 0x0051030C
void Minimap::know_doors(const MinimapCell& cell) {
    if (!cell.m_square) return;
    for (const MinimapSign& sign : cell.m_square->m_signs)
        if (sign.m_is & (MinimapSign::kDoorWithShield | MinimapSign::kDoorForCharge)) know(StringId(in_legend(sign).c_str()), true, true);
}

// @ 0x001CEE98
MinimapCell* Minimap::cell_at(Vector2 place) {
    const StringId level = GameObject::blackboard_section_of(g_game->m_scenario);
    MinimapScenario* its = nullptr;
    if (is_empty(level)) return nullptr;
    for (MinimapScenario& each : m_maps) {
        if (!each.m_data.has(level)) continue;
        const Vector2 &offset = each.m_data.m_offsets[each.m_level], &size = each.m_data.m_square_size;
        place = {place.x + offset.x * size.x, place.y + offset.y * size.y};
        its = &each;
    }
    if (!its) return nullptr;
    int32_t column, row;
    its->m_data.find(place, its->m_level, nullptr, kNowhere, kNowhere, column, row);
    return its->cell(column, row);
}

bool Minimap::update_if_seen(MinimapCell& cell) {
    if (!m_shown || !cell.been_there()) return false;
    m_shown->update(cell);
    return true;
}

// In 0x0032C998. One that opens to any shot opens a hidden way, too, if it stays open.
void Minimap::door_opens(const Vector3& middle, bool for_charge, bool stays_open) {
    constexpr float kBeside = 100;
    const auto beside = [&](float by) { return cell_at({middle.x + by, middle.y + kBeside}); };
    if (for_charge) {
        for (const float by : {-kBeside, kBeside})
            if (MinimapCell* const its = beside(by); its && !update_if_seen(*its)) know_doors(*its);
        return;
    }
    if (stays_open) {
        if (MinimapCell* const its = beside(-kBeside); its && its->m_square && m_shown) {
            m_shown->open_way_between(its->m_square->m_column, its->m_square->m_row);
            update_if_seen(*its);
        }
        if (MinimapCell* const its = beside(kBeside)) update_if_seen(*its);
    }
    know(kOpenRight, true, true);
    use(kOpenRight);
}

// A level has one pool, or two of which the second counts once the first is empty. The levels of an area keep that in the section of one of them.
void Minimap::find_poison(const StringId* drained) {
    static const StringId kFirst("entity_LE_HazarousPool_001_enabled"), kSecond("entity_LE_HazarousPool_002_enabled"), kOnly("entity_LE_HazarousPool_enabled");
    struct Pools {
        const char *level, *kept_in;
        bool has_two;
    };
    static constexpr Pools kPools[] = {{"s000_surface", "s000_surface", false}, {"s110_surfaceb", "s000_surface", false}, {"s010_area1", "s010_area1", false}, {"s028_area2c", "s028_area2c", false},
        {"s020_area2", "s028_area2c", false}, {"s025_area2b", "s028_area2c", false}, {"s030_area3", "s030_area3", false}, {"s033_area3b", "s030_area3", false}, {"s036_area3c", "s030_area3", false},
        {"s040_area4", "s040_area4", true}, {"s050_area5", "s040_area4", true}, {"s060_area6", "s060_area6", false}, {"s065_area6b", "s060_area6", false}, {"s067_area6c", "s060_area6", false},
        {"s070_area7", "s070_area7", true}, {"s090_area9", "s090_area9", false}};
    m_first_poison = m_second_poison = false;
    if (!m_shown) return;                            // FIX (A)
    const StringId& level = m_shown->m_data.m_levels[m_shown->m_level];
    const auto* const its = std::ranges::find_if(kPools, [&level](const Pools& each) { return level == StringId(each.level); });
    bool knows_first = false, knows_second = false;
    if (its != std::end(kPools)) {
        const uint32_t section = StringId(its->kept_in).hash();
        if (its->has_two && drained) return void(m_second_poison = *drained == kFirst);
        knows_first = board().get(section, its->has_two ? kFirst : kOnly, &m_first_poison);
        if (its->has_two) knows_second = board().get(section, kSecond, &m_second_poison);
    }
    if (!m_first_poison && !knows_first) m_first_poison = true;
    if (!m_first_poison && !m_second_poison && !knows_second) m_second_poison = true;
}

void Minimap::pool_begins_to_drain(const StringId& pool) {
    const auto are_poisoned = [this] {
        std::vector<bool> out;
        for (const MinimapSquare& each : m_shown->m_data.m_squares) out.push_back(is_poisoned(each));
        return out;
    };
    pool_is_drained();
    if (!m_shown) return find_poison(&pool);
    const std::vector<bool> before = are_poisoned();
    find_poison(&pool);
    const std::vector<bool> after = are_poisoned();
    std::map<int32_t, std::vector<const MinimapSquare*>> going, coming;
    for (size_t i = 0; i < before.size(); ++i)
        if (const MinimapSquare& its = m_shown->m_data.m_squares[i]; before[i] != after[i]) (before[i] ? going : coming)[before[i] ? -its.m_row : its.m_row].push_back(&its);
    m_pool_rows.resize(std::max(going.size(), coming.size()));
    for (const auto& rows : {going, coming}) {
        size_t at = 0;
        for (const auto& [row, squares] : rows) m_pool_rows[at].insert(m_pool_rows[at].end(), squares.begin(), squares.end()), ++at;
    }
}

// Each row has the same share of the time but for the first half second, in which nothing happens, and the last. One that she doesn't know of is passed over.
void Minimap::pool_drains(float left, float lasts) {
    if (!m_shown || m_pool_step >= m_pool_rows.size()) return;
    constexpr int32_t kParts = 1000000;              // the original has 1 / rows with six digits after the point
    const auto rows = static_cast<int32_t>(m_pool_rows.size());
    const float each = canonical(canonical(lasts - 1) * (static_cast<float>(kParts / rows) / static_cast<float>(kParts)));
    if (!(canonical(0.5f + canonical(each * static_cast<float>(rows - static_cast<int32_t>(m_pool_step)))) > left)) return;
    for (const MinimapSquare* const square : m_pool_rows[m_pool_step++]) {
        MinimapCell* const cell = m_shown->cell(square->m_column, square->m_row);
        if (!cell || cell->m_state == 0 || cell->m_state == 4 || cell->m_state == 8) continue;
        m_shown->update(*cell);
        m_shown->light(*cell, 0, true);              // @ 0x004E7D78
    }
}

void Minimap::pool_is_drained() { m_pool_rows.clear(), m_pool_step = 0; }

bool Minimap::is_poisoned(const MinimapSquare& square) const {
    const uint8_t looks = square.m_looks;
    const bool its = !(looks & 3) && ((looks & 4 && m_first_poison) || (looks & 8 && m_second_poison));
    for (size_t i = m_pool_step; i < m_pool_rows.size(); ++i)
        if (std::ranges::find(m_pool_rows[i], &square) != m_pool_rows[i].end()) return !its;
    return its;
}

// The square on the side of the hit is asked first, and if she has been there, that is all. In 0x003C6E08, and for its first half 0x00413FD4
void Minimap::cover_breaks(const Vector3& place, float hit_at, bool both_sides) {
    constexpr float kBeside = 100;
    const float toward = place.x <= hit_at ? kBeside : -kBeside;
    for (const float by : {toward, -toward}) {
        if (MinimapCell* const its = cell_at({place.x + by, place.y + kBeside})) {
            if (update_if_seen(*its)) return;
            know_doors(*its);
        }
        if (!both_sides) return;
    }
}

// In 0x003AC77C and 0x001ABD74
void Minimap::item_is_taken(const Vector3& place) {
    if (MinimapCell* const its = cell_at({place.x, place.y + 50}); its && m_shown) m_shown->update(*its);
}
void Minimap::item_is_uncovered(const Vector3& place) {
    know(kItem, true);
    if (MinimapCell* const its = cell_at({place.x, place.y + 50}); its && m_shown) m_shown->update_items(*its);
}

// The square of the seal that she needs DNA for is as one where she has been. With none it is only the square she is in. The end of 0x0047813C
void Minimap::seal_has_changed() {
    if (!m_shown) return;
    const StringId seal(text_in("GAME", "CurrentDNAMechID").c_str());
    if (is_empty(seal)) {
        if (MinimapCell* const its = m_shown->cell(m_last_column, m_last_row)) m_shown->update(*its);
        return;
    }
    if (MinimapCell* const its = m_shown->cell_with(MinimapSign::kSeal, seal)) m_shown->see_or_update(*its);
}

// The sign that it goes by is the square's first, whichever that is, and nothing comes of it if that one is another level's than the seal.
bool Minimap::flash_seal() {
    if (!m_shown || m_flashes_for >= 0) return false;
    const std::string seal = text_in("GAME", "CurrentDNAMechID");
    const MinimapCell* const its = seal.empty() ? nullptr : m_shown->cell_with(MinimapSign::kSeal, StringId(seal.c_str()));
    if (!its) return false;
    const StringId level(text_in("GAME", "CurrentDNAMechScenario").c_str());
    const MinimapSign& sign = its->m_square->m_signs.front();
    if (!(sign.m_level == level) || !sign.m_has_picture) return false;   // FIX (A): without a picture the original reads through null
    const CEntity* const player = game_entities().m_player.get();
    const auto* const items = player ? static_cast<const CInventoryComponent*>(player->way(Way::kInventory)) : nullptr;
    const int32_t has = items ? static_cast<int32_t>(items->amount(StringId("ITEM_ADN"))) : 0;   // FIX (A): the original reads through null without them
    if (has + kept_number(level, StringId(of_entity(seal, "_usedDNA").c_str()), 0) < kept_number(StringId("GAME"), StringId("CurrentDNAMechMax"), 0)) return false;
    m_flashes_for = 0;
    m_flashing = its->m_square;
    m_flash_is_seal = true, m_flash_ends = false;
    return true;
}

bool Minimap::flash_husk() {
    if (!m_shown || m_flashes_for >= 0 || !g_husk_in_use || !*g_husk_in_use->name.c_str()) return false;
    const MinimapCell* const its = m_shown->cell_with_husk(StringId(g_husk_in_use->name.c_str()));
    if (!its) return false;
    m_flashes_for = 0;
    m_flashing = its->m_square;
    m_flash_is_seal = m_flash_ends = false;
    return true;
}

void Minimap::end_flash(bool of_seal) {
    if (m_flash_is_seal != of_seal) return;
    if (of_seal) know(kSeal, true);
    m_flash_ends = true;
}

const MinimapSign* Minimap::flashing_sign() const {
    if (m_flashes_for < 0 || !m_flashing) return nullptr;
    if (m_flash_is_seal) return &m_flashing->m_signs.front();
    const auto its = std::ranges::find_if(m_flashing->m_signs, [](const MinimapSign& sign) { return sign.m_picture == kHusk; });
    return its == m_flashing->m_signs.end() ? nullptr : &*its;
}

bool Minimap::has_mark() { return !text_in("GAME", "CurrentMetroidID").empty(); }

const MinimapSign* Minimap::metroid_to_mark() const {
    constexpr Vector2 kMiddle{0.046875f, 0.0625f};           // of her mark's picture
    if (!m_shown) return nullptr;
    const Vector2 mark = her_mark_place(m_shown->m_data, her_column(), her_row());
    return m_shown->nearest_metroid({canonical(mark.x + kMiddle.x), canonical(mark.y + kMiddle.y)}, size_of_sign(kMetroid));
}

bool Minimap::mark_metroid() {
    know(kMetroid, true);
    if (has_mark()) return false;
    const MinimapSign* const its = metroid_to_mark();
    if (!its) return false;
    static const StringId kGame("GAME");
    board().set(kGame.hash(), StringId("CurrentMetroidID"), its->m_entity);
    board().set(kGame.hash(), StringId("CurrentMetroidScenario"), String(m_shown->m_data.m_name.c_str()));
    return true;
}

// Left out: without a sign of that name the original shows it in the map's corner.
void Minimap::show_mark() {
    if (!m_shown || m_mark_flashes_for >= 0 || !has_mark() || !(m_shown->m_data.m_name == StringId(text_in("GAME", "CurrentMetroidScenario").c_str()))) return;
    const MinimapCell* const its = m_shown->cell_with(MinimapSign::kMetroid, StringId(text_in("GAME", "CurrentMetroidID").c_str()));
    if (!its) return;
    m_mark_flashes_for = 0;
    m_marked_in = its->m_square;
    m_marked = &*std::ranges::find_if(m_marked_in->m_signs, [](const MinimapSign& sign) { return sign.m_entity == text_in("GAME", "CurrentMetroidID").c_str(); });
    m_mark_ends = false;
}

void Minimap::metroid_is_gone(const StringId& entity) {
    if (!m_shown || text_in("GAME", "CurrentMetroidID") != entity.c_str() || !(m_shown->m_data.m_name == StringId(text_in("GAME", "CurrentMetroidScenario").c_str()))) return;
    board().set(StringId("GAME").hash(), StringId("CurrentMetroidID"), String(""));
    m_mark_ends = true;
}

void Minimap::station_has_changed(const StringId& name) {
    if (MinimapCell* const its = m_shown ? m_shown->cell_with(MinimapSign::kTeleporter, name) : nullptr) m_shown->see_or_update(*its);
}

// A block breaks that hides the way into another square. In 0x00180FC4
void Minimap::way_is_open(const Vector2& place) {
    MinimapCell* const its = m_shown ? cell_at(place) : nullptr;
    if (!its || !its->m_square) return;
    const Vector2 &offset = m_shown->m_data.m_offsets[m_shown->m_level], &size = m_shown->m_data.m_square_size;
    const Vector2 at{place.x + offset.x * size.x, place.y + offset.y * size.y};
    for (const auto& side : kSides) {
        MinimapSquare* const across = m_shown->square_at(its->m_square->m_column + side.column, its->m_square->m_row + side.row);
        if (!across || at.x < across->m_low.x || across->m_high.x < at.x || at.y < across->m_low.y || across->m_high.y < at.y) continue;
        m_shown->open_way(*its->m_square, side.mine);
        m_shown->open_way(*across, side.others);
        return;
    }
}

}  // namespace msr::game

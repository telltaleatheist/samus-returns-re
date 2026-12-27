#include "upgrades/map_view.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/shader_list.h"
#include "game/menus/ingame_menu.h"
#include "game/minimap/minimap_drawing.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/sub_areas.h"
#include "game/world/usable_component.h"

namespace msr {

using namespace game;

namespace {

constexpr float kStep = 1.0f / 30, kOriginalHeight = 240;
constexpr Color kGround{0.01f, 0.03f, 0.06f, 1}, kEdge{0.35f, 0.62f, 0.78f, 0.8f};

struct Corner {
    float place[2], uv[2], color[4];
};

// What is drawn into one rectangle, and cut off at its edges.
class Panel {
public:
    explicit Panel(const ViewRect& at) : at_(at) {}

    // In pixels from the rectangle's upper left corner.
    void add(float x, float y, float width, float height, const SpriteFrame& part, const Color& color) {
        if (x >= float(at_.width) || y >= float(at_.height) || x + width <= 0 || y + height <= 0) return;
        const auto first = static_cast<uint16_t>(corners_.size());
        for (const auto& [right, down] : {std::pair{0, 0}, {0, 1}, {1, 0}, {1, 1}})
            corners_.push_back({{(x + float(right) * width) / float(at_.width) * 2 - 1, 1 - (y + float(down) * height) / float(at_.height) * 2},
                                {part.u + float(right) * part.width, part.v + float(down) * part.height}, {color.r, color.g, color.b, color.a}});
        for (const int each : {0, 1, 2, 2, 1, 3}) indices_.push_back(static_cast<uint16_t>(first + each));
    }

    // `texture` null: the colors alone.
    void draw(gfx::Renderer& renderer, const Texture* texture, int height) {
        if (indices_.empty()) return;
        gfx::DrawSettings s = {};
        s.changed = ~0u;
        s.program = "shader_hud_ctr";
        s.viewport = {uint32_t(at_.x), uint32_t(height - at_.y - at_.height), uint32_t(at_.width), uint32_t(at_.height)};
        s.blend = {0, 0, 6, 1, 7, 7, {}};                            // by its alpha
        s.alpha_test.compare = 1;
        s.depth = {false, false, 1, 15};
        s.target_writes = {true, false, false};
        s.textures[0].kind = 5;
        if (texture) s.textures[0] = {0, texture->m_texels, texture->m_width, texture->m_height, chip_texture_format(texture->m_format), 0, 0, false, 0, 0, 0, 0, {}};
        for (gfx::Stage& stage : s.stages) stage.color_sources[0] = stage.alpha_sources[0] = 15;   // the stage before
        gfx::Stage& first = s.stages[0];
        first.color_sources[0] = first.alpha_sources[0] = 0;         // the corners' color
        if (texture) {
            first.combine[0] = first.combine[1] = 1;                 // times
            first.color_sources[1] = first.alpha_sources[1] = 3;     // the texture
        }
        s.numbers.rows[25][1] = -1;                                  // as GameWindow puts the screens together
        s.numbers.rows[26][0] = 1;
        const auto bytes = static_cast<uint32_t>(corners_.size() * sizeof(Corner));
        s.inputs[0] = {2, 3, corners_[0].place, sizeof(Corner), bytes, {}};
        s.inputs[1] = {4, 3, corners_[0].color, sizeof(Corner), bytes - uint32_t(offsetof(Corner, color)), {}};
        s.inputs[2] = {2, 3, corners_[0].uv, sizeof(Corner), bytes - uint32_t(offsetof(Corner, uv)), {}};
        renderer.draw(s, {indices_.data(), static_cast<uint32_t>(indices_.size()), true});
    }

private:
    ViewRect at_;
    std::vector<Corner> corners_;
    std::vector<uint16_t> indices_;
};

int part_of(int whole, int percent) { return static_cast<int>(std::lround(double(whole) * percent / 100)); }

// The part of the map that she knows, in squares from its upper left corner.
struct Known {
    float left = 1e9f, top = 1e9f, right = 0, bottom = 0;
};
Known known_of(const Minimap& map) {
    Known known;
    MinimapScenario& its = *map.m_shown;
    const auto add = [&](int32_t column, int32_t row) {
        const auto x = static_cast<float>(column), y = static_cast<float>(its.m_data.m_rows - row - 1);
        known = {std::min(known.left, x), std::min(known.top, y), std::max(known.right, x + 1), std::max(known.bottom, y + 1)};
    };
    for (int32_t row = 0; row < its.m_data.m_rows; ++row)
        for (int32_t column = 0; column < its.m_data.m_columns; ++column)
            if (const MinimapCell& cell = *its.cell(column, row); cell.m_square && cell.m_state & 3) add(column, row);
    if (map.m_last_column >= 0) add(map.m_last_column, map.m_last_row);
    return known;
}

// She plays a level that has a map, with nothing over it: no menu, no message that waits for an answer, no cutscene.
bool plays() {
    if (!g_game || !g_game->m_mode || g_game->m_mode->m_name != "INGAME" || g_game->m_scenario_is_loading || cutscene_is_playing()) return false;
    const auto* const menu = static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get());
    return menu && menu->m_state == CIngameMenu::kPlay && !menu->m_is_changing && !menu->m_message.m_is_open && g_minimap && g_minimap->m_shown && g_minimap->m_last_column >= 0;
}

bool goes_into_dark_door() { return g_sub_areas && g_sub_areas->crossing() == SubAreas::Crossing::kFaded; }

bool is_black(const ScreenFade& fade) {
    const FadeColor& to = fade.m_rectangle->m_to;
    return fade.m_is_out && to.a > 0 && to.r + to.g + to.b == 0;     // one that never began is "out" too, and a power bomb's flash is white
}

// She uses a station, a ship or an elevator: from her way to its middle until she is free again.
bool is_at_station() {
    static const StringId kUsable("USABLE");
    for (const CEntity* const each : game_entities().m_stepped.m_entities) {
        CComponent* const part = each && each->on && !each->is_going ? each->part(kUsable) : nullptr;
        if (!part || !is_a(*part, &CUsableComponent::s_class)) continue;
        if (const uint32_t state = static_cast<const CUsableComponent*>(part)->state(); state >= CUsableComponent::kPrepares && state <= CUsableComponent::kEnds) return true;
    }
    return false;
}

// The game moves her, not the player. A hit and a creature that has hold of her do too, but they are of a fight, and aren't meant.
bool is_led(const CEntity& her) {
    const auto* const input = static_cast<const CInputComponent*>(her.way(Way::kInput));
    return !input || input->m_ignores_all || (input->m_is_deaf && is_at_station());
}

}  // namespace

const MapView* g_map_view = nullptr;

MapView::MapView(const MapSettings& settings) : settings_(settings) { g_map_view = this; }

MapView::~MapView() {
    g_map_view = nullptr;
    if (file_) g_shader_list->resources().give_back(file_);
}

void MapView::step(bool pressed, bool cancelled) {
    seconds_ = std::fmod(seconds_ + kStep, 4.0f);                    // three times there and back
    const CEntity* const her = game_entities().m_player.get();
    const bool there = plays() && her, black = there && (is_black(g_game->m_first_fade) || is_black(g_game->m_second_fade));
    goes_through_door_ = there && (goes_into_dark_door() || (goes_through_door_ && black));
    const bool free = there && !goes_through_door_ && !black && !is_led(*her);
    shows_small_ = settings_.small && (free || goes_through_door_);
    if (is_open_)
        is_open_ = there && !pressed && !cancelled;
    else
        is_open_ = free && pressed && life_of(*her) && !life_of(*her)->is_dead();
    if (!file_ && there) file_ = g_shader_list->resources().load(StringId(kMapTexture), resource::Group::Graphics, 3);
}

void MapView::draw(gfx::Renderer& renderer, const ViewRect& view, int height) {
    if ((!is_open_ && !shows_small_) || !g_minimap || !g_minimap->m_shown) return;
    const auto* const loaded = dynamic_cast<const resource::GraphicsResource*>(file_);
    const Texture* const texture = loaded && loaded->texture_file() ? loaded->texture_file()->texture() : nullptr;
    if (!texture) return;
    const MinimapData& data = g_minimap->m_shown->m_data;
    // Where it lies, how large a square is, and which place of the map, in squares, is in its middle.
    ViewRect at{};
    float square = 0;
    Vector2 middle{0, 0};
    int solid = 0;
    if (is_open_) {
        at = {0, 0, part_of(view.width, settings_.whole_width), part_of(view.height, settings_.whole_height)};
        at.x = view.x + (view.width - at.width) / 2, at.y = view.y + (view.height - at.height) / 2;
        const Known known = known_of(*g_minimap);
        const float across = known.right - known.left + 2, down = known.bottom - known.top + 2;
        square = std::min({float(at.width) / across, float(at.height) / down, float(view.height) / kOriginalHeight * 10 * float(settings_.whole_zoom) / 100});
        middle = {(known.left + known.right) / 2, (known.top + known.bottom) / 2};
        solid = settings_.whole_ground;
    } else {
        at = {0, 0, part_of(view.width, settings_.small_width), part_of(view.height, settings_.small_height)};
        at.x = view.x + view.width - at.width - part_of(view.width, settings_.small_across), at.y = view.y + part_of(view.height, settings_.small_down);
        square = float(view.height) / kOriginalHeight * 10 * float(settings_.small_zoom) / 100;
        middle = {float(g_minimap->m_last_column) + 0.5f, float(data.m_rows - g_minimap->m_last_row) - 0.5f};
        solid = settings_.small_ground;
    }
    if (at.width < 1 || at.height < 1) return;
    square = std::max(1.0f, std::floor(square));                     // whole pixels, so that the squares' lines are all as wide
    const float left = std::round(float(at.width) / 2 - middle.x * square), top = std::round(float(at.height) / 2 - middle.y * square);

    Panel ground(at), map(at), edge(at);
    const auto wide = float(at.width), high = float(at.height), line = std::max(1.0f, std::round(float(view.height) / kOriginalHeight / 2));
    ground.add(0, 0, wide, high, {}, {kGround.r, kGround.g, kGround.b, float(solid) / 100});
    for (const MapPicture& each : map_pictures(*g_minimap, seconds_))
        map.add(left + each.m_place.x / kMapSquare.x * square, top + each.m_place.y / kMapSquare.y * square, each.m_size.x / kMapSquare.x * square, each.m_size.y / kMapSquare.y * square, each.m_part, each.m_color);
    edge.add(0, 0, wide, line, {}, kEdge), edge.add(0, high - line, wide, line, {}, kEdge);
    edge.add(0, line, line, high - 2 * line, {}, kEdge), edge.add(wide - line, line, line, high - 2 * line, {}, kEdge);
    ground.draw(renderer, nullptr, height), map.draw(renderer, texture, height), edge.draw(renderer, nullptr, height);
}

}  // namespace msr

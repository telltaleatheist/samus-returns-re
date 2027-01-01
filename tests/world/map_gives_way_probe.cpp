// The game itself, without a window, with the first Metroid: as it flies behind the small map the map gives way, and it comes back once the Metroid is away
// from it. It doesn't flicker as the Metroid moves along its edge, and the mark of where Samus is stays as it was.
#include "alpha_in_play.h"
#include "upgrades/map_view.h"

namespace {

constexpr uint32_t kFlies = 600, kAtEdge = kFlies + 200, kAway = kAtEdge + 100;
constexpr int kSmallBehind = 40;

// How much the draws cover of the corner that a frame cuts off.
struct Cut : gfx::Renderer {
    float farthest = -1e9f;
    bool has_frame = false;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override {
        const float wide = float(settings.viewport.width), high = float(settings.viewport.height);
        const auto& place = settings.inputs[0];
        for (uint32_t i = 0; i < draw.count; ++i) {
            const auto* const at = reinterpret_cast<const float*>(static_cast<const uint8_t*>(place.data) + size_t(static_cast<const uint16_t*>(draw.indices)[i]) * place.stride);
            farthest = std::max(farthest, (at[0] + 1) / 2 * wide + (1 - at[1]) / 2 * high - wide - high);   // pixels beyond the corner
        }
    }
};

// How much there is of the map's ground, of its first square and of her mark: the draws of the small map are its ground, its pictures and its edge.
struct Looks : gfx::Renderer {
    std::vector<std::pair<float, float>> firsts_and_lasts;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override {
        const auto alpha = [&](uint32_t corner) {
            const auto& color = settings.inputs[1];
            return reinterpret_cast<const float*>(static_cast<const uint8_t*>(color.data) + size_t(corner) * color.stride)[3];
        };
        const auto* const corners = static_cast<const uint16_t*>(draw.indices);
        firsts_and_lasts.push_back({alpha(corners[0]), alpha(corners[draw.count - 1])});
    }
};

void at_step(uint32_t frame) {
    static uint32_t came = 0, behind = 0, away = 0, passes = 0, turns = 0, late = 0, stays_away = 0, edge_changes = 0, came_back = 0;
    static float before = 0, went = 0, least_mark = 9, most_mark = 0, ground = 0, square = 0, dim_ground = 9, dim_square = 9, dim_mark = 0, dim_edge = 9, edge = 0, off_share = 0;
    static std::unique_ptr<MapView> off;
    static bool was_behind = false, shows_it = true;
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
        const MapView* const own = g_map_view;
        MapSettings never;
        never.small_behind = 100;
        off = std::make_unique<MapView>(never), g_map_view = own;
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    const Alpha it = alpha();
    if (frame == kPut) samus->put_at(ground_under(*samus, thing("TG_Intro_Alpha")->place.place()));
    if (!came) {
        if (it) came = frame, it.ai->m_no_attacks = true;
        else if (frame == kPut + 200) check(false, "it comes with its introduction");
        return;
    }
    const uint32_t step = frame - came;
    if (!it || !off) return;
    const float now = g_map_view->gives_way();
    const bool is_there = is_fighter_at(g_map_view->small_place());
    static GivesWay for_her, for_no_one;
    static float others = 0;
    for_her.step(g_map_view->small_place(), {.samus = true, .fighters = false}), for_no_one.step(g_map_view->small_place(), {.samus = false, .fighters = false});
    others = std::max({others, for_her.share(), for_no_one.share()});
    off->step(false), off_share = std::max(off_share, off->gives_way());
    shows_it &= step < 20 || g_map_view->shows_small();
    behind = is_there ? behind + 1 : 0, away = is_there ? 0 : away + 1;
    if (is_there != was_behind && step >= kFlies) ++edge_changes;
    if (step < kFlies) {
        passes += is_there && !was_behind;
        turns += (now - before) * went < 0;                       // from going to coming back, or the other way
        if (now != before) went = now - before;
        late += behind > 10 && now < 1, stays_away += away > 80 && now > 0;
        Looks looks;
        g_map_view->draw(looks, {0, 0, 852, 480}, 480);
        if (const auto& all = looks.firsts_and_lasts; all.size() == 3) {
            if (now == 0) ground = all[0].first, square = all[1].first, edge = all[2].first, most_mark = std::max(most_mark, all[1].second), least_mark = std::min(least_mark, all[1].second);
            if (now == 1) dim_ground = all[0].first, dim_square = all[1].first, dim_edge = all[2].first, dim_mark = std::max(dim_mark, all[1].second);
        }
    }
    before = now, was_behind = is_there;
    if (step == kFlies) {
        std::printf("  %u times behind it, %u turns; ground %.2f and %.2f, square %.2f and %.2f, edge %.2f and %.2f, her mark up to %.2f and %.2f\n", passes, turns, double(ground), double(dim_ground), double(square), double(dim_square), double(edge), double(dim_edge), double(most_mark), double(dim_mark));
        check(shows_it, "the small map is there in the fight");
        check(passes >= 2 && late == 0, "it has given way a third of a second after the Metroid came behind it");
        check(stays_away == 0 && turns <= 2 * passes, "it is as ever again once the Metroid is away, and turns no more often than that");
        const auto is_left = [](float whole, float dim) { return whole > 0 && std::fabs(dim - whole * kSmallBehind / 100) < 0.001f; };
        check(is_left(ground, dim_ground) && is_left(square, dim_square) && is_left(edge, dim_edge), "of its ground, its squares and its edge there is as much left as the settings say");
        check(most_mark > 0.95f && dim_mark > 0.95f, "her mark gets as bright as ever");
        edge_changes = 0;
    }
    if (step >= kFlies && step < kAtEdge) {   // about the map's left edge, there and back
        static float x = it.at().x;
        static float by = 60;
        if (behind == 4 || away == 4) by = behind ? -60.0f : 60.0f;
        x += by;
        it.own->put_at({x, samus->place.place().y + 330, it.at().z});
        if (step == kFlies + 60) edge_changes = 0;
        came_back += step > kFlies + 60 && now < 1;
    }
    if (step == kAtEdge) {
        std::printf("  along the edge it was behind the map or not %u times in turn\n", edge_changes);
        check(edge_changes > 10 && came_back == 0, "as the Metroid moves along its edge the map stays as it is");
    }
    if (step >= kAtEdge && step < kAway) it.own->put_at({samus->place.place().x - 300, samus->place.place().y + 200, it.at().z});
    if (step == kAway) {
        check(is_samus_at({0.3f, 0.2f, 0.7f, 0.9f}) && !is_samus_at({0, 0, 0.1f, 0.1f}), "she is seen in the middle of the view, not in its corner");
        Cut cut;
        off->set_small_frame({{0, 0, 0, 1}, 20.0f / 480, [](ViewRect& at, const ViewRect&) { at.x -= 3; }, [&](gfx::Renderer&, const ViewRect& at, int, int, float left) { cut.has_frame = at.x + at.width == 852 - 17 - 3 && left == 1; }});
        off->draw(cut, {0, 0, 852, 480}, 480);
        check(cut.has_frame && std::fabs(cut.farthest + 20) < 0.1f, "with a frame of its own the map is moved, and nothing is drawn in the corner that the frame cuts off: " + std::to_string(cut.farthest));
        check(now == 0, "with the Metroid on the other side the map is there again");
        check(others == 0, "what gives way to Samus alone, or to no one, stays with the Metroid behind it");
        check(off_share == 0, "with 100 in the settings it never gives way");
        const MapView* const own = g_map_view;
        off.reset(), g_map_view = own;
    }
}

}  // namespace

int main() { return play(kPut + kAway + 150, 12); }

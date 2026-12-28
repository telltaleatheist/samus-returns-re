// The game itself, without a window: in Area 1, Samus aims freely at the block that the Grapple Beam pulls off. Without the beam her line passes over it as over a wall. With it the line takes the beam's
// colors and its gun is in her hand by itself; R held still readies the missiles and fires one; as the line leaves the block, or L is let go, her gun of before is back.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/graphics/held_effect.h"
#include "game/graphics/model_object.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/aim_component.h"
#include "game/world/entity_store.h"
#include "game/world/fx_component.h"
#include "game/world/grapple_point.h"
#include "game/world/gun_component.h"

namespace {
bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
void press(const char* control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(control) == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), down);
    SDL_UpdateJoysticks();
}
void give(const char* item, float amount) { static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId(item), amount); }
CSamusGunComponent& gun() { return *dynamic_cast<CSamusGunComponent*>(who().way(Way::kGun)); }
bool holds(const char* name) { return !gun().uses_second() && gun().in_use()->m_name == StringId(name); }
bool takes_hold() { return dynamic_cast<CAimComponent*>(who().way(Way::kAim))->m_takes_hold; }
int missiles() {
    const auto* const row = g_entity_store->kept().find(StringId("missile"));
    return row ? int(std::ranges::count_if(row->value->rows, [](const auto& each) { return !each.at_rest; })) : 0;
}

// Whether her line is there in these colors.
bool line_is(const Vector3& first, const Vector3& third) {
    HeldEffect* const its = static_cast<CFXComponent*>(who().way(Way::kFX))->effect(StringId("lasertarget"));
    if (!its || !its->m_object.m_on || !its->m_object.is_model()) return false;
    const auto is = [](const auto& mix, const Vector3& color) { return mix[0] == std::clamp(color.x, 0.0f, 1.0f) && mix[1] == std::clamp(color.y, 0.0f, 1.0f) && mix[2] == std::clamp(color.z, 0.0f, 1.0f); };
    return std::ranges::all_of(static_cast<DrawnModel*>(its->m_object.item())->model()->m_materials, [&](const Material& each) { return is(each.m_mix[0], first) && is(each.m_mix[2], third); });
}
bool line_is_the_beams() { return line_is(CTunableAim::s_tunable.grapple_locked_color_0, CTunableAim::s_tunable.grapple_locked_color_2); }
bool line_is_usual() { return line_is(CTunableAim::s_tunable.unlocked_color_0, CTunableAim::s_tunable.unlocked_color_2); }

constexpr Vector3 kBefore{-4650, 2640, 0};           // to the left of the block, at its height
void aims(float angle) { push(std::cos(angle), std::sin(angle)); }
bool stands_there(uint32_t since) {
    if (!since) put(kBefore);
    if (since == 20) press("l", true);
    if (since > 21) aims(0);
    return since > 50;
}

const std::vector<Part> kParts = {
    {"Area 1", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String("s010_area1"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 60 || !is_in("s010_area1") || since < 130) return false;
        const CEntity* const block = one_called("LE_Grapple_001");
        const auto* const point = block ? grapple_point_of(*block) : nullptr;
        check(point && point->kind() == GrappleKind::kPullOff, "the block is one that the beam pulls off");
        return true;
    }},
    {"without the beam", 100, [](uint32_t since) {
        if (!stands_there(since)) return false;
        save("without");
        check(!takes_hold() && holds("PowerBeam") && line_is_usual(), "without the Grapple Beam her line and her gun are as at a wall");
        give("ITEM_WEAPON_GRAPPLE_BEAM", 1);
        return true;
    }},
    {"with it", 100, [](uint32_t since) {
        aims(0);
        if (since < 5) return false;
        save("at_the_block");
        check(takes_hold() && holds("grapplebeam") && line_is_the_beams(), "with it the line has the beam's colors, and the beam is in her hand");
        press("r", true);
        return true;
    }},
    {"R held", 100, [](uint32_t since) {
        aims(0);
        if (since == 5) check(gun().uses_second(), "R held readies the missiles"), press("y", true);
        if (since == 7) press("y", false);
        if (since < 5 || !missiles()) return false;
        save("a_missile");
        check(true, "and one flies");
        press("r", false);
        return true;
    }},
    {"R let go", 200, [](uint32_t since) {
        aims(0);
        if (since < 60) return false;
        check(takes_hold() && holds("grapplebeam"), "with R let go the beam is there again");
        return true;
    }},
    {"the line leaves it", 200, [](uint32_t since) {     // slowly downward, off the block's lower edge
        static bool as_one = true;
        aims(-0.005f * float(since));
        if (since && line_is_the_beams() != holds("grapplebeam")) as_one = false;
        if (since < 60) return false;
        save("below_the_block");
        check(!takes_hold() && holds("PowerBeam") && line_is_usual(), "as the line leaves the block her gun of before is back, and the line's colors");
        check(as_one, "in every step the colors were those of the gun");
        return true;
    }},
    {"back on it", 200, [](uint32_t since) {
        aims(0);
        if (since < 20) return false;
        check(holds("grapplebeam"), "on the block again, the beam");
        press("l", false);
        return true;
    }},
    {"L let go", 200, [](uint32_t since) {
        if (since < 20) return false;
        check(!takes_hold() && holds("PowerBeam"), "and with L let go her gun of before");
        return true;
    }},
};

const std::vector<Part>& parts() { return kParts; }
void each_step() {}
}  // namespace

int main() { return play("grapple-in-play", 2000, 11); }

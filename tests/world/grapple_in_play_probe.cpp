// The game itself, without a window: in Area 1, Samus aims freely at the block that the Grapple Beam pulls off. Without the beam her line passes over it as over a wall. With it the line takes the beam's
// colors and its gun is in her hand by itself; R held still readies the missiles and fires one; as the line leaves the block, or L is let go, her gun of before is back.
// The fire button sends the beam off: it flies to the block and holds it, as is heard and seen, and comes back once the button is let go. As she turns it is gone at once; sent off where no point is, it comes
// back by itself.
// With the block held she stands. The stick away from it pulls: let go early it stays, held on it comes off, with its sound, and the save keeps it. So does the one on the way to the next area, from its other
// side; and back in Area 1 the first one is still gone.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/graphics/held_effect.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/model_object.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/entity_store.h"
#include "game/world/fx_component.h"
#include "game/world/grapple_beam.h"
#include "game/world/grapple_point.h"
#include "game/world/gun_component.h"

namespace {
bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
void press(const char* control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(control) == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), down);
    SDL_UpdateJoysticks();
}
CSamusMovement& own() { return *static_cast<CSamusMovement*>(who().way(Way::kMovement)); }
bool plays(const char* action) { return plays_action(who(), action); }
void go_to(const char* level) {
    g_game->ask_for_scenario(String("c10_samus"), String(level), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
}
const CEntity* the_block() { return one_called("LE_Grapple_001"); }
bool boomed() {
    for (const char* const each : {"1", "2", "3"})
        if (sounds_heard_of(StringId((std::string("props/grapplepoints/grappleblock_boom_0") + each + ".wav").c_str()))) return true;
    return false;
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

CGrappleBeamComponent& beam() { return *static_cast<CGrappleBeamGun*>(gun().gun_of(StringId("grapplebeam")))->beam(); }
using Its = CGrappleBeamComponent::State;
bool is_off() { return beam().rests() && !beam().entity->group; }
int pieces() { return int(std::ranges::count_if(beam().m_pieces, [](const PoolItem* each) { return each && each->m_used_index >= 0; })); }
bool heard(const char* what) {                       // one of the few that it is each time drawn from
    for (int i = 1; i < 9; ++i)
        if (sounds_heard_of(StringId((std::string("weapons/grapple_") + what + "_0" + std::to_string(i) + ".wav").c_str()))) return true;
    return false;
}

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
        if (since < 5 || !missiles()) return false;
        save("a_missile");
        check(true, "and one flies");
        press("y", false);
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
        check(holds("grapplebeam") && is_off(), "on the block again, the beam, which isn't out");
        press("y", true);
        return true;
    }},
    {"it flies", 100, [](uint32_t since) {
        static float before = 0;
        static bool grows = true, sounds = false;
        static int most = 0;
        aims(0);
        sounds |= heard("shot");
        if (!since) before = 0;
        if (beam().m_state == Its::kFliesOut) {
            grows = grows && beam().m_length > before && beam().m_length - before < 200, before = beam().m_length, most = std::max(most, pieces());
            if (beam().m_length > 200) save("flies");
        }
        if (!beam().holds()) return false;
        const auto* const point = grapple_point_of(*one_called("LE_Grapple_001"));
        check(grows && before > 100 && most > 3 && sounds, "the fire button sends it off, longer from step to step, seen and heard");
        check(beam().held() == point && point->m_holder.get() == &beam(), "and it holds the block");
        return true;
    }},
    {"it holds", 200, [](uint32_t since) {
        static bool sounds = false, seen = true;
        aims(0);
        sounds |= heard("hit");
        seen = seen && (since < 2 || pieces() == int(beam().m_seen_length * 0.05f));
        if (since == 10) save("holds");
        if (since < 60) return false;
        save("holds_on");
        check(beam().holds() && holds("grapplebeam") && sounds && seen, "with the button held it holds on, heard as it took hold and seen all the way");
        press("y", false);
        return true;
    }},
    {"it comes back", 100, [](uint32_t since) {
        static float before = 2000;
        static bool shrinks = true, came = false;
        aims(0);
        if (beam().m_state == Its::kComesBack) shrinks = shrinks && beam().m_length < before, before = beam().m_length, came = true, save("comes_back");
        if (!is_off()) return false;
        check(came && shrinks && !grapple_point_of(*one_called("LE_Grapple_001"))->m_holder.get() && !pieces(), "let go it comes back, shorter from step to step, and is off");
        return true;
    }},
    {"she lets go of L", 200, [](uint32_t since) {
        if (since < 30) aims(0);
        if (since == 5) press("y", true);
        if (since == 40) press("l", false), push(0, 0);
        if (since < 80) return false;
        check(beam().holds() && plays("grapplerelaxwide"), "with L let go she stands and holds on"), save("stands");
        press("y", false);
        return true;
    }},
    {"on it again", 200, [](uint32_t since) {
        if (!stands_there(since)) return false;
        check(holds("grapplebeam"), "and at the block it is in her hand again");
        return true;
    }},
    {"where no point is", 200, [](uint32_t since) {      // at the ceiling, with the beam as the gun that she chose
        static float most = 0;
        static bool held = false;
        aims(1);
        if (since == 15) gun().select(StringId("grapplebeam"), false);
        if (since == 20) press("y", true);
        if (beam().m_state == Its::kFliesOut && beam().m_length > most) most = beam().m_length, save("at_the_ceiling");
        held |= beam().holds();
        if (since < 25 || !is_off()) return false;
        check(most > 100 && !held && holds("grapplebeam"), "sent off where no point is it comes back by itself, with the button held");
        press("y", false);
        return true;
    }},
    {"she turns as it flies", 200, [](uint32_t since) {  // away from the block, and to it again
        static bool flew = false, went_on = false;
        static uint32_t turned = 0;
        if (!turned) push(-1, 0);
        else push(1, 0);
        if (since == 30) press("y", true);
        if (!turned && beam().m_state == Its::kFliesOut) flew = true, turned = since;
        if (turned && since > turned + 2) went_on |= !is_off();
        if (since < 60) return false;
        check(flew && !went_on, "turned about as it flies it is off at once, and doesn't take hold behind her");
        press("y", false);
        press("l", false);
        push(0, 0);
        gun().select(StringId("PowerBeam"), false);
        return true;
    }},
    {"L let go", 200, [](uint32_t since) {
        if (since < 20) return false;
        check(!takes_hold() && holds("PowerBeam"), "and with L let go her gun of before");
        return true;
    }},
    {"before the block", 200, [](uint32_t since) {
        if (!stands_there(since)) return false;
        press("y", true);
        return true;
    }},
    {"she pulls, but not for long", 200, [](uint32_t since) {
        if (since < 20) return aims(0), false;
        if (since == 20) check(plays("grapplerelaxwide") && own().m_grapple.m_stage == 0, "she takes her stand, and nothing comes off by itself");
        push(-1, 0);
        if (since == 30) save("drags"), check(plays("grappledragwide"), "with the stick away from it she drags");
        if (since == 31) press("y", false), press("l", false);
        if (since < 34) return false;
        if (since == 34) check(is_off() && the_block()->on && own().m_moves_as == MovesAs::kUsual, "with the beam let go too early the block stays");
        if (who().place.angles().y > 1.5f && since < 60) return false;
        check(since >= 38 && since <= 40, "for 0.15 seconds more she looks to the block, whatever the stick says, and only then turns round");
        push(0, 0);
        return true;
    }},
    {"and again", 200, [](uint32_t since) {
        if (!stands_there(since)) return false;
        press("y", true);
        return true;
    }},
    {"she pulls it off", 200, [](uint32_t since) {
        static uint32_t off = 0;
        static bool sounds = false;
        sounds |= boomed();
        if (since < 20) return aims(0), false;
        push(-1, 0);
        if (since == 38) save("nearly_off");
        if (!off && !the_block()->on) off = since;
        if (off && since == off + 4) save("off");
        if (!off || since < off + 12) return false;
        int32_t kept = 0;
        g_game->m_board.get(section_of_level(), StringId("entity_LE_Grapple_001_used"), &kept);
        check(is_off() && kept == 1 && sounds && own().m_moves_as == MovesAs::kUsual, "it comes off, which is heard, the beam is off, and the save keeps it");
        press("y", false);
        press("l", false);
        push(0, 0);
        return true;
    }},
    {"another block", 900, [](uint32_t since) {          // on the way to the next area, from its right
        if (!since) go_to("s028_area2c");
        if (since < 60 || !is_in("s028_area2c") || g_game->m_scenario_is_loading) return false;
        check(one_called("LE_Grapple_002"), "there is the other block"), put({22050, -9130, 0}, -1), press("l", true);
        return true;
    }},
    {"before it", 200, [](uint32_t since) {
        life().m_life = 99;
        push(-1, 0);
        if (since == 60) press("y", true);
        return since > 100;
    }},
    {"she pulls that off", 200, [](uint32_t since) {
        const CEntity* const block = one_called("LE_Grapple_002");
        push(1, 0);
        life().m_life = 99;   // the mist there hurts her
        if (since == 12) save("the_other");
        if (block && block->on) return false;
        check(true, "she pulls that one off too, to the right");
        save("the_other_off");
        press("y", false);
        press("l", false);
        push(0, 0);
        return true;
    }},
    {"back in Area 1", 900, [](uint32_t since) {
        if (!since) go_to("s010_area1");
        if (since < 60 || !is_in("s010_area1") || g_game->m_scenario_is_loading) return false;
        put(kBefore);
        return true;
    }},
    {"where it was", 200, [](uint32_t since) {
        if (since < 60) return false;
        check(!the_block() && one_called("Door002"), "and in Area 1 the first one is still gone");
        save("still_gone");
        return true;
    }},
};

const std::vector<Part>& parts() { return kParts; }
void each_step() {}
}  // namespace

int main() { return play("grapple-in-play", 3600, 27); }

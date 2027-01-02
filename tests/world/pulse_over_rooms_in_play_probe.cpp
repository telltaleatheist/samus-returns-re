// The game itself, without a window, in Area 1: Samus uses the Scan Pulse in a room with many hidden blocks and goes into the next one, which has fewer, while they are shown; then she uses it there again. Only the blocks of the room that she is in stay lit. The test gives her the
// ability and her Aeion, and puts her into the rooms. With MSR_PICTURES, a folder, pictures are saved there.
#include "used_in_play.h"

#include "game/graphics/picture_pool.h"
#include "game/world/ability_component.h"
#include "game/world/blocks.h"
#include "game/world/scanning_pulse.h"
#include "game/world/special_energy_component.h"
#include "game/world/sub_areas.h"

namespace {

constexpr const char* kLevel = "s010_area1";
constexpr Vector3 kMany{-300, 2900, 0}, kFew{-300, 1900, 0};

CAbilityComponent& abilities() { return *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY"))); }
CAbilityScanningPulse& pulse() { return *dynamic_cast<CAbilityScanningPulse*>(abilities().ability(StringId("ScanningPulse"))); }
bool is_in(const char* room) { return g_sub_areas->now() && g_sub_areas->now()->m_area->m_name == StringId(room); }
size_t blocks() { return pulse().m_shows_for > 0 ? pulse().m_blocks.size() - size_t(std::ranges::count(pulse().m_blocks, nullptr)) : 0; }
size_t lit() {
    const PictureGroup* const all = picture_pool().group(pulse().m_pictures);
    return all && all->m_on ? size_t(std::ranges::count_if(all->m_pictures, [](const PooledPicture& each) { return each.m_shown && each.m_color_now[3] > 0; })) : 0;
}
void say() { std::printf("  %s, %zu blocks, %zu lit, %.2f s to go\n", g_sub_areas->now() ? g_sub_areas->now()->m_area->m_name.c_str() : "nowhere", blocks(), lit(), double(pulse().m_shows_for)); }

// The button that the ability chosen is on.
void presses(uint32_t since) {
    if (since != 5 && since != 9) return;
    const auto which = std::ranges::find(kControls, std::string_view("a"), [](const ControlDefault& each) { return std::string_view(each.name); }) - std::begin(kControls);
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[size_t(which)][0]), since == 5);
    SDL_UpdateJoysticks();
}
size_t of_many = 0;

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("ST_CheckPoint_005"), StringId("samus"), 0, String(""), String(""));
        if (since < 200 || g_game->m_scenario_is_loading || std::string(kLevel) != g_game->m_scenario.c_str()) return false;
        abilities().unlock_ability("ScanningPulse", true), abilities().choose_any();
        put(kMany);
        return true;
    }},
    {"the room with many", 300, [](uint32_t since) { return since > 60 && is_in("collision_camera_041") && pulse().state() == CAbility::kReady; }},
    {"the pulse", 400, [](uint32_t since) {
        presses(since);
        if (pulse().m_shows_for <= 0 || pulse().m_shows_for > 5.5f) return false;
        say(), save("many");
        of_many = blocks();
        check(of_many > 1 && lit() == of_many, "all the hidden blocks around her are lit");
        put(kFew);
        return true;
    }},
    {"over", 200, [](uint32_t since) {
        if (since % 20 == 0) say();
        if (since < 60 || !is_in("collision_camera_031")) return false;
        save("few");
        check(blocks() > 0 && blocks() < of_many && lit() == blocks(), "in the next room only its own are");
        return true;
    }},
    {"again", 900, [](uint32_t since) {
        static uint32_t ended = 0;
        aeion_of(who())->set_amount(aeion_of(who())->m_most);
        if (!ended) {
            if (pulse().m_shows_for <= 0 && pulse().state() == CAbility::kReady) say(), ended = since;
            return false;
        }
        presses(since - ended);
        if (since - ended < 20 || pulse().m_shows_for <= 0 || pulse().m_shows_for > 5.5f) return false;
        say(), save("again");
        check(blocks() > 0 && lit() == blocks(), "and so as she uses it there again");
        return true;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() { life().set_life(life().most(), false); }

}  // namespace

int main() { return play("pulse_over_rooms", 2500, 4); }

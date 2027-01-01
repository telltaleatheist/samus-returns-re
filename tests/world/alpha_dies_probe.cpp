// The game itself, without a window, with the end of the first Metroid. Samus comes past where the checkpoint before it is prepared and to its introduction, and the fight begins. She dies in it: she is back at
// the start point before it, and it begins again. Then missiles take all its life: it dies, and its DNA comes out, flies to her and is hers. Until then she can neither act nor be hurt; then it is counted.
// Run with "enough", she has one DNA before, and the seal wants two: she waits until the HUD has said that it is enough, and can act again. Meanwhile the small map goes to the seal's square, which
// flashes from then on, and back to her. From a save it flashes at once.
// Run with "near", she is near it as it dies, and the test ends with its DNA. Else: it gets dark, she is shown the seal, and the checkpoint is kept. The door opens, where it was made knows that it is dead, and the level's part around it changes as its script says. It stays dead, and its DNA hers, after a save and Continue.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>

#include "alpha_in_play.h"

#include "game/camera/animated_camera.h"
#include "game/camera/dna_camera.h"
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/menus/ingame_menu.h"
#include "game/sound/game_sounds.h"
#include "game/world/boss_checkpoints.h"
#include "game/world/death_scene.h"
#include "game/world/dna_seal.h"
#include "game/world/dna_taking.h"
#include "game/world/flying_drops.h"
#include "game/world/inventory_component.h"
#include "game/world/player_life.h"
#include "game/world/scenario.h"
#include "game/minimap/minimap_drawing.h"
#include "upgrades/map_view.h"

namespace {

CEntity& her() { return *game_entities().m_player.get(); }
CIngameMenu* play_menu() { return static_cast<CIngameMenu*>(static_cast<IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get()); }
bool is_ignored() { return dynamic_cast<const CInputComponent*>(her().way(Way::kInput))->is_input_ignored(); }

void put_at(const char* place) {
    const CEntity* const its = thing(place);
    check(its, std::string("the level has ") + place);
    if (its) her().put_at(ground_under(her(), its->place.place()));
}

bool is_near(const char* place) {
    const CEntity* const its = thing(place);
    const Vector3 at = her().place.place();
    return its && std::hypot(its->place.place().x - at.x, its->place.place().y - at.y) < 60;
}

std::string start_of(GameObject::Kept which) {
    String its("");
    g_game->kept(which).get(StringId("PLAYER").hash(), StringId("StartPoint"), &its);
    return its.c_str();
}

StringId its_class;

int32_t count() {
    int32_t its = 0;
    g_game->m_board.get(StringId("DEFEATED_ENEMIES").hash(), its_class, &its);
    return its;
}

int32_t deaths() {
    int32_t its = 0;
    g_game->m_board.get(section_of_level(), StringId("entity_SG_Alpha_001_deaths"), &its);
    return its;
}

std::string setup_there() {
    String its("");
    g_game->m_board.get(section_of_level(), StringId("collision_camera_010_CurrentSetupId"), &its);
    return its.c_str();
}

using Taking = CADNScannerUserComponent::State;
CADNScannerUserComponent& takes() { return *dna_taking_of(*game_entities().m_first_player.get()); }
CEntity* dna() { return takes().m_dna.get(); }
float had();                                         // of DNA, before
float amount(const char* item) { return items_of_player()->amount(StringId(item)); }
const CAnimatedCameraCtrl* death_camera() {
    const CCameraComponent* const camera = game_camera(game_entities());
    const auto* const its = camera ? dynamic_cast<const CAnimatedCameraCtrl*>(camera->first()) : nullptr;
    return its && std::string(its->m_file.c_str()).find("alpha/cameras/death") != std::string::npos ? its : nullptr;
}
bool dna_camera_plays() {
    const CCameraComponent* const camera = game_camera(game_entities());
    return camera && dynamic_cast<const CADNCameraCtrl*>(camera->first());
}

// A shot that it is open to from one side at least.
void shoot_door() {
    auto& life = dynamic_cast<CDoorLifeComponent&>(*life_of(*thing("Door013")));
    Hit hit;
    hit.m_damage = 100, hit.m_kinds = life.m_opens_from_left ? life.m_opens_from_left : life.m_opens_from_right;
    hit.m_by = &her();
    hit.m_contact.m_says = Contact::kNormal, hit.m_contact.m_normal = {life.m_opens_from_left ? -1.0f : 1.0f, 0, 0};
    life.hit(hit);
}

bool begins_fight(uint32_t since, const std::string& when) {
    if (since == 0) put_at("TG_SetCheckpoint_001_Alpha_001");
    if (since == 30) put_at("TG_Intro_Alpha");
    const Alpha it = since > 30 ? alpha() : Alpha{};
    if (!it || !it.ai->m_fights || is_ignored()) return false;
    check(fight_is_on(it) && it.life->life() == 700, when + ": the fight is on, with all its life");
    check(start_of(GameObject::Kept::kCheckpoint) == "ST_SG_Alpha_001", when + ": the checkpoint is the one before the fight");
    return true;
}

// Nothing of it is there, and nothing of a fight begins.
bool finds_it_dead(uint32_t since, const std::string& when) {
    if (since == 0) put_at("TG_SetCheckpoint_001_Alpha_001");
    if (since == 30) put_at("TG_Intro_Alpha");
    if (since < 150) return false;
    check(!alpha() && deaths() == 1 && count() == 1, when + ": it is dead, and counted");
    check(door_is(CDoorLifeComponent::State::kClosed) && !fight_camera() && !is_ignored(), when + ": no fight begins, and the door isn't locked");
    check(amount("ITEM_ADN") == 1 && amount("ITEM_METROID_COUNT") == 1, when + ": she still has its DNA");
    check(setup_there() == "PostAlpha_001", when + ": the part around it is as after the fight");
    return true;
}

// From its death until she has its DNA: what must stay as it is until then, and when what comes.
struct {
    bool out = false, held = true, not_counted = true, kept_early = false, ages = false, others_camera = false, scene_is_back = false, together = true;
    uint32_t scene_from = 0, scene_to = 0, steps = 0;
    float from_body = 0, went = 0;
    uint32_t flew = 0, lit = 0;
    bool is_lit = false;
    Vector3 last{0, 0, 0};
} seen;

void watch(const Alpha& it) {
    seen.held &= is_ignored() && (life_of(her())->m_cannot_be_hurt || life_of(her())->m_only_reacts);
    seen.kept_early |= start_of(GameObject::Kept::kCheckpoint) != "ST_SG_Alpha_001";
    ++seen.steps;
    if (death_camera()) {
        if (!seen.scene_from) seen.scene_from = seen.steps;
        seen.scene_is_back |= seen.scene_to != 0, seen.together &= !dna();
    } else {
        if (seen.scene_from && !seen.scene_to) seen.scene_to = seen.steps;
        seen.others_camera |= takes().m_state != Taking::kIdle && !dna_camera_plays();
    }
    if (const MessageWindow& window = play_menu()->m_message; window.m_dna_comes) {
        const Placement& light = window.m_dna_light.get()->on_stage();
        const bool now = light.m_enabled && light.m_color.a > 0.5f;
        seen.lit += now && !seen.is_lit, seen.is_lit = now;
    }
    if (takes().m_state != Taking::kTakesIn) seen.not_counted &= amount("ITEM_ADN") == had() && amount("ITEM_METROID_COUNT") == 0 && count() == 0;
    const CEntity* const its = dna();
    if (!its) return;
    if (!seen.out) std::printf("  its DNA comes out at step %u, the body is at %.0f %.0f\n", seen.steps, double(its->place.place().x), double(its->place.place().y));
    const Vector3 at = its->place.place();
    if (!seen.out && it) seen.from_body = std::hypot(at.x - it.at().x, at.y - it.at().y);
    if (!seen.out) save("dna_out");
    seen.ages |= seen.out && flying_drops().m_grow_old;
    if (takes().m_state == Taking::kHoldsOut) {
        if (seen.flew++) seen.went += std::hypot(at.x - seen.last.x, at.y - seen.last.y);
        if (seen.flew % 8 == 0) save("dna_flies_" + std::to_string(seen.flew));
    }
    seen.out = true, seen.last = at;
}

// One after another; each is over when it says so.
struct Part {
    const char* name;
    uint32_t most;                                   // steps
    bool (*step)(uint32_t since);
};
bool has_another = false;                            // the third run: she has one DNA before, and the seal wants two
bool is_near_it = false;                             // the second run: she is too near for the camera from afar
float had() { return has_another ? 1 : 0; }
uint32_t died = 0;
Vector3 fell, thrown;

const Part kSaves{"a save", 200, [](uint32_t since) {
    if (!since) check(g_game->save(String("AProbe"), String("StartPoint0"), true, {}), "the game is saved");
    if (since < 60) return false;
    check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
    return true;
}};

const Part kParts[] = {
    {"the fight begins", 400, [](uint32_t since) { return begins_fight(since, "first"); }},
    {"she dies in it", 400, [](uint32_t since) {
        CLifeComponent& life = *life_of(her());
        if (since == 0) shoot(alpha(), kMissile, "core");
        if (since == 30) life.die(true, false);
        if (since < 60 || life.is_dead()) {
            if (play_menu()->m_state == CIngameMenu::kAfterDeath && !play_menu()->m_is_changing) play_menu()->go_to_state(CIngameMenu::kResting, true, false, false);
            return false;
        }
        return true;
    }},
    {"she is back", 200, [](uint32_t since) {
        if (since < 60) return false;
        check(is_near("ST_SG_Alpha_001"), "she is back before the fight");
        check(!alpha() && door_is(CDoorLifeComponent::State::kClosed) && deaths() == 0, "it isn't there yet, and the door isn't locked");
        return true;
    }},
    {"the fight begins again", 400, [](uint32_t since) { return begins_fight(since, "again"); }},
    {"it dies", 300, [](uint32_t since) {
        const Alpha it = alpha();
        if (since == 0) stands_at(her(), -3000, -9900);
        if (since == 0 && has_another) {
            const uint32_t game = StringId("GAME").hash();
            g_game->m_board.set(game, StringId("CurrentDNAMechID"), String("LE_ChozoUnlockAreaDNA"));
            g_game->m_board.set(game, StringId("CurrentDNAMechScenario"), String("s000_surface"));
            g_game->m_board.set(game, StringId("CurrentDNAMechMax"), 2);
            static_cast<CInventoryComponent*>(her().ways[size_t(Way::kInventory)])->add(StringId("ITEM_ADN"), 1);
            g_minimap->seal_has_changed();
        }
        if (since == 25 && is_near_it) stands_at(her(), it.at().x - 100, -9900);     // near it, wherever its flight has brought it
        if (since == 20) shoot_door();
        if (since == 28) save("alpha_fight");
        if (since == 29) check(door_is(CDoorLifeComponent::State::kLocked), "no shot opens the door meanwhile");
        if (since == 30) {
            for (int i = 0; i < 6; ++i) shoot(it, kMissile, "core");
            its_class = it.ai->own()->m_defeated_class;
            check(it.life->life() == 100 && !it.life->is_dead(), "with six missiles it still lives");
            shoot(it, kMissile, "core");
            died = since, fell = it.at();
            check(it.life->is_dead() && is_ignored() && life_of(her())->m_only_reacts, "the seventh kills it; she can't act, and nothing hurts her");
            check(door_is(CDoorLifeComponent::State::kLocked) && deaths() == 0, "its door is still locked, and nobody has been told");
        }
        if (since == 45 && it) {
            thrown = {it.at().x - fell.x, it.at().y - fell.y, 0};
            const Vector3 hers = her().place.place();
            check(thrown.x * (fell.x - hers.x) + thrown.y * (fell.y - hers.y) > 0, "it is thrown away from her");
        }
        if (since == 70) {
            const DeathPlaces& places = takes().m_places;
            std::printf("  from afar %d, she stays %d, it turns %d; %.0f apart, on side %.0f, with problems %x; she was to be at %.0f %.0f, it at %.0f %.0f\n", places.m_from_afar, places.m_she_stays, places.m_turns,
                        double(takes().m_fit.m_apart.x), double(takes().m_fit.m_side), takes().m_fit.m_problems, double(places.m_hers.x), double(places.m_hers.y), double(places.m_its.x), double(places.m_its.y));
            const auto* const plays = death_camera();
            if (plays) std::printf("  its camera: %s\n", plays->m_file.c_str());
            check(takes().m_state == Taking::kCreatureDies && plays && plays->m_around.get() == it.own, "Samus waits for its DNA, and the camera goes around it for its death");
            const Vector3 hers = her().place.place();
            const bool at_landmark = std::ranges::any_of(static_cast<const Scenario*>(game_entities().m_scenario)->m_points, [&](const LevelPoint& each) {
                return std::string_view(each.name.c_str()).starts_with("LM_ADNScanner_Samus") && std::fabs(each.at.x - hers.x) < 1 && std::fabs(each.at.y - hers.y) < 200;
            });
            const bool from_afar = places.m_from_afar && places.m_she_stays && plays && std::strstr(plays->m_file.c_str(), "death.bccam") && std::fabs(hers.x + 3000) < 1;
            const bool close = !places.m_from_afar && !places.m_she_stays && plays && std::strstr(plays->m_file.c_str(), "deathclose.bccam") && at_landmark;
            check(is_near_it ? close : from_afar, is_near_it ? "she is too near: she is moved to one of the level's places for it, and the camera close by shows it" : "from afar, and she stays where she is");
        }
        if (since > 30) watch(it);
        if (since > 30 && since % 15 == 0) save("alpha_dies_" + std::to_string(since));
        if (since <= 30 || (it && !it.own->is_going)) return false;
        std::printf("  it was thrown by %.0f %.0f, and is gone %u steps after its death\n", double(thrown.x), double(thrown.y), since - died);
        return true;
    }},
    {"she takes its DNA", 200, [](uint32_t since) {
        if (!since) check(seen.out && seen.from_body < 150 && takes().m_state == Taking::kDnaIsThere, "its DNA has come out of its body, and hangs in the air");
        if (takes().m_state != Taking::kSeesSeal && takes().m_state != Taking::kHasEnough && takes().m_state != Taking::kIdle) return watch({}), false;
        std::printf("  it came out %.0f from the body's place, and flew %.0f in %u steps\n", double(seen.from_body), double(seen.went), seen.flew);
        check(seen.flew > 10 && seen.went > 500, "it flies to her");
        std::printf("  the scene goes on from step %u to %u after its death\n", seen.scene_from, seen.scene_to), std::printf("  her place %.0f\n", double(her().place.place().x));
        check(seen.scene_from && seen.scene_to > seen.scene_from + 60 && !seen.scene_is_back, "the scene of its death is shown, once");
        check(!seen.others_camera, "after it the camera is the DNA's");
        check(seen.held && !seen.ages, "until she has it she can neither act nor be hurt, and nothing else that lies about grows old");
        check(seen.not_counted && !seen.kept_early, "before that nothing is counted, and the checkpoint is the one before the fight");
        check(amount("ITEM_ADN") == had() + 1 && amount("ITEM_METROID_COUNT") == 1 && count() == 1, "then she has one more, and the Metroid is counted");
        check(seen.lit >= 2 && !play_menu()->m_message.m_dna_comes, "meanwhile the light beside her DNA comes and goes");
        return true;
    }},
    {"she is shown the seal", 500, [](uint32_t since) {
        static bool held = true, dark = false;
        static uint32_t shown = 0, last = 0, known = 0, kept = 0;
        const CEntity* const seal = thing("LE_ChozoUnlockAreaDNA");
        const auto* const its = dynamic_cast<const CMetroidDNAUsableComponent*>(seal->part(StringId("USABLE")));
        const auto* const file = dynamic_cast<const CAnimatedCameraCtrl*>(game_camera(game_entities())->first());
        const bool shows = file && file->m_around.get() == seal;
        if (!since) check(takes().m_state == Taking::kSeesSeal && g_game->m_first_fade.m_is_out && !its->m_is_explained, "it gets dark, and nothing is kept yet");
        if (takes().m_state != Taking::kIdle) held &= is_ignored() && life_of(her())->m_cannot_be_hurt;
        if (shows && !shown) shown = since, dark = g_game->m_first_fade.m_is_out || g_game->m_first_fade.m_rectangle->m_is_fading;
        if (shows) last = since;
        if (shows && (since - shown) % 30 == 15) save("dna_seal_" + std::to_string(since - shown));
        if (its->m_is_explained && !known) known = since;
        static uint32_t heard = 0, flashes = 0;
        if (!heard && sounds_heard_of(StringId("gui/hud_eggfound.wav")) > 0) heard = since;
        if (!flashes && g_minimap->m_flashes_for >= 0) flashes = since;
        if (!kept && start_of(GameObject::Kept::kCheckpoint) == "ST_Alpha_001_Checkpoint") kept = since;
        if (takes().m_state != Taking::kIdle) return false;
        std::printf("  the camera goes around the seal from step %u to %u, it is of use from %u, the checkpoint is made at %u, she is back at %u\n", shown, last, known, kept, since);
        check(shown && dark && last - shown > 180, "in the dark the camera goes to the seal, and around it");
        check(known > shown && known < last && its->may_be_used() && its->can_be_used(), "meanwhile it lights up, and is of use to her");
        check(kept > known && kept < since, "as it gets dark again the checkpoint is made, the one after the fight");
        std::printf("  its sound from step %u, its square flashes from %u\n", heard, flashes);
        check(heard == known && flashes == known && g_minimap->m_flash_is_seal, "with a sound, and on the map its square flashes from then on");
        check(held, "until she is back she can neither act nor be hurt");
        String which("");
        g_game->m_board.get(StringId("GAME").hash(), StringId("CurrentDNAMechID"), &which);
        check(std::string(which.c_str()) == "LE_ChozoUnlockAreaDNA", "it is the seal that she needs DNA for now");
        return true;
    }},
    {"after it", 100, [](uint32_t since) {
        if (since < 40) return false;                // she can't act for a second more after the first DNA
        check(!is_ignored() && !life_of(her())->m_only_reacts, "she can act and be hurt again");
        check(door_is(CDoorLifeComponent::State::kClosed) && !fight_camera(), "the door is no longer locked, and the usual camera is back");
        check(deaths() == 1, "where it was made knows that it is dead");
        check(!dna() && flying_drops().m_grow_old, "the DNA is gone, and what lies about grows old again");
        shoot_door();
        return true;
    }},
    {"the level's setup", 200, [](uint32_t since) {
        if (since == 10) check(door_is(CDoorLifeComponent::State::kOpen), "a shot opens the door again");
        if (since == 0) check(setup_there() != "PostAlpha_001", "the part around it is as it was"), put_at("TG_Alpha_001_Dead");
        if (since < 60) return false;
        check(setup_there() == "PostAlpha_001", "where its script asks, that part changes");
        return true;
    }},
    kSaves,
    {"after Continue", 300, [](uint32_t since) { return since < 100 ? false : finds_it_dead(since - 100, "after Continue"); }},
};
// The small map alone, as it lies over a view of that size.
void save_map(const std::string& name) {
    if (!pictures) return;
    constexpr int kWide = 1280, kHigh = 720;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(kWide, kHigh);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0.2f, 0.25f, 0.35f, 1}, 1});
        g_map_view->draw(renderer, {0, 0, kWide, kHigh}, kHigh);
    }
    gfx::Image out;
    if (!card->read(picture, &out) || !out.save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
}

// Where the map looks, and how far that is from her mark, in squares.
Vector2 squares_away() {
    const Vector2 at = g_minimap->looks_at(), hers = her_mark_place(g_minimap->m_shown->m_data, g_minimap->her_column(), g_minimap->her_row());
    return {(at.x - hers.x) / kMapSquare.x, (hers.y - at.y) / kMapSquare.y};
}

// Only in the third run: she stands and looks at the camera until the HUD has said that it is enough, 7 seconds long, and then can act again.
const Part kEnough{"she has enough for the seal", 600, [](uint32_t since) {
    static bool held = true;
    static uint32_t said_from = 0, said_to = 0;
    if (!since) check(takes().m_state == Taking::kHasEnough, "it is enough for the seal, and she waits");
    const int32_t says = play_menu()->m_enough_step;
    if (says && !said_from) said_from = since;
    if (!says && said_from && !said_to) said_to = since;
    if (since == 120) save("dna_enough");
    static bool shows = true, mark_stays = true;
    static uint32_t there_from = 0, there_to = 0, back = 0, flashes_from = 0, sounds = 0;
    static const int32_t column = g_minimap->her_column(), row = g_minimap->her_row();
    static const MinimapCell* const seal = g_minimap->m_shown->cell_with(MinimapSign::kSeal, StringId("LE_ChozoUnlockAreaDNA"));
    if (!since) check(seal && g_minimap->m_flashes_for < 0, "the map has the seal, and nothing flashes there yet");
    if (said_from && seal) {
        const uint32_t at = since - said_from;
        const Vector2 away = squares_away(), to{float(seal->m_square->m_column - column), float(seal->m_square->m_row - row)};
        const bool is_there = std::hypot(away.x - to.x, away.y - to.y) < 0.01f, is_hers = std::hypot(away.x, away.y) < 0.01f;
        if (at == 1) std::printf("  the seal is %.0f across and %.0f up from her on the map\n", double(to.x), double(to.y));
        shows &= !says || at < 2 || g_map_view->shows_small(), mark_stays &= g_minimap->her_column() == column && g_minimap->her_row() == row;
        if (is_there && !there_from) there_from = at;
        if (is_there) there_to = at;
        if (is_hers && there_to && !back) back = at;
        if (g_minimap->m_flashes_for >= 0 && !flashes_from) flashes_from = at;
        if (at % 12 == 0 && at < 240) save_map("map_" + std::to_string(1000 + at));
    }
    if (takes().m_state != Taking::kIdle) return held &= is_ignored(), false;
    static uint32_t idle = 0;
    if (++idle < 10) return false;                   // she can act a tenth of a second later
    std::printf("  the HUD says so from step %u to %u, she is free at %u\n", said_from, said_to, since);
    check(said_from && said_to >= said_from + 208 && said_to <= said_from + 212, "the HUD says so for 7 seconds");
    check(held && !is_ignored() && !dna_camera_plays(), "until then she can't act; then she can, and the usual camera is back");
    std::printf("  the map is at the seal from step %u to %u, and at her again at %u; it flashes from %u\n", there_from, there_to, back, flashes_from);
    check(shows && mark_stays, "the small map is there meanwhile, and her mark stays in her square");
    check(there_from >= 58 && there_from <= 62 && there_to >= 149 && there_to <= 153 && back >= said_to - said_from - 2 && back <= said_to - said_from + 2, "it goes to the seal in two seconds, and in the last two back to her");
    check(flashes_from >= 74 && flashes_from <= 78 && g_minimap->m_flashes_for >= 0, "the seal flashes from a moment later on, and goes on so");
    return true;
}};

const Part kFlashesAgain{"the seal after Continue", 300, [](uint32_t since) {
    if (since < 100 || !g_minimap->m_shown) return false;
    std::printf("  it has flashed for %.1f seconds\n", double(g_minimap->m_flashes_for));
    check(g_minimap->m_flashes_for > 0 && !play_menu()->m_enough_step && std::hypot(squares_away().x, squares_away().y) < 0.01f, "it flashes again, and the map stays with her");
    save_map("map_after_continue");
    return true;
}};

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == (has_another ? 9 : is_near_it ? 6 : std::size(kParts))) return;
    const Part& part = !has_another || now < 6 ? kParts[now] : now == 6 ? kEnough : now == 7 ? kSaves : kFlashesAgain;
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    const bool over = late || part.step(frame - began);
    if (!over) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main(int count, char** arguments) {
    has_another = count > 1 && std::string_view(arguments[1]) == "enough";
    if (has_another) return play(2400, 44);
    is_near_it = count > 1;                          // it ends as the DNA is hers: what follows is the same
    return is_near_it ? play(1100, 34) : play(1900, 57);
}

#include "game/world/cutscene.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>

#include "crt/arm_float.h"
#include "game/combat/shots.h"
#include "game/data/file_reader.h"
#include "game/engine/blackboard.h"
#include "game/engine/fades.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/drawer.h"
#include "game/input/input_queue.h"
#include "game/menus/ingame_menu.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/sound/sound_player.h"
#include "game/world/ability_component.h"
#include "game/world/aim_component.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/player_change.h"
#include "game/world/player_life.h"
#include "game/world/projectile_movement.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario_entities.h"

namespace msr::game {

using crt::canonical;

Cutscenes g_cutscenes;
bool g_plays_takes = true;
constinit std::string_view g_passed_over[3];

namespace {

void call(const String& script) {
    if (*script.c_str()) script::call(script.c_str());
}

// Unlike what else is set in a blackboard, a lock doesn't keep this out. @ 0x006A4F40
void mark(Section& section, const StringId& name) {
    bool was = false;
    if (section.values.get(name.hash(), &was) && was) return;
    section.values.set(name, true);
    section.set_changed();
}

// The cutscenes that ours has all of: each with all of its takes.
constexpr std::string_view kPlayed[] = {
    "cutscenes/planetarrival/", "cutscenes/introdnastatue/", "cutscenes/firstchozostatue/", "cutscenes/introspenergystatue/", "cutscenes/introteleporter/", "cutscenes/brokenchozostatue/", "cutscenes/area2cam/", "cutscenes/area3cam/", "cutscenes/scaningpulse/", "cutscenes/energywave/", "cutscenes/energyshield/", "cutscenes/intrometroidlarvasurface/", "cutscenes/introalpha/", "cutscenes/meleetuto/", "cutscenes/introteleporterarea01/", "cutscenes/introgamma/", "cutscenes/variasuit/", "cutscenes/intromanicminerbotarea3/",
    "cutscenes/intromanicminerbotchase/", "cutscenes/manicminerbotchaseend/", "cutscenes/introzeta/", "cutscenes/introomega/", "cutscenes/manicminerbotstealorb/", "cutscenes/phasedisplacement/", "cutscenes/gravitysuit/", "cutscenes/manicminerbotfinalbattle/", "cutscenes/manicminerbotdeath/", "cutscenes/intrometroidboss/", "cutscenes/introqueen/", "cutscenes/metroidqueenspit/", "cutscenes/metroidqueenspitpowerbomb/", "cutscenes/metroidqueendeath/", "cutscenes/metroidhatchlingintro/", "cutscenes/ridley1/", "cutscenes/ridleydrained/", "cutscenes/ridley2/", "cutscenes/ridley3/", "cutscenes/ridley4/", "cutscenes/postcredits/"};

// An actor that stands for Samus, or for the ball, has that one play from here on, whichever does now. In 0x001EB080
void change_player_for(const Take& take) {
    static const StringId kSamus("Samus"), kBall("morphball");
    for (const TakeActor& each : take.m_actors) {
        if (each.m_is_made) continue;                // it isn't the game's own
        if (each.m_name == kSamus) ask_for_samus(*g_game, true, true, StandsUp::kCrouched, StringId(), false);
        else if (each.m_name == kBall) ask_for_ball(*g_game, true, true);
    }
}

void end_music_of(const Take& take) {
    if (take.m_ends_music) stop_music(sound::kAllMusic, sound::kThenNext, 0.5f);
}

CInputComponent* input_of_player() {
    const CEntity* const player = game_entities().m_player.get();
    return player ? static_cast<CInputComponent*>(player->way(Way::kInput)) : nullptr;
}

}  // namespace

bool Take::read(data::Bytes file) {
    if (file.size() < 8 || std::memcmp(file.data(), "MSCU", 4) != 0) return false;
    data::FileReader from(file, 8);
    Take its;
    its.m_name = m_name;
    from.text();                                     // +0x30, its category
    its.m_next.set(from.text());
    from.text(), from.text();                        // +0x7C, +0x90
    for (String* const each : {&its.m_start_script, &its.m_end_script, &its.m_skip_script, &its.m_last_script}) each->set(from.text());
    its.m_shows_level = from.flag();
    its.m_can_be_skipped = from.flag();
    its.m_about_camera = from.flag();
    its.m_at = from.take<Vector3>();
    from.flag();                                     // +0x12E, which the original then sets to 0
    for (float* const each : {&its.m_ear_before_target, &its.m_ear_nearest, &its.m_ear_farthest}) *each = from.take<float>();
    its.m_effects_begin_off = from.flag();
    its.m_has_file_colors = from.flag();
    for (int32_t left = from.take<int32_t>(); left > 0 && from.good(); --left) {
        TakeActor& actor = its.m_actors.emplace_back();
        actor.m_who = StringId(from.text());
        if (from.flag()) its.m_main = int32_t(its.m_actors.size()) - 1;
        actor.m_name = StringId(from.text());
        actor.m_is_made = from.flag();
        actor.m_after = StringId(from.text());
        const std::string_view joint = from.text();
        actor.m_joint = StringId(std::string(joint.substr(0, joint.find('#'))).c_str());
        actor.m_after_frame = from.take<int32_t>();
    }
    if (!from.good()) return false;
    its.m_camera_file = StringId(from.text());
    for (int32_t left = from.take<int32_t>(); left > 0 && from.good(); --left) its.m_turned_on.push_back(StringId(from.text()));
    for (int32_t left = from.take<int32_t>(); left > 0 && from.good(); --left) from.text(), from.text();   // two texts by name each; no take has any
    for (float* const each : {&its.m_enter_factor, &its.m_leave_time, &its.m_enter_time})
        if (from.good() && from.left()) *each = from.take<float>();
    for (int i = 0; i < 3 && from.good() && from.left(); ++i) {
        const bool on = from.flag();
        if (i == 1) its.m_ends_music = on;
    }
    if (from.good() && from.left()) its.m_comes_back = from.flag();
    if (from.good() && from.left()) its.m_keeps_slanted_view = from.flag();
    // Left out: in the mode CUTSCENE the camera is where the file says at once, whatever these three numbers are.
    *this = its;
    return true;
}

bool Take::is_played() const {
    const std::string_view name = m_name.c_str();
    if (std::ranges::any_of(g_passed_over, [name](std::string_view each) { return !each.empty() && name.starts_with(each); })) return false;
    return has_cast() && std::ranges::any_of(kPlayed, [name](std::string_view each) { return name.starts_with(each); });
}

void Cutscenes::change(const String& name) {
    if (!m_plays) {
        launch(name);
        return;
    }
    m_take.m_next = name;
    m_take.m_is_over = true;
    m_take.m_is_under_way = false;
    m_take.m_ear_share = -1.0f;
}

void Cutscenes::wait_for(PlayerAction action, const String& script) {
    if (!m_waits_for && g_input_queue) {
        m_input.m_inputs = kInputA | kInputB | kInputX | kInputY;
        g_input_queue->listen(&m_input);
    }
    m_waits_for = bit_of(action);
    m_heard_script = script;
}

void Cutscenes::wait_no_more() {
    if (!m_waits_for) return;
    if (g_input_queue) g_input_queue->stop_listening(&m_input, true);
    m_waits_for = 0;
}

void Cutscenes::hear() {
    if (!m_waits_for) return;
    uint64_t wanted = 0;                             // 0x0059FF40
    for (const ButtonLayout::Row& each : layout_in_use().rows)
        if (bit_of(each.action) == m_waits_for) wanted = each.inputs;
    for (uint32_t i = 0, count = m_input.m_count; i < count; ++i) {
        const InputMessage& each = m_input.m_messages[i];
        if (each.m_event != InputEvent::kPressed || each.m_input != wanted) continue;
        const String script = m_heard_script;
        call(script);
        wait_no_more();
    }
    m_input.m_count = 0;
}

void Cutscenes::end() {
    wait_no_more();
    *this = {};
}

bool Cutscenes::launch(const String& name) {
    const CEntity* const before = game_entities().m_player.get();
    if (const auto* const life = before ? static_cast<const CLifeComponent*>(before->way(Way::kLife)) : nullptr; life && !(life->m_life > 0)) return false;
    g_game->ease_speed(1.0f, 0);
    if (!m_plays) m_asks_for = 0;                    // also from take to take: START asks anew, and its text stays until then
    Take take;
    take.m_name = name;
    m_plays = m_read && m_read(name, take);
    if (!m_plays) return true;
    for (const TakeActor& each : take.m_actors)
        if (each.m_plays && std::ranges::find(m_cast, each.m_plays) == m_cast.end()) m_cast.push_back(each.m_plays);
    m_take = take;
    if (m_take.is_played()) {
        g_drawer->m_about_camera = m_take.m_about_camera;
        m_take.begin();
    } else {
        call(take.m_start_script);
        change_player_for(take);
    }
    CEntity* const player = game_entities().m_player.get();
    const bool is_first = !std::exchange(m_player_told, true);
    if (is_first && player) {   // each of her parts that does something then: their vtable +0x60. @ 0x001B9C24
        if (auto* const its = dynamic_cast<CSamusMovement*>(player->way(Way::kSamusMovement))) its->let_go_of_grapple(true);
        if (CInputComponent* const its = input_of_player()) its->hear_nothing();
        if (auto* const its = dynamic_cast<CPlayerLifeComponent*>(player->way(Way::kLife))) its->input_ends();
        if (auto* const its = static_cast<CAimComponent*>(player->way(Way::kAim))) its->forget();
        if (auto* const its = dynamic_cast<CGunComponent*>(player->way(Way::kGun))) its->cutscene_begins();
        if (CAbilityComponent* const its = abilities_of(*player)) its->cutscene_begins();
    }
    if (is_first) weapons_go_on_or_end();
    if (m_take.is_played()) m_take.step(0);
    script::call("guicallbacks.OnCutsceneStarted", {name.c_str(), false});
    return true;
}

// What she laid or shot goes on through the scene, a Power Bomb's flash with it. All of it is gone at once where the scene begins at once and in the dark.
void Cutscenes::weapons_go_on_or_end() {
    EntityLists& all = game_entities();
    if (!all.m_scenario) return;
    const ScreenFade& fade = g_game->m_first_fade;
    const bool ends = m_take.m_enter_factor < 0 && (fade.m_rectangle->m_is_fading || fade.m_is_out);
    for (const CWeaponMovement* const each : all.m_scenario->m_in_flight) {
        if (!ends) step_too(*each->entity);
        else if (!each->entity->is_going) all.delete_later(*each->entity);
    }
    if (ends) g_shots.end_all();
}

void Cutscenes::finish() {
    m_player_told = false;
    wait_no_more();
    if (CInputComponent* const its = input_of_player()) its->hear_again();
    const CEntity* const player = game_entities().m_player.get();
    if (CAbilityComponent* const its = player ? abilities_of(*player) : nullptr) its->cutscene_is_over();
    script::call("guicallbacks.OnCutsceneFinished", {false});
    if (m_asks_for > 0) tell_of_skip(false);
    if (g_drawer) g_drawer->m_about_camera = false;
    m_plays = false;
    m_cast.clear();
}

void Cutscenes::step(float delta) {
    if (m_asks_for > 0 && !((m_asks_for = canonical(m_asks_for - delta)) > 0)) tell_of_skip(false);
    if (!m_take.is_played()) return pass_over();
    m_skips ? step_skip(delta) : play(delta);
}

void Cutscenes::tell_of_skip(bool tells) {
    m_asks_for = tells ? 2.0f : 0.0f;
    if (auto* const menu = static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())) menu->tell_of_skip(tells);
}

// Left out: that the game can be told to let the player skip what wasn't seen (+0xC45, by a script's SetForceSkipCutscenes), and what START does while a test of the intro runs (the game object's +0x1379).
void Cutscenes::ask_to_skip() {
    static const StringId kPlayed("PlayedCutscenes"), kSettings("SETTINGS"), kCompleted("GAME_COMPLETED");
    if (!m_plays || !m_take.is_played() || !m_take.m_is_under_way || !m_take.m_can_be_skipped) return;
    bool may = false;
    if (!g_game->m_profile_board.get(kSettings.hash(), kCompleted, &may) || !may)
        if (!g_game->m_board.get(kPlayed.hash(), StringId(m_take.m_name.c_str()), &may) || !may) return;
    if (m_dark_in > 0) return;
    const bool skips = m_asks_for > 0;
    if (skips) m_skips = true;                       // a third press in the same step doesn't take it back
    tell_of_skip(!skips);
}

// Left out: that the rumble ends (0x00523120), and the voice (0x0037FEE8): docs/left-out.md.
void Cutscenes::step_skip(float delta) {
    constexpr float kBlack[3] = {};
    ScreenFade& fade = g_game->m_first_fade;
    if (!(m_dark_in > 0)) {
        m_dark_in = 0.6f;
        fade.fade_out(0.5f, 0.25f, kBlack, true);
        return;
    }
    m_dark_in = canonical(m_dark_in - delta);
    if (m_dark_in > 0) return;
    fade.drop_fade_in();
    m_is_skipping = true;                            // no fade begins meanwhile
    bool comes_back = true;
    while (m_plays && m_take.is_played() && m_take.m_can_be_skipped) {
        comes_back = comes_back && m_take.m_comes_back;
        if (!m_take.skip()) break;
        end_music_of(m_take);
        play(delta);
        game_entities().settle();                    // both in 0x002ED2E8, once more
        let_step_too();
    }
    m_skips = m_is_skipping = false;
    if (comes_back) fade.fade_in(0, 0.5f, 0.25f, kBlack);
}

void Cutscenes::play(float delta) {
    if (!m_plays) return;
    m_take.step(delta);
    if (m_take.m_is_over) {
        if (!take_is_over()) return;
    }
    game_entities().settle();                        // in 0x002ED2E8; for one that is passed over the step of the game does it
    let_step_too();
    for (size_t i = 0; i < m_stepped.size();) {
        CEntity* const its = m_stepped[i].get();
        if (!its) {
            m_stepped.erase(m_stepped.begin() + ptrdiff_t(i));
            continue;
        }
        its->step(game_entities(), delta);
        // A script may have taken others away meanwhile: the one after it is next, wherever it is now.
        const auto now = std::ranges::find_if(m_stepped, [its](const EntityHandle& each) { return each.get() == its; });
        if (now != m_stepped.end()) i = size_t(now - m_stepped.begin()) + 1;
    }
    hear();
}

namespace {

void take_away(std::vector<EntityHandle>& from, const CEntity& entity) {
    std::erase_if(from, [&entity](const EntityHandle& each) { return each.get() == &entity; });
}

void add(std::vector<EntityHandle>& to, CEntity& entity) {
    if (std::ranges::none_of(to, [&entity](const EntityHandle& each) { return each.get() == &entity; })) to.emplace_back(&entity);
}

}  // namespace

void Cutscenes::step_too(CEntity& entity) {
    take_away(m_stepped_soon, entity);
    if (std::ranges::any_of(m_stepped, [&entity](const EntityHandle& each) { return each.get() == &entity; })) return;
    add(m_plays && (m_take.m_is_under_way || *m_take.m_next.c_str()) ? m_stepped_soon : m_stepped, entity);
}

void Cutscenes::step_no_more(const CEntity& entity) {
    take_away(m_stepped_soon, entity);
    take_away(m_stepped, entity);
}

void Cutscenes::let_step_too() {
    for (const EntityHandle& each : m_stepped_soon)
        if (CEntity* const its = each.get()) add(m_stepped, *its);
    m_stepped_soon.clear();
}

bool Cutscenes::take_is_over() {
    static const StringId kPlayed("PlayedCutscenes");
    for (Blackboard* const board : {&g_game->m_board, &g_game->m_checkpoint_board}) mark(board->section(kPlayed.hash()), StringId(m_take.m_name.c_str()));
    if (m_take.is_played()) m_take.end();
    const Take take = std::exchange(m_take, {});
    m_plays = false;
    call(take.m_end_script);
    if (*take.m_next.c_str() && launch(take.m_next) && m_plays) return true;
    if (!*take.m_next.c_str() && g_sounds) g_sounds->end_all(false, false);
    finish();
    call(take.m_last_script);                        // one that it launches steps from the next step on
    return false;
}

// FIX (A): the original plays it, and does this when the player skips it, from the fade out to the fade in. docs/cutscenes.md has what stays different.
void Cutscenes::pass_over() {
    if (!m_plays) return;
    while (m_plays && !m_take.is_played()) {
        const Take take = m_take;
        m_is_skipping = take.m_can_be_skipped;
        log_once("A cutscene is passed over, as it isn't one of those that are played: " + std::string(take.m_name.c_str()));
        if (take.has_cast()) {
            game_entities().settle();                // in 0x002ED2E8, between two takes: the one that plays now is found
            m_take.pass();
            if (take.m_can_be_skipped) end_music_of(take);
        } else if (take.m_can_be_skipped) {
            call(take.m_skip_script);
        }
        take_is_over();
    }
    let_step_too();
    const bool was_skipping = std::exchange(m_is_skipping, false);
    ScreenFade& fade = g_game->m_first_fade;
    // A fade in that waits would have come while the original plays one that can't be skipped: a message right after would keep it waiting, and be in the dark.
    if (!fade.m_fade_in_waits && !(was_skipping && fade.m_is_out)) return;
    constexpr float kBlack[3] = {};
    fade.drop_fade_in();
    fade.fade_in(0, 0.5f, 0.25f, kBlack);
}

}  // namespace msr::game

// What comes after the player's death: what is seen of it and for how long, and then the way back. docs/checkpoints.md, "After her death".
#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_controller.h"
#include "game/camera/death_camera.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/effect_in_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/scene.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/surroundings.h"
#include "game/menus/ingame_menu.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/laser_show.h"
#include "game/world/level_loading_steps.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/movement.h"
#include "game/world/player_life.h"

namespace msr::game {
namespace {

using crt::canonical;

const StringId kPower("powerdeath"), kGravity("gravitydeath"), kVaria("variadeath"), kFusion("fusiondeath");   // what flies off the third player. @ 0x0075FF50 to 0x0075FF5C
const StringId kGravitySuit("ITEM_GRAVITY_SUIT"), kVariaSuit("ITEM_VARIA_SUIT");   // @ 0x007086CC, 0x00708708
constexpr float kSeconds[] = {0, 0.5f, 1.5f, 0.2f, 0.25f, 1.75f, 0.4f};   // of each part of the end

void let_boss_be_hurt(bool can) {
    const CEntity* const boss = game_entities().m_boss.get();
    if (CLifeComponent* const life = boss ? life_of(*boss) : nullptr) life->m_only_reacts = !can;
}

CPlayerLifeComponent* life_of_player(const CEntity& player) { return static_cast<CPlayerLifeComponent*>(life_of(player)); }

float nearer(float now, float wanted) {
    constexpr float kStep = 0.05f;
    const float next = canonical(wanted > now ? now + kStep : now - kStep);
    return (wanted > now ? wanted < next : wanted > next) ? wanted : next;
}

// Samus, whom the harm may have thrown over, comes upright again.
void straighten(CEntity& samus) {
    const Matrix& stands = samus.place.matrix();
    const float side = CMovementComponent::angles_along({stands.rows[0][2], stands.rows[1][2], stands.rows[2][2]}).y;
    const Vector3 now = samus.place.angles();
    samus.place.scale();                             // it is found in the matrix, which is made anew from now on
    samus.place.take_angles({nearer(now.x, 0), nearer(now.y, side), nearer(now.z, 0)});
    samus.was_turned = true;
}

void draw_anyway(const CEntity* who) {
    const auto* const model = who ? static_cast<const CModelUpdaterComponent*>(who->way(Way::kModelUpdater)) : nullptr;
    if (model && model->m_held) model->m_held->m_object.m_left_out = false;
}

// Only she is still seen, white and as usual by turns, and the camera goes back to where it sees all of her.
// Left out: that the reverb ends (0x001CFED0). Ours has none (docs/audio.md).
void leave_her_alone(CEntity& player) {
    const Vector3 at = player.place.place();
    CCameraComponent* const camera = game_camera(game_entities());
    if (CCameraCtrl* const plays = camera ? camera->first() : nullptr) plays->want_position({at.x, at.y, canonical(at.z + CDeathCameraCtrl::kAway)});
    if (level_is_there()) leave_out_things(kPassWorld, true);
    set_sound_volume(kSoundGroup0, 0.0f, 0.5f);
    end_muffling();
    draw_anyway(&player);
    draw_anyway(game_entities().m_third_player.get());
    if (CPlayerLifeComponent* const life = life_of_player(player)) life->flash(CPlayerLifeComponent::Flash::kUnhurt);
}

// Her suit flies off the third player in pieces. Fusion Mode has one effect for all suits, to which the suit gives the color.
void break_suit(CEntity& third) {
    constexpr uint32_t kColored = 2;                 // of its materials
    constexpr float kBlack[4] = {0, 0, 0, 1}, kOfFusion[3][4] = {{0.1f, 0.1f, 0.1f, 1}, {0, 0.2f, 0, 1}, {0.35f, 0, 0.22f, 1}};
    const CInventoryComponent* const items = items_of_player();
    CFXComponent* const effects = laser_show::effects_of(&third);
    if (!items || !effects) return;                  // FIX (A): the original reads through null, as without the effect
    const int suit = items->amount(kGravitySuit) > 0 ? 2 : items->amount(kVariaSuit) > 0 ? 1 : 0;
    const StringId& name = g_game->m_fusion ? kFusion : suit == 2 ? kGravity : suit == 1 ? kVaria : kPower;
    HeldEffect* const its = effects->effect(name);
    if (!its) return;
    if (ParticleSystem* const particles = its->m_object.particles()) particles->set_mix_color(kColored, 0, g_game->m_fusion ? kOfFusion[suit] : kBlack);
    effects->enable(name, true, true);
    effects->activate(name, true, true);
    its->m_object.m_left_out = false;                // as all the level's things are by now
}

// The third player comes in her place, in the same pose, before black fog, and all effects of the level are silent until the next one.
void change_to_third(CEntity& player) {
    if (CEntity* const third = game_entities().m_third_player.get()) {
        third->turn(true);
        third->put_at(player.place.place());
        third->face(player.place.angles());
        if (CAnimationComponent* const its = animation_of(*third)) its->play(StringId("death"), 0, 1);
    }
    player.show(false);
    if (CPlayerLifeComponent* const life = life_of_player(player)) life->end_flash();
    turn_world_fog(true);
    set_world_fog_range(10, 7000);
    set_picture_color({1, 1, 1, 1});
    set_world_fog_color({0, 0, 0, 1});
    silence_effects();
    set_sound_volume(kSoundGroup0, 1.0f, 0.0f);
    if (CEntity* const third = game_entities().m_third_player.get()) break_suit(*third);
}

void put_third_away() {
    CEntity* const third = game_entities().m_third_player.get();
    if (!third) return;
    third->turn(false);
    if (const CAnimationComponent* const its = animation_of(*third); its && its->m_tree) its->m_tree->start_again();
}

// `first` once t is 0, `last` while it is 1 or more. @ 0x001CF60C, 0x001CF640
Color shared_out(const Color& first, const Color& last, float t) {
    if (t >= 1) return last;
    if (t < 0) return first;
    const float rest = 1 - t;
    return {canonical(first.r * rest) + canonical(last.r * t), canonical(first.g * rest) + canonical(last.g * t), canonical(first.b * rest) + canonical(last.b * t),
            canonical(first.a * rest) + canonical(last.a * t)};
}

}  // namespace

void IngameMode::begin_end() {
    if (CCameraComponent* const camera = game_camera(game_entities())) camera->play(StringId("death"), false);
    if (m_end) return;
    let_boss_be_hurt(false);
    m_end = 1, m_end_seconds = kSeconds[1];
    g_game->ease_speed(1.0f, 0.0f);
    rest_menu_of_play(m_menu);
    begin_music_of_her_end();
    tell_renderer_of_menu(true);
}

void IngameMode::drop_end() {
    let_boss_be_hurt(true);
    m_end = 0;
}

// The sixth part has no end: the menu asks, and its answer leads on (0x00471570, 0x004512BC).
void IngameMode::step_end(float delta) {
    EntityLists& lists = game_entities();
    CEntity* const player = lists.m_player.get();
    if (player && player == lists.m_first_player.get()) straighten(*player);
    bool is_over = !(m_end_seconds > 0);
    if (!is_over) {
        m_end_seconds -= delta;
        if (m_end == 1) {
            const float left = std::clamp(m_end_seconds * 2, 0.0f, 1.0f);
            set_picture_color({left, 0, 0, left});
            if (m_end_seconds > 0) return;
            is_over = true;                          // only the first ends in the step that uses it up
        } else if (m_end == 2) {
            if (CPlayerLifeComponent* const life = player ? life_of_player(*player) : nullptr) life->step_flash(delta);
        } else if (m_end == 3) {
            const float light = 1 - std::max(m_end_seconds, 0.0f) * 5;
            set_world_fog_color({light, light, light, 1});
        } else if (m_end == 5) {
            cover_upper_screen(m_menu, shared_out({1, 1, 1, 1}, {1, 1, 1, 0}, m_end_seconds));
        } else if (m_end == 6) {
            cover_upper_screen(m_menu, shared_out({0, 0, 0, 1}, {1, 1, 1, 1}, m_end_seconds * 2.5f));
        }
    }
    if (is_over && m_end == 5) {
        m_end = 6, m_end_seconds = kSeconds[6];
        put_third_away();
        if (!ask_whether_to_go_on(m_menu)) return go_on();   // FIX (A): the original reads through null
    } else if (is_over && m_end < 5) {
        ++m_end, m_end_seconds = kSeconds[m_end];
        // FIX (A): without a player nothing is shown. The original reads through null
        if (m_end == 2 && player) leave_her_alone(*player);
        if (m_end == 2) {
            m_effect_before = g_frame_drawing ? g_frame_drawing->m_effect : PictureEffect::kNone;
            choose_picture_effect(PictureEffect::kNone);
        }
        if (m_end == 3 && player) change_to_third(*player);
    }
    if (CEntity* const camera = lists.camera()) camera->step(lists, delta);
    if (CEntity* const third = lists.m_third_player.get()) third->step(lists, delta);
}

// Left out: that she comes back on the spot (the game's +0x154, which nothing sets: world/player_info.h), and that a level's "GetOnDeathOverrides" may lead to the main menu: none of the cartridge's says so.
void IngameMode::go_on() {
    const EntityHandle player = game_entities().m_player;
    tell_renderer_of_menu(false);
    drop_end();
    if (player.get()) stop_all_sounds_of(*player.get());
    choose_picture_effect(m_effect_before);
    g_game->go_back_to_checkpoint();
    if (auto* const life = player.get() ? static_cast<CPlayerLifeComponent*>(life_of(*player.get())) : nullptr) life->revived();
    play_with_hud_again(m_menu);
}

}  // namespace msr::game

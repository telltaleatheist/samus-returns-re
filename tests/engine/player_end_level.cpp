// What stands around the mode in test_player_end.py: the player, the third player, a boss and a camera, which say what is asked of them. In a file of its own, as the test's glue would have to lay out every class of these headers.
#define private public
#define protected public
#include "game/camera/camera_component.h"
#include "game/world/animation_component.h"
#include "game/world/model_component.h"
#include "game/world/player_life.h"
#undef protected
#undef private
#include <bit>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <utility>

#include "game/camera/camera_controller.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/effect_in_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/surroundings.h"
#include "game/menus/ingame_menu.h"
#include "game/sound/game_sounds.h"
#include "game/world/audio_component.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/laser_show.h"
#include "game/world/level_loading_steps.h"
#include "game/world/movement.h"

void said(const std::string& what);   // the glue's
uint32_t answer(const char* of);

using namespace msr;
using namespace msr::game;

namespace {

template <class T> struct Room {
    alignas(16) char bytes[sizeof(T)];
    T* operator->() { return reinterpret_cast<T*>(bytes); }
    T* get() { return reinterpret_cast<T*>(bytes); }
};
Room<EntityLists> lists;
Room<CEntity> player, third, camera, boss;
Room<CPlayerLifeComponent> life;
Room<CLifeComponent> boss_life;
Room<CModelUpdaterComponent> models[2];
Room<HeldModel> held[2];
Room<CAnimationComponent> animation;
Room<AnimationTree> tree;
Room<CCameraComponent> camera_part;
struct Plays : CCameraCtrl {
    void want_position(const Vector3& to) override;
};
Room<Plays> plays;
bool with_level;
Room<CFXComponent> effects_part;
Room<CInventoryComponent> her_items;
Room<ParticleSystem> system_of_effect;
struct Burst : EffectObject {                        // hers
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3&) override {}
    void show_file(resource::Resource*) override {}
    DrawnItem* item() override { return nullptr; }
    ParticleSystem* particles() override { return system_of_effect.get(); }
};
CFXComponent::Kept& burst() {
    static CFXComponent::Kept* const its = new CFXComponent::Kept{new HeldEffect(std::make_unique<Burst>(), HeldEffect::kOfParticles)};
    return *its;
}
const EntityHandle player_handle(player.get()), third_handle(third.get()), boss_handle(boss.get());   // not in a case, where they would count

std::string numbers(const float* from, int count) {
    std::string all;
    for (int i = 0; i < count; ++i) {
        char one[16];
        std::snprintf(one, sizeof one, " %08X", std::bit_cast<uint32_t>(from[i]));
        all += one;
    }
    return all;
}
std::string numbers(const Vector3& of) { return numbers(&of.x, 3); }
std::string number(uint32_t of) {
    char one[16];
    std::snprintf(one, sizeof one, " %08X", of);
    return one;
}
std::string who(const CEntity* one) { return one == player.get() ? " player" : one == third.get() ? " third" : " camera"; }

}  // namespace

void Plays::want_position(const Vector3& to) { said("wants" + numbers(to)); }

static float effects[3];                             // their volume, what it gains in a second, and to where
void begin_player(const uint32_t* given) {
    std::memset(lists.bytes, 0, sizeof lists.bytes);
    std::memcpy(&player->place.m_matrix, given, 64);
    std::memcpy(&player->place.m_angles, given + 16, 12);
    std::memcpy(&player->place.m_scale, given + 19, 12);
    player->place.m_known = given[22];
    player->was_turned = false;
    effects[0] = effects[2] = 0.75f, effects[1] = 0;
    new (&lists->m_player) EntityHandle(player_handle);
    new (&lists->m_first_player) EntityHandle(given[23] ? player_handle : third_handle);
    new (&lists->m_third_player) EntityHandle(third_handle);
    with_level = given[24];
    g_game->m_fusion = given[25];
    burst().m_effect->m_object.m_left_out = true;
    player->ways[size_t(Way::kLife)] = life.get();
    player->ways[size_t(Way::kModelUpdater)] = models[0].get();
    third->ways[size_t(Way::kModelUpdater)] = models[1].get();
    third->ways[size_t(Way::kAnimation)] = animation.get();
    animation->m_tree = tree.get();
    for (int i = 0; i < 2; ++i) models[i]->m_held = held[i].get(), held[i]->m_object.m_left_out = true;
    static CCameraCtrl* const at_play = new (plays.bytes) Plays;
    static const bool is_there = [] {
        camera_part->m_at_play.data_ = const_cast<CCameraCtrl**>(&at_play);
        camera_part->m_at_play.count_ = camera_part->m_at_play.room_ = 1;
        return true;
    }();
    (void)is_there;
}

std::string left_player() {
    said("effects" + numbers(effects, 3));
    const ObjectPlace& at = player->place;
    char end[64];
    std::snprintf(end, sizeof end, " %X %d hidden %d %d %d", at.m_known, player->was_turned, held[0]->m_object.m_left_out, held[1]->m_object.m_left_out, burst().m_effect->m_object.m_left_out);
    return "place" + numbers(&at.m_matrix.rows[0][0], 16) + numbers(at.m_angles) + numbers(at.m_scale) + end;
}

void begin_boss(bool there) {
    std::memset(lists.bytes, 0, sizeof lists.bytes);
    if (there) new (&lists->m_boss) EntityHandle(boss_handle);
    boss->ways[size_t(Way::kLife)] = boss_life.get();
    boss_life->m_only_reacts = false;
}
std::string left_boss() { return "boss " + std::to_string(boss_life->m_only_reacts); }

namespace msr::game {
Room<GameObject> the_game;
GameObject* g_game = the_game.get();
Room<FrameDrawing> drawing;
FrameDrawing* g_frame_drawing = [] { drawing->m_effect = PictureEffect::kBloom; return drawing.get(); }();
void choose_picture_effect(PictureEffect which) { char all[16]; std::snprintf(all, sizeof all, "effect %08X", unsigned(which)); said(all); }
EntityLists& game_entities() { return *lists.get(); }
CEntity* EntityLists::camera() { return ::camera.get(); }
CCameraComponent* game_camera(EntityLists&) { return camera_part.get(); }
void CCameraComponent::play(const StringId& name, bool at_once) { said("camera " + std::string(name.c_str()) + " " + std::to_string(at_once)); }
void CEntity::step(EntityLists&, float delta) { said("steps" + who(this) + numbers(&delta, 1)); }
void CEntity::turn(bool to_on) { said("turn" + who(this) + number(to_on)); }
void CEntity::put_at(Vector3 to, bool corrected) { said("put" + who(this) + numbers(to) + number(corrected)); }
void CEntity::face(const Vector3& angles) { said("face" + who(this) + numbers(angles)); }
void CEntity::show(bool visible) { said("show" + who(this) + number(visible)); }
CLifeComponent* life_of(const CEntity& of) { return static_cast<CLifeComponent*>(of.way(Way::kLife)); }
CAnimationComponent* animation_of(const CEntity& of) { return static_cast<CAnimationComponent*>(of.way(Way::kAnimation)); }
bool CAnimationComponent::play(const StringId& name, float seconds, uint32_t flags, int32_t frame, const CAnimatedNode* from) {
    said("plays " + std::string(name.c_str()) + numbers(&seconds, 1) + " " + std::to_string(flags) + " " + std::to_string(frame) + (from ? " 1" : " 0"));
    return true;
}
const CInventoryComponent* items_of_player() { return her_items.get(); }
float CInventoryComponent::amount(const StringId& name) const { return said("item " + std::string(name.c_str())), std::bit_cast<float>(answer("item")); }
CFXComponent* laser_show::effects_of(const CEntity* of) { return of == third.get() ? effects_part.get() : nullptr; }
CFXComponent::Kept* CFXComponent::kept(const StringId& name) {
    static bool again = false;                       // effect() asks twice
    if (!std::exchange(again, !again)) said("effect " + std::string(name.c_str()));
    return &burst();
}
void CFXComponent::enable(const StringId& name, bool on, bool restarts) { said("enables " + std::string(name.c_str()) + " " + std::to_string(on) + " " + std::to_string(restarts)); }
void CFXComponent::activate(const StringId& name, bool on, bool then_off) { said("activates " + std::string(name.c_str()) + " " + std::to_string(on) + " " + std::to_string(then_off)); }
void ParticleSystem::set_mix_color(uint32_t material, uint32_t which, const float (&color)[4]) { said("colors " + std::to_string(material) + " " + std::to_string(which) + numbers(color, 4)); }
void AnimationTree::start_again() { said("starts again"); }
Vector3 CMovementComponent::angles_along(const Vector3& way) {
    said("along" + numbers(way));
    return {3, std::bit_cast<float>(answer("side")), 3};
}
void CPlayerLifeComponent::flash(Flash how, float seconds) { said("flash" + numbers(&seconds, 1) + number(uint32_t(how))); }
void CPlayerLifeComponent::step_flash(float delta) { said("flashes" + numbers(&delta, 1)); }
void CPlayerLifeComponent::end_flash() { said("flash ends"); }
void CPlayerLifeComponent::revived() {}
bool level_is_there() { return with_level; }
void leave_out_things(int32_t pass, bool out) { said(pass == 0 && out ? "hides level" : "?"); }
void turn_world_fog(bool on) { said("fog" + number(on)); }
void set_world_fog_range(float start, float end) { said("fog's range" + numbers(&start, 1) + numbers(&end, 1)); }
void set_world_fog_color(const float (&color)[4]) { said("fog's color" + numbers(color, 4)); }
void set_picture_color(const FadeColor& color) { said("picture" + numbers(&color.r, 4)); }
void tell_renderer_of_menu(bool open) { said("menu" + number(open)); }
void rest_menu_of_play(const ObjectRef&) { said("menu rests"); }
void play_with_hud_again(const ObjectRef&) { said("HUD comes"); }
void cover_upper_screen(const ObjectRef&, const Color& color) { said("covers" + numbers(&color.r, 4)); }
bool ask_whether_to_go_on(const ObjectRef&) { return said("asks 25 1 0 1"), true; }
void GameObject::go_back_to_checkpoint() { said("goes on"); }
void GameObject::ease_speed(float to, float seconds) { said("speed" + numbers(&to, 1) + numbers(&seconds, 1)); }
void log_once(const std::string&) {}
void stop_all_sounds_of(const CEntity&) {}
void set_sound_volume(SoundGroup group, float volume, float seconds) {
    if (group != kSoundGroup0) return said("another group's volume");
    effects[1] = seconds > 0 ? (volume - effects[0]) / seconds : 0;
    if (seconds <= 0) effects[0] = volume;
    effects[2] = volume;
}
void silence_effects() { said("silences 1 1"); }
void end_muffling() { said("muffles FFFFFFFF"); }
// The rest of an effect, so that it can be made:
void PassObject::enter(SceneLayer&) {}
void PassObject::set_on(bool) {}
Attachment::~Attachment() {}
HeldEffect::~HeldEffect() {}
// The rest of a controller, so that it can be made:
CClass CCameraCtrl::s_class;
void CCameraCtrl::begin(CameraObject&) {}
void CCameraCtrl::end() {}
void CCameraCtrl::aim(float, bool) {}
void CCameraCtrl::take_field() {}
void CCameraCtrl::step(float) {}
void CCameraCtrl::jump() {}
void CCameraCtrl::ease(float) {}
// The rest of the mode, so that it can be made:
GameMode::GameMode(const char* name) : m_name(name) {}
GameMode::~GameMode() {}
void GameMode::set_up() {}
void GameMode::step(float) {}
void GameMode::enter(const String&) {}
void GameMode::leave(const String&) {}
bool GameMode::steps_while_paused() const { return false; }
void GameMode::on_start() {}
void GameMode::on_stick(float, float) {}
void GameMode::on_back() {}
void GameMode::v44() {}
IngameMode::IngameMode() : GameMode("INGAME") {}
void IngameMode::step(float) {}
void IngameMode::enter(const String&) {}
void IngameMode::leave(const String&) {}
bool IngameMode::steps_while_paused() const { return true; }
bool IngameMode::is_paused() const { return false; }
bool IngameMode::toggle_pause() { return false; }
}

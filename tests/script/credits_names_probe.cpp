// Our side of tests/script/credits_names.py, credits_scenes.py and credits_ending.py. stdin: a command to a line, its parts separated by tabs, files in hex; stdout: what each says.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/camera/metroid_camera.h"
#include "game/engine/fades.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/file/devices.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene_layers.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/menus/display_container.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_parts.h"
#include "game/reflection/class_table.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/model_file.h"
#include "game/resource/resource_manager.h"
#include "game/script/delayed_calls.h"
#include "game/script/report.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"
#include "game/tunables/world_tunables.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading_steps.h"
#include "game/world/samus_model.h"
#include "game/world/shared_animations.h"

using namespace msr;
using namespace msr::game;

namespace {
unsigned bits(float x) { return std::bit_cast<unsigned>(x); }
std::vector<text::Texts::CreditsLine> the_names;
}  // namespace

// --- the fonts' measures, made up ---
namespace msr::text {
Font::Font(const resource::FontFile* file, const SheetWithShapes*) : file_(file) { line_height_ = 13; }
uint32_t Font::width_of(char16_t c) const { return 3 + c % 9; }
uint32_t Font::bottom_of(char16_t c) const { return 11 + c % 3; }
Fonts* g_fonts;
Fonts::~Fonts() = default;
void Fonts::name(const std::string&, const Named&) {}
const Fonts::Named* Fonts::named(const std::string& name) const {
    static const std::map<std::string, Named> all{{"digital_hefty", {"", "", 2, false}}, {"digital_big", {"", "", 7, false}}, {"digital_medium", {"", "", 1, false}}};
    const auto found = all.find(name);
    return found == all.end() ? nullptr : &found->second;
}
const Font* Fonts::get(int, const std::string&) {
    static const Font font(nullptr);
    return &font;
}
}  // namespace msr::text

namespace msr::game {

// --- the scene's items, which nothing here looks at ---
struct LineItem {};
struct PictureObject {};
LineItem* put_text_on(int32_t, const text::Font&) { return new LineItem; }
void take_off(LineItem* i, int32_t) { delete i; }
PictureObject* put_picture_on(int32_t, const char*) { return new PictureObject; }
void take_off(PictureObject* i, int32_t) { delete i; }
namespace items {
void set_text(LineItem&, std::u16string_view) {}
void set_shown(LineItem&, bool) {}
void set_order(LineItem&, int32_t) {}
void set_glyphs_shown(LineItem&, int32_t) {}
void set_outline(LineItem&, uint8_t) {}
void set_blending(LineItem&, int32_t) {}
void set_place(LineItem&, const Vector2&, float, const Vector2&) {}
void set_color(LineItem&, const Color&) {}
void set_frame(PictureObject&, const SpriteFrame&) {}
void set_shown(PictureObject&, bool) {}
void set_texture(PictureObject&, const Texture&) {}
void set_order(PictureObject&, int32_t) {}
void set_blending(PictureObject&, int32_t) {}
void set_place(PictureObject&, const Vector2&, float) {}
void set_angle(PictureObject&, float) {}
void set_size(PictureObject&, const Vector2&) {}
void set_color(PictureObject&, const Color&) {}
int32_t stage_of(const PictureObject&) { return 2; }
Vector2 texture_size(const PictureObject&) { return {64, 32}; }
void set_turning(PictureObject&, float) {}
void set_smooth(PictureObject&, bool) {}
void set_shown_to(PictureObject&, int32_t) {}
void set_per_eye(PictureObject&, bool) {}
void set_beside(PictureObject&, Beside) {}
void set_second_color(PictureObject&, bool) {}
}  // namespace items

// --- the music, told ---
sound::MusicKeeper* g_music;
void play_music(const char* name, uint32_t importance, uint32_t way, float fade_out, float fade_in, uint32_t, int32_t) {
    std::printf("music %s %u %u %08x %08x\n", name, importance, way, bits(fade_out), bits(fade_in));
}
void stop_music(uint32_t importances, uint32_t how, float fade_out) {
    if (importances != sound::kAllMusic) std::abort();
    std::printf("music stops %u %08x\n", how, bits(fade_out));
}
void play_music_file(size_t, sound::Piece, uint32_t) { std::abort(); }
void play_effect_stream(const char*) { std::abort(); }
bool music_is_heard() { std::abort(); }
void end_all_streams_of_music() { std::abort(); }
void fade_all_streams_of_music(float) { std::abort(); }
void end_music_of_play() { std::abort(); }
void begin_music_of_her_end() { std::abort(); }
void ask_for_music(sound::MusicState, bool, float) { std::abort(); }
void keep_music(bool) { std::abort(); }
bool is_music_of(sound::MusicState) { std::abort(); }

// --- the fades, told ---
FadeRectangle::FadeRectangle() = default;
FadeRectangle::~FadeRectangle() = default;
void FadeRectangle::start(float, const FadeColor&, const FadeColor&) { std::abort(); }
void FadeRectangle::step(float) { std::abort(); }
ScreenFade::ScreenFade(int32_t, bool) : m_rectangle(new FadeRectangle) { m_rectangle->m_is_fading = m_is_out = false; }
ScreenFade::~ScreenFade() = default;
void tell(const ScreenFade& which, const float color[3]) {
    std::printf(" %x %08x %08x %08x", &which == &g_game->m_first_fade ? 0x75C : 0, bits(color[0]), bits(color[1]), bits(color[2]));
}
void ScreenFade::fade_out(float seconds, float alpha, const float color[3], bool holds_input) {
    std::printf("fades out %08x %08x", bits(seconds), bits(alpha)), tell(*this, color), std::printf(" %d\n", holds_input);
}
void ScreenFade::fade_in(float delay, float seconds, float alpha, const float color[3]) {
    std::printf("fades in %08x %08x %08x", bits(delay), bits(seconds), bits(alpha)), tell(*this, color), std::printf("\n");
}
void ScreenFade::begin_fade_in(float, float, const float[3]) { std::abort(); }
void ScreenFade::drop_fade_in() { std::abort(); }
void ScreenFade::step(float) { std::abort(); }
void MenuFade::fade_out(float) { std::abort(); }
void MenuFade::fade_in(float) { std::abort(); }
void MenuFade::step(float) { std::abort(); }
void TransitionFade::start() { std::abort(); }
void TransitionFade::step(float) { std::abort(); }

}  // namespace msr::game

namespace {

void show(float x) { std::printf(" %08x", bits(x)); }

void show_widget(const CDisplayObject& w) {
    const Placement& own = w.m_own;
    std::printf("%08x %08x", unsigned(own.m_across), unsigned(own.m_down));
    for (const float x : {own.m_position.x, own.m_position.y, own.m_angle, own.m_size.x, own.m_size.y, own.m_scale.x, own.m_scale.y, own.m_depth, own.m_color.r, own.m_color.g, own.m_color.r, own.m_color.g,
                          own.m_color.b, own.m_color.a})
        show(x);
    std::printf(" %08x %02x%02x", unsigned(own.m_stage), own.m_enabled, own.m_visible);
}

void show_label(const CLabel& w) {
    show_widget(w);
    std::printf(" %u %d %d %d %s ", unsigned(w.m_order), w.m_layout.m_align, w.m_autosize, w.m_centered, w.m_font_name.c_str());
    for (const char16_t c : w.m_text) std::printf("%02x%02x", c & 0xFF, c >> 8);
}

void show_mode(const CreditsMode& mode, bool all_of_it) {
    std::printf("mode");
    for (const float x : {mode.m_seconds_left, mode.m_skip_seconds, mode.m_seconds, mode.m_cover_seconds}) show(x);
    std::printf(" %d %u %d %d%d%d%d%d%d%d%d%d%d%d\n", mode.m_scene, mode.m_next, mode.m_last ? int(mode.m_last - mode.m_lines.data()) : -1, mode.m_hears_stick, mode.m_hears_back, mode.m_is_over, mode.mDD,
                mode.m_can_be_skipped, mode.m_has_music, mode.m_names_are_over, mode.m_cover_comes, mode.m_cover_goes, mode.m_end_was_told, mode.m_shows_skip);
    std::printf("cover "), show_widget(*mode.m_cover), std::printf("\n");
    for (const CSprite* const each : {mode.m_background, mode.m_logo})
        if (each) std::printf("picture "), show_widget(*each), std::printf(" %d\n", int(each->m_blending));
    if (const auto* const skip = static_cast<const CLabel*>(static_cast<const CDisplayObject*>(mode.m_skip_text.get()))) std::printf("skip "), show_label(*skip), std::printf("\n");
    int number = 0;
    for (const CreditsMode::Line& line : mode.m_lines) {
        const int its = number++;
        if (!all_of_it && !line.m_text->m_own.m_visible) continue;
        std::printf("%d %d%d%d %08x ", its, line.m_title, line.m_after_end, line.m_subtitle, bits(line.m_stop));
        show_label(*line.m_text), std::printf(" | "), show_label(*line.m_shadow), std::printf("\n");
    }
    ScenarioRequest& asked = g_game->m_request;
    if (asked.m_asked || g_game->m_mode_is_asked_for) {
        std::printf("asked [");
        if (asked.m_asked) std::printf("'%s', '%s', '%s'", asked.m_level.c_str(), asked.m_scenario.c_str(), asked.m_start_point.c_str());
        std::printf("] %d '%s'\n", asked.m_fade_in, g_game->m_mode_asked_for.c_str());
    }
    asked.m_asked = g_game->m_mode_is_asked_for = false;
}

std::string from_hex(const std::string& hex) {
    std::string text;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) text += static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16));
    return text;
}

std::map<std::string, std::string> camera_files;
std::vector<std::string> actors_read;

// An actor file without a part.
std::vector<uint8_t> empty_actor() {
    MemoryStream to;
    const auto put = [&to](auto value) { to.write(&value, sizeof value); };
    const auto text = [&to](const char* what) { to.write(what, static_cast<uint32_t>(std::string(what).size() + 1)); };
    text("MSAD123"), text("actor"), text("");
    put(uint8_t{0});
    for (int i = 0; i < 9; ++i) put(0.0f);
    put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
    for (const uint8_t each : {1, 0, 0}) put(each);
    text("Weapons"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{0});
    std::vector<uint8_t> data(to.size());
    to.move_to(0), to.read(data.data(), to.size());
    return data;
}

// The player's copy, which has the names, the cameras' files and the actors'.
struct NamesFile : file::File {
    std::vector<uint8_t> all = std::vector<uint8_t>(8);
    data::Bytes bytes() const override { return all; }
};
struct Copy : file::Device {
    Copy() : Device(StringId("copy")) {}
    bool open() override { return true; }
    void close() override {}
    bool is_open() const override { return true; }
    file::Status info(const StringId&, file::Info*) override { std::abort(); }
    file::Status open_file(const StringId& path, file::FilePtr* out) override {
        auto its = std::make_unique<NamesFile>();
        const std::string asked = path.c_str();
        if (const auto camera = camera_files.find(asked); camera != camera_files.end()) return its->all.assign(camera->second.begin(), camera->second.end()), *out = std::move(its), file::Status::Ok;
        if (asked == "gone" || asked.ends_with(".bccam")) return file::Status::NotFound;
        if (asked.ends_with(".bmsad")) return its->all = empty_actor(), actors_read.push_back(asked), *out = std::move(its), file::Status::Ok;
        bool is_over = false;
        for (size_t i = 0; i < the_names.size(); ++i) {
            const auto& [text, after_end, title, subtitle] = the_names[i];
            const std::string key = after_end && !is_over ? "CREDIT_END" : (title ? "CREDIT_TITLE_" : subtitle ? "CREDIT_SUBTITLE_" : "CREDIT_") + std::to_string(i);
            is_over |= after_end;
            its->all.insert(its->all.end(), key.c_str(), key.c_str() + key.size() + 1);
            for (size_t c = 0; c <= text.size(); ++c) its->all.push_back(uint8_t(text.c_str()[c])), its->all.push_back(uint8_t(text.c_str()[c] >> 8));
        }
        return *out = std::move(its), file::Status::Ok;
    }
};

// --- the actors of the scenes, whose parts say what was done to them ---

constexpr const char* kParts[] = {"C01_BodyHelmet_Ch", "C01_Head_Ch", "C01_Missile_Ch", "C01_MuzzleClosed_Ch", "C01_MuzzleOpened_Ch", "C01_SuperMissile_Ch", "body", "tail"};
resource::ModelMaterial cannon;

struct Told {
    int seen = -1;
    std::vector<float> moved;
};
std::map<const CEntity*, Told> told;

template <class Base>
struct Shown : Base {
    void step(float delta) override {
        if (!this->entity->way(Way::kAnimation)) told[this->entity].moved.push_back(delta);
    }
    void set_visible(bool visible) override { told[this->entity].seen = visible; }
};
// One part of a tree that takes every action, tells of it and knows how far it is.
struct Body : CAnimatedNode {
    void play(float seconds, const Action& action, uint32_t flags) override { std::printf("plays %s %08x %x\n", action.name.c_str(), bits(seconds), flags); }
};
std::vector<std::pair<std::string, float>> lengths;  // of the actions, in seconds
struct Plays : CAnimationComponent {
    Plays() {
        static const AnimationTreeFile none(StringId("none"));
        static AnimationTreeFile::Part whole;
        whole.name = StringId("Whole");
        m_tree = new AnimationTree(none);
        auto* const body = new Body;
        body->m_tree = m_tree, body->m_part = &whole, body->m_runs = true, body->m_playing.m30 = body;
        auto named = std::make_unique<AnimationTree::Named>();
        named->name = StringId("FullBody"), named->nodes.push_back(body);
        m_tree->m_named.push_back(std::move(named)), m_tree->m_animated.push_back(body);
        m_actions = new ActionGroup(StringId("Default"));
        auto* const set = new ActionSet(whole.name, int32_t(lengths.size()), m_actions);
        m_actions->sets.add(whole.name, set);
        for (const auto& [name, seconds] : lengths) {
            auto* const action = new Action(1);
            action->name = StringId(name.c_str()), action->seconds = seconds, action->set = set;
            set->actions.add(action->name, action);
        }
    }
    void step(float delta) override {
        told[entity].moved.push_back(delta);
        m_tree->m_entity = entity;
        for (CAnimatedNode* const each : m_tree->m_animated) each->m_playing.m10 += delta;
    }
};

HeldModel* made_up_model() {
    auto* const object = new ModelObject;
    for (const char* const each : kParts) object->m_ids.push_back({StringId(each)});
    cannon.name = "MP_SamusMtl00_31";
    Material& its = object->m_materials.emplace_back();
    its.m_from = &cannon;
    for (int which = 0; which < 3; ++which) its.m_mix[which] = object->m_mix[0][which];
    std::fill_n(object->m_mix[0][0], 4, 0.25f);
    auto* const held = new HeldModel;
    held->m_object.m_item->m_drawn = object;
    return held;
}

void add(CEntity& entity, Way way, CComponent* part) {
    part->entity = &entity;
    entity.parts.append(part);
    entity.ways[size_t(way)] = part;
}

// By the actor's name: s, a model of Samus's; m, one of several; p, one without a model; n, no such part. With an x at its end it has no actions, and then only its model's part steps.
void give_parts(const std::string& name, CEntity& entity) {
    CModelUpdaterComponent* model = nullptr;
    if (name[0] == 's') model = new Shown<CSamusModelUpdaterComponent>;
    if (name[0] == 'm') model = new Shown<CMultiModelUpdaterComponent>;
    if (name[0] == 'p') model = new Shown<CModelUpdaterComponent>;
    if (model && name[0] != 'p') model->m_held = made_up_model();
    if (name == "samusrewards")                      // neither head nor helmet, until one is shown
        for (const char* const each : {"C01_BodyHelmet_Ch", "C01_Head_Ch"}) model->show_part(StringId(each), false);
    if (model) add(entity, Way::kModelUpdater, model);
    if (name.back() != 'x') {
        auto* const plays = new Plays;
        plays->m_tree->m_entity = &entity;
        add(entity, Way::kAnimation, plays);
    }
    entity.waits_for_group = false;
    told[&entity].seen = 0;                          // it was hidden before it had a part
}

struct Moves : CMetroidCameraCtrl {
    Moves(int i, bool over, bool metroid) : number(i), is_metroid(metroid), ends(over) {}
    const CClass* get_class() const override { return is_metroid ? &CMetroidCameraCtrl::s_class : &CCameraCtrl::s_class; }
    void begin(CameraObject&) override { std::printf("camera %d gets it\n", number); }
    void end() override { std::printf("camera %d loses it\n", number); }
    bool is_over() const override { return ends; }
    int number;
    bool is_metroid, ends;
};

struct SteppedCamera : CCameraComponent {
    void step(float delta) override { std::printf("camera steps %08x\n", bits(delta)); }
};
struct Filmed : CAnimatedCameraCtrl {
    void begin(CameraObject&) override {
        static CameraObject other;                   // it moves none that is looked at
        other.m_object.m_view->make_matrices();
        m_camera = &other;
    }
};
CAnimatedCameraCtrl* filmed = nullptr;

CEntity* camera_entity = nullptr;
void make_camera() {
    if (!camera_entity) {
        camera_entity = new CEntity;                 // it stays to the end
        camera_entity->ways[size_t(Way::kCamera)] = new SteppedCamera;
        game_entities().m_waiting.push_back(camera_entity);
    }
    CCameraComponent& its = *game_camera(game_entities());
    its.m_camera = new CameraObject;
    its.m_camera->m_object.m_view->make_matrices();
    its.m_camera->m_object.m_view->m_width_by_height = 5.0f / 3;
    its.m_at_play.clear();
    its.m_controllers.clear();
    filmed = new Filmed;
    filmed->m_name = StringId("ANIMATED"), filmed->m_part = &its;
    its.m_controllers.append(filmed);
}

void say(const Vector3& v) { show(v.x), show(v.y), show(v.z); }
void say(const Matrix& m) {
    for (const auto& row : m.rows)
        for (const float x : row) show(x);
}

void show_scenes(const CreditsScenes& all) {
    for (const CreditsScenes::Scene& each : all.m_scenes) {
        std::printf("scene");
        for (const Vector3& v : {each.m_eye, each.m_ahead, each.m_up, each.m_right}) say(v);
        std::printf(" %s", each.m_look.c_str());
        for (const float x : {each.m_distance, each.m_most_aside, each.m_most_up, each.m_seconds, each.m_field, each.m_roll}) show(x);
        std::puts("");
        for (const CreditsScenes::Actor& one : each.m_actors) {
            std::printf("actor %s,%s,%s,%s,%s,%s", one.m_name.c_str(), one.m_file.c_str(), one.m_action.c_str(), one.m_model.c_str(), one.m_weapon.c_str(), one.m_hidden_parts.c_str());
            say(one.m_gun_color), std::puts("");
        }
    }
}

void show_play(const CreditsMode& mode) {
    const CreditsScenes& all = mode.m_scenes;
    const auto stem = [](const std::string& path) { return path.substr(path.rfind('/') + 1, path.size() - path.rfind('/') - 7); };
    std::ranges::sort(actors_read, {}, [&stem](const std::string& path) { return stem(path) + " " + path; });
    for (const std::string& each : actors_read) std::printf("reads %s %s\n", stem(each).c_str(), each.c_str());
    actors_read.clear();
    std::printf("clock %d", mode.m_scene);
    for (const float x : {mode.m_first_wait, mode.m_scene_seconds, mode.m_cover_seconds}) show(x);
    std::printf(" %d%d", mode.m_cover_comes, mode.m_cover_goes), show(mode.m_cover->m_own.m_color.a);
    std::printf("\nturned"), say(all.m_turned);
    SceneCamera& camera = game_camera(game_entities())->m_camera->m_object;
    const CameraView& v = *camera.m_view;
    std::printf("\neye"), say(camera.place());
    for (const float x : {v.m44, v.m_height_at_1, v.m_width_at_1, v.m_field, v.m_field_down, v.m_scale, v.m_nearest, v.m_roll, v.m_width_by_height, v.m_distance}) show(x);
    for (const Vector3& each : {v.m_eye, v.m_ahead, v.m_up, v.m_right, v.m_target}) say(each);
    show(g_drawer->m_slanted_view), std::puts("");
    std::map<std::string, std::vector<float>*> moved;
    for (const auto& [name, entity] : all.m_made) moved[name.c_str()] = &told[entity].moved;
    for (const CEntity* const each : all.m_shown) {
        std::string name;
        for (const auto& [its, entity] : all.m_made)
            if (entity == each) name = its.c_str();
        // One without a model has nothing that would say it is shown.
        std::printf("%s %d", name.c_str(), name[0] == 'n' ? 1 : told[each].seen), say(each->place.m_matrix);
        if (auto* const model = static_cast<const CModelUpdaterComponent*>(each->way(Way::kModelUpdater)); model && model->m_held) {
            const ModelInPass& held = model->m_held->m_object;
            std::printf(" %d ", !held.m_can_be_unseen | held.m_shown << 1);
            for (const ObjectMeshId& part : held.m_item->model()->m_ids) std::printf("%d", part.m_shown);
            for (int c = 0; c < 4; ++c) show(held.m_item->model()->m_materials[0].m_mix[0][c]);
        }
        std::puts("");
    }
    for (const auto& [name, by] : moved) {
        if (by->empty()) continue;
        std::printf("moved %s", name.c_str());
        for (const float x : *by) show(x);
        std::puts(""), by->clear();
    }
}

// The end: which picture, how far it is, its three lines, who is in it and what films it.
void show_ending(const CreditsMode& mode) {
    uint32_t unlocked = 0;
    const bool there = g_game->m_profile_board.get_bits(StringId("SETTINGS").hash(), StringId("SuitsUnlocked"), &unlocked);
    std::printf("ending %d%d%d%d%d %d%d %d%d%d %d", mode.m_shows_time, mode.m_as_hard, mode.m_as_fusion, mode.m_as_zero, mode.m_without_helmet, mode.m_hard_asked, mode.m_fusion_asked, mode.m_shows_picture,
                mode.m_names_are_over, mode.m_goes_to_picture, int16_t(mode.m_picture));
    show(mode.m_time), show(mode.m_seconds_left);
    if (mode.m_picture_step) std::printf(" %d", mode.m_letters), show(mode.m_picture_seconds);
    std::printf(" step %d scene %d unlocked %d %x cover", mode.m_picture_step, mode.m_scene, there, unlocked), show(mode.m_cover ? mode.m_cover->m_own.m_color.a : -1), std::puts("");
    for (const CLabel* const each : {mode.m_clear_time, mode.m_time_text, mode.m_see_you})
        if (each) std::printf("line "), show_label(*each), std::printf(" %d %d\n", each->m_glyphs, each->m_glyphs_shown);
    if (mode.m_picture_step) {
        std::string alone = "nobody";
        for (const auto& [name, entity] : mode.m_scenes.m_made)
            if (entity == mode.m_scenes.m_alone) alone = name.c_str();
        std::printf("alone %s\n", alone.c_str());
    }
    if (filmed->m_file.empty()) return;
    std::printf("filmed %s %d%d%d%d%d", filmed->m_file.c_str(), filmed->m_by_hand, !filmed->m_goes_there, filmed->m_exit_keeps_place, filmed->m_loops, filmed->m_next_eases);
    for (const float x : {filmed->m_exit_time, filmed->m_enter_time, filmed->m_duration}) show(x);
    std::puts("");
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    build_classes();
    CLowerScreenMenu::s_stays_out_of_unported_states = false;   // that it is asked to go back is what is compared
    lua::hooks.print = [](const char* text) { std::printf("%s", text); };
    script::on_report = [](const script::Report& report) {
        if (report.kind == script::Report::kCallFailed) std::printf("call error: %s\n", report.detail.c_str());
    };
    InputDevices devices;
    g_input_devices = &devices;
    static GameClock clock;
    g_clock = &clock;
    g_input_queue = new InputQueue;
    g_frame_drawing = new FrameDrawing;
    g_frame_drawing->m_scene = new Scene;
    text::g_fonts = new text::Fonts(nullptr);
    static file::Files files;
    file::Device* const copy = files.devices.add(std::make_unique<Copy>());
    files.devices.set_default(StringId("copy"));
    file::PackDevice no_packs(StringId("packs"), copy);
    files.manager = std::make_unique<file::PackManager>(&no_packs);
    static ActorClasses classes(files.devices);
    const auto resources = resource::start_resources(&files.devices);
    resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
    static SharedAnimations animations(*resources);
    g_shared_animations = &animations;
    script::DelayedCalls delayed;
    script::g_delayed_calls = &delayed;
    std::map<std::string, std::string> cartridge;
    std::unique_ptr<script::ScriptHost> host;
    CreditsMode* mode = nullptr;
    int cameras_made = 0;
    std::map<std::string, std::string> camera_names;
    std::string level, scenario;
    for (std::string line; std::getline(std::cin, line);) {
        std::vector<std::string> part;
        for (size_t at = 0; at <= line.size();) {
            const size_t end = std::min(line.find('\t', at), line.size());
            part.push_back(line.substr(at, end - at)), at = end + 1;
        }
        const std::string& what = part[0];
        const auto number = [&part](size_t i) { return std::stoi(part[i]); };
        const auto run = [&](const std::string& path) { std::printf("ran %d\n", host->run_file(path, nullptr, true)); };
        if (what == "file") {
            cartridge[part[1]] = from_hex(part[2]);
        } else if (what == "new") {
            crt::seed_random(1);
            lua::g_state = lua::new_state();
            lua::open_libraries(lua::g_state);
            script::add_game_to_scripts(lua::g_state);
            const auto read_file = [&cartridge](const std::string& path, std::string* data) {
                const auto found = cartridge.find(path);
                std::printf("opens %s\n", path.c_str());
                if (found == cartridge.end()) return false;
                *data = found->second;
                return true;
            };
            host = std::make_unique<script::ScriptHost>(read_file);
            script::g_script_host = host.get();
            g_drawer = new Drawer;                   // the menus' cameras ask it how far they see
            g_menus = new MenuManager(read_file);
            g_game = new GameObject;
            begin_level_loading(files);
            GameObject::s_modes.assign({new CreditsMode, new MainMenuMode});
            mode = static_cast<CreditsMode*>(GameObject::s_modes[0]);
        } else if (what == "start") {
            g_menus->start();
        } else if (what == "run") {
            run(part[1]);
        } else if (what == "credits") {
            *mode = CreditsMode();
            g_game->m_mode_asked_for = String();
            level = part[1], scenario = part[2];
            std::istringstream colors(part[3]);
            CTunableCredits& to = CTunableCredits::s_tunable;
            for (Vector3* const each : {&to.title_color, &to.subtitle_color, &to.entry_color}) colors >> each->x >> each->y >> each->z;
            to.diorama_fade_out_time = std::stof(part[4]);
            the_names.clear();
            for (size_t i = 6; i + 1 < part.size(); i += 2) {
                const std::string bytes = from_hex(part[i]);
                std::u16string name;
                for (size_t at = 0; at + 1 < bytes.size(); at += 2) name += char16_t(uint8_t(bytes[at]) | uint8_t(bytes[at + 1]) << 8);
                the_names.push_back({name, part[i + 1][0] == '1', part[i + 1][1] == '1', part[i + 1][2] == '1'});
            }
            delete text::g_texts;
            text::g_texts = new text::Texts(&files.devices);
            text::g_texts->use(number(5) ? text::kFrench : text::kEnglish);
        } else if (what == "credits_enter") {
            const bool at_end = number(1);
            mode->mDD = at_end, mode->m_can_be_skipped = number(2), mode->m_shows_picture = false;
            mode->enter(String(at_end ? "INGAME" : "MAINMENU"));
            if (at_end) mode->m_level_before = StringId(level.c_str()), mode->m_scenario_before = StringId(scenario.c_str());
            show_mode(*mode, true);
        } else if (what == "credits_leave") {
            mode->leave(String("INGAME"));
            int left = 0;
            for (const WidgetNode* n = g_menus->m_root->m_children.m_first; n; n = n->m_next) {
                const std::string name = n->m_widget->m_name.c_str();
                left += name.starts_with("Header") || name == "BACKGROUND" || name == "Background_Lower" || name == "Logo_Lower" || name == "PressStartToSkip";
            }
            std::printf("left %d\n", left);
        } else if (what == "credits_step") {
            const int count = number(1);
            const bool all_of_it = part.size() > 3 && number(3);
            for (int i = 0; i < count; ++i) {
                CLowerScreenMenu menu;               // the main menu's, as it is while the credits go by over it
                menu.m_back.m_colors = kHintButton;
                ObjectRef& its = static_cast<MainMenuMode*>(GameObject::s_modes[1])->m_menu;
                its = ObjectRef(&menu);
                mode->step(std::stof(part[2]));
                if (menu.m_is_changing && menu.m_next_state == 23) std::printf("the menu's way back\n");
                its = ObjectRef();
                g_menus->bring_up_to_date(false);
                show_mode(*mode, all_of_it && i == count - 1);
            }
        } else if (what == "credits_start") {
            mode->on_start();
            show_mode(*mode, false);
        } else if (what == "credits_stop") {
            if (mode->m_last) mode->m_last->m_stop = std::stof(part[1]);
        } else if (what == "credits_cover") {
            mode->m_cover_comes = true, mode->m_cover_goes = false, mode->m_cover_seconds = 0;
        } else if (what == "credits_script") {
            g_game->m_was_finished_before = number(1);
            cartridge["s.lc"] = from_hex(part[2]);
            run("s.lua");
            std::printf("asks %d '%s' %d%d%d\n", g_game->m_mode_is_asked_for, g_game->m_mode_asked_for.c_str(), mode->mDD, mode->m_can_be_skipped, mode->m_shows_picture);
            g_game->m_mode_is_asked_for = false;
        } else if (what == "credits_finish") {
            static struct : file::Storage {
                file::Status read(const std::string&, std::vector<uint8_t>*) override { return file::Status::NotFound; }
                file::Status size(const std::string&, uint64_t*) override { return file::Status::NotFound; }
                file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
            } nowhere;
            saving().keep_in(&nowhere);
            g_game->m_profile = String("profile0");
            cartridge["s.lc"] = from_hex(part[1]);
            run("s.lua");
            const auto said = [](const char* name) {
                bool value = false;
                return g_game->m_profile_board.get(StringId("SETTINGS").hash(), StringId(name), &value) ? int(value) : -1;
            };
            std::printf("asks %d '%s' %d %d %d [%s]\n", g_game->m_mode_is_asked_for, g_game->m_mode_asked_for.c_str(), g_game->m_was_finished_before, said("GAME_COMPLETED"), said("CreditsNotSeenAfterUnlocked"),
                        saving().is_going_on() ? "1" : "");
            g_game->m_mode_is_asked_for = false;
        } else if (what == "scene_set_up") {
            CTunableCredits& to = CTunableCredits::s_tunable;
            to.first_diorama_delay = std::stof(part[1]), to.diorama_fade_in_time = std::stof(part[2]), to.diorama_fade_out_time = std::stof(part[3]);
            camera_files.clear(), told.clear();
            make_camera();
            g_drawer->m_slanted_view = 1;
            for (size_t i = 4; i < part.size(); ++i) game_camera(game_entities())->m_at_play.append(new Moves(int(i) - 4, number(i) >> 1, number(i) & 1));
        } else if (what == "scene_camera") {
            const std::string name = part[1] + "/" + std::to_string(++cameras_made);   // ours keeps what it read, so each has a name of its own
            camera_files[name] = from_hex(part[2]), camera_names[part[1]] = name;
        } else if (what == "scene_said") {
            std::string text = from_hex(part[1]);
            for (const auto& [given, name] : camera_names)
                if (const size_t at = text.find("'" + given + "'"); at != std::string::npos) text.replace(at + 1, given.size(), name);
            cartridge["s.lc"] = text;
            run("s.lua");
            show_scenes(mode->m_scenes);
        } else if (what == "scene_step") {
            PadStatus& status = devices.m_pad.m_status;
            status.m_x = int16_t(number(3)), status.m_y = int16_t(number(4));
            if (mode->m_scene < 0 && mode->m_scenes.m_made.empty()) {
                mode->m_scenes.begin();              // what the mode does in its first step, so that they have their parts by then
                for (const auto& [name, entity] : mode->m_scenes.m_made) give_parts(name.c_str(), *entity);
            }
            for (int i = 0; i < number(1); ++i) {
                mode->step(std::stof(part[2]));
                g_menus->bring_up_to_date(false);
                show_play(*mode);
            }
        } else if (what == "ending_set_up") {
            CTunableCredits& to = CTunableCredits::s_tunable;
            std::istringstream numbers(part[1]);
            numbers >> to.time_between_letters >> to.fade_time >> to.time_to_fade >> to.wait_time_to_fall >> to.zero_suit_time >> to.no_shield_suit_time >> to.time_to_press_start_to_skip >> g_game->m_time_played;
            g_game->m_hard = number(2), g_game->m_fusion = number(3);
            text::g_texts->start(text::kEnglish);        // without the lines' texts: their keys come out as themselves
            ScreenFade& fade = g_game->m_first_fade;
            fade.m_is_out = fade.m_fade_in_waits = fade.m_rectangle->m_is_fading = false;
            Blackboard& board = g_game->m_profile_board;
            board.lock(false), board.clear();
            if (number(4) >= 0) board.set_bits(StringId("SETTINGS").hash(), StringId("SuitsUnlocked"), uint32_t(number(4)));
            board.lock(number(5));
            lengths.clear();
            std::istringstream actions(part[6]);
            for (std::string name; actions >> name;) actions >> lengths.emplace_back(name, 0.0f).second;
        } else if (what == "ending_enter") {
            if (number(2) >= 0) mode->m_picture = uint16_t(number(2));
            mode->mDD = number(1);
            mode->enter(String(number(1) ? "INGAME" : "MAINMENU"));
            show_ending(*mode);
        } else if (what == "ending_step") {
            PadStatus& status = devices.m_pad.m_status;
            status.m_x = status.m_y = int16_t(number(3));
            if (mode->m_scene < 0 && mode->mDD) {
                mode->m_scenes.begin();
                for (const auto& [name, entity] : mode->m_scenes.m_made) give_parts(name.c_str(), *entity);
            }
            for (int i = 0; i < number(1); ++i) {
                status.m_pressed = i == number(1) - 1 && number(4) ? 1 : 0;
                mode->step(std::stof(part[2]));
                g_menus->bring_up_to_date(false);
                if (mode->mDD) show_play(*mode);
                show_ending(*mode);
                for (const auto& [name, entity] : mode->m_scenes.m_made) {
                    if (std::string(name.c_str()).find("rewards") == std::string::npos) continue;
                    std::printf("%s %d ", name.c_str(), told[entity].seen);
                    const auto* const model = static_cast<const CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
                    for (const ObjectMeshId& each : model->m_held->m_object.m_item->model()->m_ids) std::printf("%d", each.m_shown);
                    std::puts("");
                }
            }
            status.m_pressed = 0;
        } else if (what == "ending_fade") {
            ScreenFade& fade = g_game->m_first_fade;
            fade.m_is_out = number(1), fade.m_fade_in_waits = number(2), fade.m_rectangle->m_is_fading = number(3);
        } else if (what == "ending_start") {
            mode->on_start();
            show_ending(*mode);
        } else if (what == "ending_leave") {
            mode->leave(String("INGAME"));
            show_ending(*mode);
        } else if (what == "scene_leave") {
            const auto made = mode->m_scenes.m_made;
            mode->leave(String("INGAME"));
            std::printf("left %zu %d\n", mode->m_scenes.m_made.size() + game_entities().m_going.size(), mode->m_scenes.count());
        } else if (what == "credits_loading") {
            g_game->m_scenario_is_loading = number(1);
        }
        if (lua::g_state && what != "file") std::printf("stack %d\n", lua_gettop(lua::g_state));
    }
    return 0;
}

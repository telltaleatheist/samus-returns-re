// Our side of tests/world/model_component.py and callbacks.py. stdin: a command to a line; stdout: what an entity's model part and its model are then.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/camera/camera_presets.h"
#include "game/data/file_reader.h"
#include "game/engine/fades.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/texture_pool.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_class.h"
#include "game/world/actor_class_parts.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/callbacks_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/gamma_ai.h"
#include "game/world/input_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/model_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_music.h"
#include "game/world/surrounding_sounds.h"
#include "game/world/samus_model.h"
#include "../audio/asked_music.h"

#include "printing_cartridge.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kFiles[] = {"actors/one/models/one.bcmdl", "actors/one/models/two.bcmdl", "actors/one/models/one.bcskla"};

// In the order of their names.
const std::set<std::string>& suit_files() {
    static const std::set<std::string> all = [] {
        std::set<std::string> made;
        for (const std::string who : {"samus", "morphball"})
            for (const std::string fusion : {"", "fusion"})
                for (const char* const suit : {"power", "varia", "gravity"}) made.insert("actors/characters/" + who + fusion + "/models/" + who + fusion.substr(0, 1) + suit + ".bcmdl");
        return made;
    }();
    return all;
}

unsigned bits(float value) { return std::bit_cast<uint32_t>(value); }

void say(const void* from, size_t bytes) {
    for (size_t i = 0; i < bytes; i += 4) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t*>(from) + i, 4);
        std::printf("%08x", word);
    }
}

// The entity's audio part: it writes down what it is asked for.
struct Sounds : EntitySounds {
    uint32_t plays = 0;
    uint32_t play(const SoundAsked& a) override {
        std::printf("plays %d %s %s %s", a.type, a.sound.c_str(), a.joint.c_str(), a.group.c_str());
        for (const float each : {a.volume, a.nearest, a.farthest, a.pitch, a.fade_in, a.fade_out}) std::printf(" %08x", bits(each));
        std::printf(" %d %d %d\n", a.loops, a.stops_with_action, a.stops_with_entity);
        return plays;
    }
    void stop(const StringId& sound, float fade_out, float after) override { std::printf("ends %s %08x %08x\n", sound.c_str(), bits(fade_out), bits(after)); }
    void stop_later(uint32_t which, float fade_out, float seconds) override { std::printf("stops %u %08x %08x\n", which, bits(fade_out), bits(seconds)); }
};

struct There {
    ~There() { entity.parts.clear(), entity.actor_class = nullptr; }
    CCharClass kind;
    CInventoryComponent bag;
    Sounds sounds;
    CCallbacksComponent callbacks;
    CEntity entity;
    AnimationTreeFile file{StringId("")};
    ActionGroup group{StringId("")};
    ActionSet set{StringId(""), 1, &group};
    Action action{1};
    CSkeletalAnimationNode node;
    CAnimationComponent animation;
    CCharClassModelUpdaterComponent settings;
    std::unique_ptr<CModelUpdaterComponent> part;
};

void show_suit(const CModelUpdaterComponent* part) {
    if (const auto* const its = dynamic_cast<const CSamusModelUpdaterComponent*>(part))
        std::printf("alias %s gun %08x follows %d corners %d has %08x\n", its->alias(), its->m_gun.hash(), its->m_follows_suit, its->m_corner_lights, its->m_held ? its->m_held->m_file->name() : 0);
}

void show(There& there, There* other, resource::ResourceManager& resources) {
    std::printf("uses");
    for (const char* const name : kFiles) {
        const resource::Resource* const one = resources.find(StringId(name).hash());
        one ? std::printf(" %d", one->uses()) : std::printf(" -");
    }
    std::puts("");
    if (other) {
        std::printf("suits");
        for (const std::string& name : suit_files()) {
            const resource::Resource* const one = resources.find(StringId(name.c_str()).hash());
            one ? std::printf(" %d", one->uses()) : std::printf(" -");
        }
        std::puts("");
    }
    if (!there.part) return;
    if (other) show_suit(there.part.get()), show_suit(other->part.get());
    const CModelUpdaterComponent& p = *there.part;
    std::printf("part %08x %08x %d %d %d %08x%08x%08x %08x ", unsigned(p.m_pass), bits(p.m_floor), p.m_seen_at != 0, p.m_in_view, p.m_visible, bits(p.m_shakes_for), bits(p.m_shakes_by),
                bits(p.m_since_shake), p.m_root.hash());
    say(&p.m_place_offset, 12), say(&p.m_angle_offset, 12);
    std::printf(" %d hidden %d place %u ", p.m_steps_at_once, p.is_out_of_view(), there.entity.place.m_known);
    say(&there.entity.place.m_matrix, 64), say(&there.entity.place.m_angles, 12), say(&there.entity.place.m_scale, 12);
    std::puts("");
    if (!p.m_held) return;
    const ModelInPass& t = p.m_held->m_object;
    const DrawnModel& item = *t.m_item;
    std::printf("held %u on %d shown %d %d moved %d settled %d %d around ", p.m_held->m_marks >> 12 & 0xF, t.m_on, t.m_shown, item.m_shown, t.m_moved, item.m_settled, item.m_with_scene);
    say(&t.m_bounds.m_radius, 16);
    std::printf(" item ");
    say(&item.m_bounds.m_radius, 16);
    std::printf(" ");
    say(&item.m_place.m_matrix, 64);
    std::printf("\nparts");
    for (const ObjectMeshId& id : item.model()->m_ids) std::printf(" %08x:%d", id.m_name.hash(), id.m_shown);
    std::printf("\njoints");
    for (const Joint& joint : item.model()->m_skeleton->m_joints) std::printf(" "), say(&joint.m_in_model, 64);
    std::puts("");
}

// The colors that its materials have been given, where each finds its own, and those that change.
void show_colors(const DrawnModel& item) {
    const ModelObject& model = *item.model();
    std::printf("colors ");
    say(model.m_mix, sizeof model.m_mix);
    std::printf("\nmaterials");
    for (const Material& one : model.m_materials) {
        for (uint32_t i = 0; i < 3; ++i) {
            const float* const at = one.m_mix[i];
            const auto place = size_t((reinterpret_cast<const char*>(at) - reinterpret_cast<const char*>(model.m_mix)));
            at == one.m_from->colors.mix[i] ? std::printf(" file") : place < sizeof model.m_mix ? std::printf(" %zu", place) : std::printf(" moved");
            for (const uint8_t byte : one.m_mix_bytes[i]) std::printf("%02x", byte);
        }
    }
    std::printf("\nchanges");
    for (uint32_t i = 0; i < item.m_change_count; ++i) std::printf(" "), say(&item.m_changes[i], sizeof(MixChange));
    std::printf("\ntimes");
    for (const auto& each : model.m_material_animations) each ? std::printf(" %08x", std::bit_cast<uint32_t>(each->m_time)) : std::printf(" none");
    std::puts("");
}

}  // namespace

// A preset that says that it shakes the camera, and which way.
struct Shake : CCameraFX {
    static inline bool says_end = false;             // else it begins anew
    void forget_direction() override { if (says_end) std::printf("stops shaking %s\n", id.c_str()); }
    void start() override { std::printf("shakes %s %08x %08x %08x\n", id.c_str(), bits(direction.x), bits(direction.y), bits(direction.z)); }
};
void add_preset(const char* name) { g_camera_presets.push_back(new Shake), g_camera_presets.back()->id = StringId(name); }
CAnimatedCameraCtrl file_of_camera;

// The AI that a camera's file asks: what a Gamma finds before it is given.
CGammaAIComponent::Climb found_by_gamma{};
float off_wall = 0;
CGammaAIComponent gamma_ai;
CManicMinerBotAIComponent diggernaut_ai;

// Whose buttons the Diggernaut's camera takes: the player's.
struct Player {
    CEntity entity;
    CInputComponent input;
    Player() {
        input.entity = &entity;
        entity.on = true, entity.waits_for_group = false;
        entity.ways[size_t(Way::kInput)] = &input;
    }
};

void show_file_of_camera(CEntity& around) {
    if (file_of_camera.m_file.empty()) return;
    std::printf("camera %s around %s\n", file_of_camera.m_file.c_str(), file_of_camera.m_around.get() == &around ? "it" : "another");
    static Player* const her = new Player;           // stays to the end
    const EntityHandle before = game_entities().m_player;
    game_entities().m_player = EntityHandle(&her->entity);
    for (auto* const each : {file_of_camera.m_first, file_of_camera.m_then}) {
        if (!each) {
            std::puts("nothing then");
            continue;
        }
        her->input.m_ignores_all = each != file_of_camera.m_first;
        each();
        std::printf("ignores her buttons %d\n", her->input.m_ignores_all);
    }
    game_entities().m_player = before;
    file_of_camera.m_file = StringId(), file_of_camera.m_first = file_of_camera.m_then = nullptr;
}
void add_shaking_camera() {
    CEntity& camera = *new CEntity;   // these stay to the end
    auto* const part = new CCameraComponent;
    file_of_camera.m_name = StringId("ANIMATED"), file_of_camera.m_enabled = false, part->m_controllers.append(&file_of_camera);
    camera.ways[size_t(Way::kCamera)] = part;
    game_entities().m_waiting.push_back(&camera);
    for (const char* const name : {"one", "two"}) add_preset(name);
}

// The scripts' functions that an action calls here say so.
void add_told() {
    lua_State* const L = lua::g_state = lua::new_state();
    lua_newtable(L);
    for (const char* const function : {"One", "Two"}) {
        lua_pushstring(L, function);
        lua_pushcclosure(L, [](lua_State* state) {
            std::printf("call Told.%s ", lua_tostring(state, lua_upvalueindex(1)));
            const bool is_flag = lua_isboolean(state, 1);
            if (lua_isboolean(state, 2)) return std::printf("%s %s\n", lua_toboolean(state, 1) ? "yes" : "no", lua_toboolean(state, 2) ? "yes" : "no"), 0;
            std::printf(is_flag ? "%s\n" : "[%s]\n", is_flag ? lua_toboolean(state, 1) ? "yes" : "no" : lua_gettop(state) && !lua_isnil(state, 1) ? lua_tostring(state, 1) : "");
            return 0;
        }, 1);
        lua_setfield(L, -2, function);
    }
    lua_setglobal(L, "Told");
}

// In place of the game's, which needs a level's walls. tests/world/callbacks.py says what it finds.
CGammaAIComponent::Climb CGammaAIComponent::climb(const Vector3& way, float* off) {
    std::printf("climbs %08x %08x %08x\n", bits(way.x), bits(way.y), bits(way.z));
    *off = off_wall;
    return found_by_gamma;
}
float CGammaAIComponent::free_way(float) const { return 0; }

int main() {
    crt::set_game_float_mode();
    add_told();
    build_classes();
    g_drawer = static_cast<Drawer*>(std::calloc(1, sizeof(Drawer)));   // only its speed is looked at
    g_drawer->m_speed = 1;
    GameClock clock;
    g_clock = &clock;
    clock.restart();
    clock.m_start -= 5'000'000;
    auto* const drawing = static_cast<FrameDrawing*>(std::calloc(1, sizeof(FrameDrawing)));
    drawing->m_scene = new Scene;
    g_frame_drawing = drawing;
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));   // only whether it is fusion mode, and the first fade
    sound::MusicStates& music = music_that_is_asked();
    sound::MusicStatesLook::begin(music, sound::MusicState::kRelax);
    g_game->m_first_fade.m_rectangle = new FadeRectangle;
    add_shaking_camera();
    Cartridge rom("rom:/"), save("save:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<resource::ResourceManager> resources;
    std::unique_ptr<There> there, other;             // the other: of Samus and the ball the one that isn't asked now
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name;
        words >> what;
        const auto number = [&] {
            double value = 0;
            words >> value;
            return value;
        };
        const auto raw = [&](char end = ' ') {
            std::string text;
            words >> std::ws;
            std::getline(words, text, end);
            return std::bit_cast<float>(uint32_t(std::stoul(text, nullptr, 16)));
        };
        const auto vector = [&] {
            const float x = raw(), y = raw(), z = raw();
            return Vector3{x, y, z};
        };
        if (what == "of_ai") {                       // which of these kinds the AI of an entity hears of
            struct Hears : CAIComponent {
                bool has_heard = false;
                void happened(int16_t, NamedValues*) override { has_heard = true; }
            } ai;
            CEntity its;
            CCallbacksComponent callbacks;
            CAnimatedNode node;
            NamedValues nothing;
            callbacks.entity = ai.entity = &its, its.ways[size_t(Way::kAI)] = &ai;
            std::printf("the AI hears of");
            for (int kind = 0; words >> kind;) {
                ai.has_heard = false;
                callbacks.happened(int16_t(kind), &nothing, node);
                if (ai.has_heard) std::printf(" %d", kind);
            }
            std::puts("");
            continue;
        }
        CModelUpdaterComponent* const part = there ? there->part.get() : nullptr;
        if (what == "new") {
            sound::MusicStatesLook::begin(music, sound::MusicState::kRelax), forget_level_music(), forget_surrounding_sounds();
            there.reset(), other.reset();
            resources.reset();
            delete g_shader_list;
            g_shader_list = nullptr;
            files.reset();
            rom.files.clear(), save.files.clear();
            g_game->m_fusion = g_drawer->m_in_cutscene = false;
            continue;
        } else if (what == "name") {
            continue;
        } else if (what == "file") {
            std::string device, kind, hex;
            words >> device >> name >> kind >> hex;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            rom.files[name] = {kind, std::move(data)};
            continue;
        } else if (what == "boot") {
            files = file::start_files(&rom, &save);
            std::printf("table %d\n", files->table_read);
            continue;
        } else if (what == "part" || what == "suits") {
            g_texture_pool.restart();
            resources = resource::start_resources(&files->devices);
            resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
            g_shader_list = new ShaderList(files->devices, *resources);
            there = std::make_unique<There>();
            for (Vector3* const offset : {&there->settings.place_offset, &there->settings.angle_offset}) {
                offset->x = raw(','), offset->y = raw(',');
                offset->z = raw();
            }
            there->entity.on = true;
            there->entity.waits_for_group = false;
            const auto set_up = [](There& one, CModelUpdaterComponent* made) {
                one.part.reset(made);
                made->entity = &one.entity;
                made->settings = &one.settings;
                one.entity.ways[size_t(Way::kModelUpdater)] = made;
                made->pre_begin_play();
            };
            if (what == "part") {
                set_up(*there, new CModelUpdaterComponent);
                there->entity.parts.append(there->part.get());
            } else {
                other = std::make_unique<There>();
                other->settings.place_offset = there->settings.place_offset, other->settings.angle_offset = there->settings.angle_offset;
                other->entity.on = true, other->entity.waits_for_group = false;
                g_game->m_fusion = number() != 0;
                const int bags = int(number()), player = int(number());
                EntityLists& lists = game_entities();
                lists.m_player = EntityHandle();
                int i = 0;
                for (There* const one : {there.get(), other.get()}) {
                    set_up(*one, new CSamusModelUpdaterComponent);
                    one->settings.name = StringId("MODELUPDATER");
                    one->kind.name = StringId(i ? "morphball" : "samus");
                    one->entity.actor_class = &one->kind;
                    one->entity.parts.append(one->part.get());
                    if (bags >> i & 1) one->entity.ways[size_t(Way::kInventory)] = &one->bag;
                    (i ? lists.m_second_player : lists.m_first_player) = EntityHandle(&one->entity);
                    if (player == ++i) lists.m_player = EntityHandle(&one->entity);
                }
            }
        } else if (what == "swap") {
            std::swap(there, other);
        } else if (what == "bag") {
            for (const char* const suit : {"ITEM_GRAVITY_SUIT", "ITEM_VARIA_SUIT"}) there->bag.set(StringId(suit), float(number()));
        } else if (what == "start") {
            part->start();
            std::puts("starts 1");
        } else if (what == "reset") {
            Blackboard none;
            part->player_is_reset(none);
        } else if (what == "alias") {
            words >> name;
            static_cast<CSamusModelUpdaterComponent*>(part)->set_alias(name.c_str());
        } else if (what == "ask") {
            std::string data;
            FunctionCall given;
            words >> name;
            given.m30 = number() != 0;
            words >> data;
            given.function = StringId(name.c_str());
            for (size_t i = 0; data != "-" && i + 1 < data.size(); i += 2) {
                const auto byte = static_cast<uint8_t>(std::stoi(data.substr(i, 2), nullptr, 16));
                given.arguments.write(&byte, 1);
            }
            given.arguments.move_to(0);
            if (!call_function(*part, given.function, given.arguments)) std::printf("answer %d\n", part->call(given));
        } else if (what == "turn") {
            const bool on = number() != 0;
            there->entity.on = on;
            on ? part->turned_on() : part->turned_off();
        } else if (what == "matrix") {
            Matrix whole;
            for (auto& row : whole.rows)
                for (float& each : row) each = raw();
            there->entity.place.take_matrix(whole);
        } else if (what == "step") {
            ++g_step_count;
            part->step(float(number()));
        } else if (what == "scene") {
            if (part->m_held) part->m_held->m_object.step(float(number()));
        } else if (what == "seen") {
            if (part->m_held) part->m_held->m_object.make_ready(number() != 0);
        } else if (what == "put") {
            there->entity.put_at(vector());
        } else if (what == "face") {
            there->entity.face(vector());
        } else if (what == "going") {
            there->entity.mE4 = uint32_t(number());
        } else if (what == "fusion") {
            g_game->m_fusion = number() != 0;
        } else if (what == "around") {
            part->m_turned_around = number() != 0;
        } else if (what == "action") {
            const auto flags = int32_t(number());
            there->action.flags = uint32_t(std::max(flags, 0));
            there->node.m_playing.m28 = flags < 0 ? nullptr : &there->action;
            if (!there->animation.m_tree) {
                there->animation.m_tree = new AnimationTree(there->file);
                there->animation.m_tree->m_animated.push_back(&there->node);
                there->entity.ways[size_t(Way::kAnimation)] = &there->animation;
            }
        } else if (what == "cutscene") {
            g_drawer->m_in_cutscene = number() != 0;
        } else if (what == "group") {
            there->entity.waits_for_group = number() != 0;
        } else if (what == "shake") {
            const float seconds = float(number());
            part->shake(seconds, float(number()));
        } else if (what == "away") {
            part->put_away();
        } else if (what == "preset") {
            words >> name, add_preset(name.c_str());
            continue;
        } else if (what == "sounds") {   // "none", or whether one that is asked for plays
            words >> name;
            there->sounds.plays = name == "1" ? 7 : 0;
            there->callbacks.entity = &there->entity;
            there->entity.ways[size_t(Way::kAudio)] = name == "none" ? nullptr : &there->sounds;
            continue;
        } else if (what == "happens") {
            const auto kind = int16_t(number());
            std::string hex;
            words >> hex;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            data::FileReader from(data);
            NamedValues values;
            values.read(from, false);
            std::string left;
            if (kind == 60) there->entity.seconds_left = std::bit_cast<float>((words >> left) ? uint32_t(std::stoul(left, nullptr, 16)) : 0xBF800000);
            file_of_camera.m_state = CAnimatedCameraCtrl::kPlaying;
            SharedAnimations shared(*resources);
            g_shared_animations = &shared;
            const bool waits = there->entity.waits_for_group;
            if (kind == 124) there->entity.on = there->entity.waits_for_group = true;   // so that its parts don't hear of it
            Shake::says_end = kind == 167;
            CComponent*& way = there->entity.ways[size_t(Way::kModelUpdater)];
            CComponent* const model = way;
            if (kind == 100 || kind == 117 || kind == 214) way = nullptr;   // a file has it step at once, which tests/world/camera_around.py compares
            there->callbacks.happened(kind, &values, there->node);
            way = model;
            g_shared_animations = nullptr;
            there->entity.ways[size_t(Way::kAI)] = nullptr;
            if (kind == 100 || kind == 117 || kind == 214) show_file_of_camera(there->entity);
            else if (file_of_camera.m_state != CAnimatedCameraCtrl::kPlaying) std::puts("ends the camera's file");
            if (kind == 124) std::puts(there->entity.on ? "stays" : "turned off"), there->entity.on = true, there->entity.waits_for_group = waits;
            if (kind == 232 || kind == 233) std::printf("music %s held %d sounds %d\n", sound::MusicStatesLook::asked(music).c_str(), g_level_music.is_held, g_surrounding_sounds.is_held);
            if (kind == 60) {
                if (there->entity.is_going) std::puts("goes"), there->entity.is_going = false, game_entities().m_going.clear();
                std::printf("in %08x\n", std::bit_cast<uint32_t>(there->entity.seconds_left));
            }
            const auto raw_of = [](float value) { return std::bit_cast<uint32_t>(value); };
            ScreenFade& fade = g_game->m_first_fade;
            if (kind == 56) {
                const FadeColor& to = fade.m_rectangle->m_to;
                std::printf("fades out in %08x to %08x %08x %08x\n", raw_of(fade.m_rectangle->m_length), raw_of(to.r), raw_of(to.g), raw_of(to.b));
            } else if (kind == 57) {
                std::printf("fades in after %08x in %08x from %08x %08x %08x %08x\n", raw_of(fade.m_delay), raw_of(fade.m_seconds), raw_of(fade.m_color[0]), raw_of(fade.m_color[1]), raw_of(fade.m_color[2]), raw_of(fade.m_alpha));
            }
            if (const Easing& slows = g_game->m_speed_easing; kind == 229) std::printf("slows to %08x in %08x by '%s'\n", raw_of(slows.m_to), raw_of(slows.m_length), slows.m_curve.c_str());
            std::printf("random %d\n", crt::random());
            if (part->m_held) std::printf("can %d\n", part->m_held->m_object.m_can_be_unseen);
            continue;
        } else if (what == "ai") {       // for the next event: "gamma" with what it finds and how far, "diggernaut" with its last stuns, or "none"
            words >> name;
            if (name == "gamma") found_by_gamma = CGammaAIComponent::Climb(int(number())), off_wall = raw();
            else if (name == "diggernaut") diggernaut_ai.m_last_stuns = int(number());
            CAIComponent* const its = name == "gamma" ? &gamma_ai : name == "diggernaut" ? static_cast<CAIComponent*>(&diggernaut_ai) : nullptr;
            there->entity.ways[size_t(Way::kAI)] = its;
            continue;
        } else if (what == "looks") {
            there->entity.place.m_angles.y = raw();
            continue;
        } else if (what == "tagged") {
            std::string hex;
            words >> hex;
            there->action.calls.clear(), there->action.set = &there->set, there->node.m_runs = true;
            if (hex.empty()) continue;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            data::FileReader from(data);
            ActionCall& tag = there->action.calls.emplace_back();
            tag.name = StringId("Material Property Transition"), tag.whole = true;
            tag.spans.emplace_back().arguments = std::make_unique<NamedValues>();
            tag.spans[0].arguments->read(from, false);
            continue;
        } else if (what == "colors") {
            if (part->m_held) show_colors(*part->m_held->m_object.m_item);
            continue;
        } else if (what == "times") {
            const auto frame = float(number());
            if (part->m_held)
                for (const auto& each : part->m_held->m_object.m_item->model()->m_material_animations)
                    if (each) each->m_time = frame;
            continue;
        } else if (what == "drop") {
            for (There* const one : {other.get(), there.get()})
                if (one) one->entity.ways[size_t(Way::kModelUpdater)] = nullptr, one->entity.parts.clear(), one->part.reset();
        }
        show(*there, other.get(), *resources);
    }
    return 0;
}

// Our shots, told what to do by tests/world/shots.py, beam_guns.py, shot_pictures.py and shot_hits.py: a letter and four numbers for each step, then what the step needs. A step that asks gets a length
// and a text back, numbers as their bits.
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <vector>

#include "../collision/say_shapes.h"
#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/camera/camera_presets.h"
#include "game/combat/guns.h"
#include "game/combat/shots.h"
#include "game/engine/fades.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/game_clock.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/lua/script_garbage.h"
#include "game/tunables/ability_tunables.h"
#include "game/tunables/weapon_tunables.h"
#include "effects_noted.h"
#include "no_actions.h"
#include "game/world/actor_class_parts.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/blocks.h"
#include "game/world/ball_movement.h"
#include "game/world/electric_mine_movement.h"
#include "game/world/hornoad_spit.h"
#include "game/world/omega_stalactites.h"
#include "game/world/bomb_movement.h"
#include "game/world/script_component.h"
#include "game/world/audio_component.h"
#include "game/world/wallfire_ball.h"
#include "game/world/collision_component.h"
#include "game/world/drivel_stronger.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/item_life.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"
#include "game/world/projectile_movement.h"

extern "C" {
#include "lauxlib.h"
#include "lualib.h"
}

using namespace said_shapes;

namespace {

uint32_t tag_now;   // which of the three her action has, by the script's number; 0 none

template <class T> T read_one() {
    T value{};
    if (std::fread(&value, sizeof value, 1, stdin) != 1) std::exit(1);
    return value;
}
std::vector<uint8_t> bytes(uint32_t size) {
    std::vector<uint8_t> all(size);
    if (std::fread(all.data(), 1, size, stdin) != size) std::exit(1);
    return all;
}

void say_vector(const Vector3& v) { say(v.x, v.y, v.z); }

void say_shot(uint32_t number, const Shot& shot) {
    said += "shot " + std::to_string(number);
    say(uint32_t(shot.m_beam), uint32_t(shot.m_look), shot.m_bits, shot.m_hit_edge);
    say_vector(shot.m_hit.m_at), say_vector(shot.m_hit.m_toward), say_vector(shot.m_hit.m_normal), say(shot.m_hit.m_share, shot.m_hit.m_says, shot.m_quickness);
    for (const Vector3& v : {shot.m_speed, shot.m_added_speed, shot.m_shooter_was_at, shot.m_direction, shot.m_at}) say_vector(v);
    say(uint32_t(shot.m_goes_through_blocks), uint32_t(shot.mB9), uint32_t(shot.m_flies), shot.m_seconds, shot.m_angle, uint32_t(bool(shot.m_shooter))), said += "\n";
}

void say_picture(const Billboard& b) {
    say_vector(b.m_at);
    for (float part : b.m_color) say(part);
    for (uint32_t each : {uint32_t(b.m_column), uint32_t(b.m_row), uint32_t(uint8_t(b.m_across)), uint32_t(uint8_t(b.m_up)), uint32_t(b.m_turn)}) say(each);
}
template <class T, size_t N> void say_all(const T (&all)[N]) {
    for (const T& each : all) say(each);
}
// The shots' own and their glow, for each beam's look that has pictures.
constexpr uint8_t kPictured[][2] = {{0, 0}, {0, 1}, {1, 0}, {1, 1}, {2, 0}, {2, 1}, {2, 2}, {3, 0}, {3, 1}, {3, 2}, {4, 0}, {4, 1}, {4, 2}};
constexpr uint32_t kHeld = 2 * uint32_t(std::size(kPictured));
HeldBillboards& held(uint32_t which) { return *(which & 1 ? g_shots.m_pictures.m_shown_glows : g_shots.m_pictures.m_shown)[kPictured[which >> 1][0]][kPictured[which >> 1][1]]; }

void say_item(const HeldBillboards& its) {
    const BillboardItem& item = *its.m_object.m_item;
    said += "item", say(uint32_t(its.m_object.m_can_be_unseen), uint32_t(its.m_object.m_on), item.m_room, item.m_piece[0], item.m_piece[1], item.m_times);
    say_all(item.m_blend), say_all(item.m_color);
    for (const auto& color : item.m_mix) say_all(color);
    say(uint32_t(item.m_twice), uint32_t(item.m_turned)), said += "\n";
    const Material& material = item.m_material;
    const resource::MaterialState& state = material.m_state;
    said += "material", say(material.m_cull, state.mAC, state.depth_compare, state.light_strength, state.flags, state.blend), say_all(state.blending);
    for (const uint8_t on : {state.lit, state.alpha_test, state.depth_test, state.depth_write, state.stencil}) say(uint32_t(on));
    say(uint32_t(material.m_corner_lights));
    for (int part = 0; part < 4; ++part)
        for (const auto& color : material.m_mix_bytes) say(uint32_t(color[part]));
    const resource::TextureSettings& texture = item.m_texture;
    say(uint32_t(material.m_textures[0] == &texture), uint32_t(texture.place)), say_all(texture.scale), say(texture.angle), say_all(texture.offset), say(texture.wrap_t, texture.wrap_s, texture.m24[0]), said += "\n";
    const ObjectNode& node = item.m_node;
    said += "node", say(uint32_t(node.m_mesh == &item.m_mesh), uint32_t(node.m_material == &material), uint32_t(node.m_id != nullptr), node.m0C, uint32_t(node.m11));
    for (const auto& row : item.m_mesh.m_parts[0].m_rows[0].rows) say_all(row);
    said += "\n";
}
void say_start() {
    for (uint32_t i = 0; i < kHeld; ++i) say_item(held(i));
    for (const auto& which : kPictured) {
        const ShotLook& look = g_shots.m_pictures.m_looks[which[0]][which[1]];
        said += "look", say(uint32_t(look.m_parts.size())), say_all(look.m_glow_color), say(look.m_glow_across, look.m_glow_up), said += "\n";
        for (const ShotPart& part : look.m_parts) {
            said += "part", say_vector(part.m_shift), say_all(part.m_color);
            say(part.m_first_row, part.m_columns, part.m_rows, part.m_across, part.m_up), said += "\n";
        }
        if (const ShotGrowth* const its = look.m_growth) {
            const auto say_size = [](const ShotGrowth::Size& size) { say(size.across, size.up); };
            said += "grows";
            for (const auto& sizes : its->m_sizes) for (const auto& size : sizes) say_size(size);
            for (const auto& alphas : its->m_alphas) say_all(alphas);
            say(its->m_seconds, its->m_behind), say_size(its->m_glow_sizes[0]), say_size(its->m_glow_sizes[1]), said += "\n";
        }
    }
    for (const auto& group : g_shots.m_pictures.m_lists)
        for (const auto& list : group)
            for (const Billboard& each : list) said += "begins", say(uint32_t(each.m_column), uint32_t(each.m_row)), said += "\n";
}

// What is seen of the hits: which of the forty are there, with the pictures that each was given.
bool hits_on = false;
template <class Each> void for_hits(Each each) {
    for (const bool glows : {false, true})
        for (uint32_t i = 0; i < ShotHits::kBeams * ShotHits::kLooks; ++i) {
            const uint32_t beam = i / ShotHits::kLooks, look = i % ShotHits::kLooks;
            each((glows ? g_shots.m_hits.m_shown_glows : g_shots.m_hits.m_shown)[beam][look].get(), (glows ? g_shots.m_hits.m_glow_looks : g_shots.m_hits.m_looks)[beam][look]);
        }
}
void say_hit_looks() {
    for_hits([](const HeldBillboards* its, const HitLook& look) {
        said += "look", say(uint32_t(look.m_way), look.m_up, look.m_across, look.m_columns, look.m_rows, uint32_t(look.m_one_row)), said += std::string(" ") + look.m_effect.c_str();
        say_all(look.m_sizes), say(look.m_sizes_middle);
        for (const auto& color : look.m_colors) say_all(color);
        say(look.m_colors_middle, look.m_seconds, uint32_t(its != nullptr)), said += "\n";
        if (its) say_item(*its);
    });
    for (const ShotHit& hit : g_shots.m_hits.m_hits) said += "chance", say(hit.m_chance, hit.m_seconds), said += "\n";
}
void say_hits() {
    for (Noted& each : noted) say_effect(each), said += each.line + "\n";
    noted.clear();
    for (const ShotHit& hit : g_shots.m_hits.m_hits)
        if (hit.m_seen) {
            said += "hit", say_vector(hit.m_at), say_vector(hit.m_angles);
            say(uint32_t(hit.m_fired), hit.m_chance, hit.m_seconds, hit.m_since, uint32_t(hit.m_beam), uint32_t(hit.m_look)), said += "\n";
        }
    for_hits([](const HeldBillboards* its, const HitLook&) {
        if (!its) return;
        const BillboardItem& item = *its->m_object.m_item;
        said += "given", say(uint32_t(its->m_object.m_on), item.m_count), said += "\n";
        for (uint32_t i = 0; i < item.m_count; ++i) said += "picture", say_picture(item.m_all[i]), said += "\n";
    });
}
void say_filled(HeldBillboards& of) {
    const BillboardItem& item = *of.m_object.m_item;
    said += "given", say(item.m_count), said += "\n";
    for (uint32_t i = 0; i < item.m_count; ++i) said += "picture", say_picture(item.m_all[i]), said += "\n";
    const bool fresh = item.m_given;
    of.m_object.step(0);
    if (!fresh) return;
    const IndexBuffer* const indices = item.m_mesh.m_parts[0].m_indices;
    said += "seen", say(indices ? indices->m_count : 0, uint32_t(item.m_mesh.m_vertices != nullptr), uint32_t(indices != nullptr), uint32_t(item.m_node.m10)), said += "\n";
    const FilledBillboards& filled = item.m_filled[item.m_in_use];
    for (uint32_t i = 0; i < filled.m_count; ++i) {
        const BillboardCorner& c = filled.m_corners[i];
        said += "corner", say_vector(c.m_at), say_vector(c.m_toward), say_all(c.m_on_texture), say_all(c.m_color), said += "\n";
    }
}

// One that is hit: what it is told, and a given answer.
struct Creature {
    template <class Life> struct Told : Life {
        Creature* its = nullptr;
        HitResult hit(Hit& hit) override { return its->told(hit); }
        Passes lets_through(uint32_t kinds, const Collider* touched) const override { return its->unmet ? Passes::kUnmet : Life::lets_through(kinds, touched); }
    };
    CEntity entity;
    CCharClass its_class;
    CCollisionComponent part;
    CCharClassCollisionComponent settings;
    Told<CCharacterLifeComponent> character;
    Told<CItemLifeComponent> thing;
    HitResult answer = HitResult::kNothing;
    bool unmet = false;
    uint32_t number = 0;

    Creature() {
        entity.actor_class = &its_class, ++its_class.users;
        part.entity = character.entity = thing.entity = &entity;
        part.settings = &settings;
        character.its = thing.its = this;
    }
    HitResult told(Hit& hit);
};

struct Shooter {
    CEntity entity;
    CMovementComponent movement;
    CScriptComponent script;
    Shooter() { script.entity = &entity, script.m_name = String("Shooter"), entity.ways[size_t(Way::kScript)] = &script; }
};

std::unique_ptr<Shooter> shooter;

// The gun of what is given none by a gun of its own: it says what it hears of.
struct Hears : CMissileGun {
    void heard(int what, uint32_t kinds, const Vector3& at, const CEntity* whom) const { said += "gun " + std::to_string(what), say(kinds), say_vector(at), say(uint32_t(whom != nullptr)), said += "\n"; }
    void sound_of_wall(uint32_t kinds, const Vector3& at) override { heard(0, kinds, at, nullptr); }
    void sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity* whom) override { heard(1, kinds, at, whom); }
    void sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) override { heard(2, kinds, at, whom); }
    void sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) override { heard(3, kinds, at, whom); }
};
Hears& hears() { static Hears& its = *new Hears; return its; }

// How she aims, for the guns: her upper half in the animation tree says it. These stay to the end.
struct Aiming {
    AnimationTreeFile no_file{StringId("made up")};
    AnimationTree tree{no_file};
    CSamusBaseAnimationNode top;
    CAnimationComponent plays;
    CAimComponent aim;
    Aiming() { tree.m_by_name.add(StringId("Top"), &top), plays.m_tree = &tree; }
};

template <class T> void read_numbers(T& its) {           // as beam_guns.py sends them
    its.source.kinds = read_one<uint32_t>();
    for (float* const each : {&its.damage, &its.charge_damage_factor, &its.boost_metroid_damage_factor, &its.max_heat, &its.boost_max_heat, &its.boost_burst_max_heat, &its.heat_per_shot,
                              &its.heat_per_boost_shot, &its.heat_per_boost_burst_shot})
        *each = read_one<float>();
}

std::array<std::unique_ptr<CBeamGun>, 5> beams;          // of one level; in the Beam Burst each knows where it is in its pattern

// Its sound at a wall is left out, as that draws a number.
template <class Gun> struct Quiet : Gun {
    void sound_of_wall(uint32_t, const Vector3&) override {}
};

// The camera, which only says that it shakes.
struct Shake : CCameraFX {
    void start() override { said += "shakes", say_vector(direction), said += "\n"; }
};
void add_shaking_camera() {
    CEntity& camera = *new CEntity;                      // these stay to the end
    camera.ways[size_t(Way::kCamera)] = new CCameraComponent;
    game_entities().m_waiting.push_back(&camera);
    g_camera_presets.push_back(new Shake), g_camera_presets.back()->id = StringId("a shake");
    for (StringId* const each : {&CTunableWaveBeam::s_tunable.boost_burst_camera_fx, &CTunablePlasmaBeam::s_tunable.boost_burst_camera_fx}) *each = StringId("a shake");
    CTunableSpazerBeam::s_tunable.boost_burst_camera_fx = StringId();    // nobody says that it shakes for that one
}

// It says where its burst is shown.
struct Spits : CHornoadSpit {
    void show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId&) override { said += "shows", say_vector(at), say_vector(angles), say_vector(scale), said += "\n"; }
};

struct DrivelsBomb : CDrivelStrongAcidBombMovement {
    void show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId&) override { said += "shows", say_vector(at), say_vector(angles), say_vector(scale), said += "\n"; }
};

struct Stalactite : CStalactiteMovement {
    void show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId&) override { said += "shows", say_vector(at), say_vector(angles), say_vector(scale), said += "\n"; }
};

struct FireBall : CWallfireFireBall {
    void show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId&) override { said += "shows", say_vector(at), say_vector(angles), say_vector(scale), said += "\n"; }
};
struct Sounds : EntitySounds {
    uint32_t play(const SoundAsked& a) override {
        return said += std::string("sound ") + a.sound.c_str(), say(a.volume, a.nearest, a.farthest, a.pitch, a.fade_in, 0.0f, uint32_t(a.loops)), said += "\n", 1;
    }
    void stop(const StringId&, float, float) override {}
    void stop_later(uint32_t, float, float) override {}
};

// The scripts of a shot and of who shot it: they say what they hear, whoever's it is, and the shooter's where.
int hears_where(lua_State* L) {
    said += lua_tostring(L, lua_upvalueindex(1));
    for (int i = 2; i <= lua_gettop(L); ++i) say(float(lua_tonumber(L, i)));
    return said += "\n", 0;
}
int hears_shot(lua_State* L) {                           // of a gun that fires: what it is told are yes or no
    said += "tells";
    for (int i = 2; i <= lua_gettop(L); ++i) say(uint32_t(lua_toboolean(L, i)));
    return said += "\n", 0;
}
void make_scripts() {
    lua_State* const L = lua::g_state;
    const auto add = [L](const char* whose, const char* says, std::initializer_list<const char*> functions) {
        lua_newtable(L);
        for (const char* const each : functions) lua_pushstring(L, (std::string(says) + each).c_str()), lua_pushcclosure(L, hears_where, 1), lua_setfield(L, -2, each);
        lua_setglobal(L, whose);
    };
    add("Shooter", "the shooter's ", {"OnProjectileEntityCollision", "OnProjectileScenarioCollision"});
    add("Ball", "its own ", {"OnDestroy"});
    lua_getglobal(L, "Shooter"), lua_pushcfunction(L, hears_shot), lua_setfield(L, -2, "OnShot"), lua_pop(L, 1);
}

// A missile, or the plain one that it derives from, with a collider of its own that is in no space.
struct Flying {
    CEntity entity;
    CCharClassAlphaElectricMineMovement settings;
    CFactionComponent faction;
    CCollisionComponent shapes;
    CCharClassCollisionComponent shapes_settings;
    CComponent plays;
    CItemLifeComponent life;                                         // a spit's, once it is hit
    CScriptComponent script;
    Sounds sounds;
    std::unique_ptr<CProjectileMovement> moves;
    Flying(bool missile, bool mine, bool spit, bool fire_ball, bool drivels_bomb, bool stalactite, const Collider* like) {
        if (missile) moves = std::make_unique<CMissileMovement>(); else if (mine) moves = std::make_unique<CAlphaElectricMineMovement>(); else if (spit) moves = std::make_unique<Spits>(); else if (fire_ball) moves = std::make_unique<FireBall>(); else if (drivels_bomb) moves = std::make_unique<DrivelsBomb>(); else if (stalactite) moves = std::make_unique<Stalactite>(); else moves = std::make_unique<CProjectileMovement>();
        moves->take_settings(&settings, false);
        moves->entity = shapes.entity = &entity;
        shapes.settings = &shapes_settings;
        entity.ways[size_t(Way::kMovement)] = moves.get(), entity.ways[size_t(Way::kFaction)] = &faction;
        entity.ways[size_t(Way::kCollision)] = &shapes, entity.ways[size_t(Way::kAnimation)] = &plays;
        script.entity = sounds.entity = &entity, script.m_name = String("Ball");
        entity.ways[size_t(Way::kScript)] = &script, entity.ways[size_t(Way::kAudio)] = &sounds;
        if (!like) return;
        moves->m_collider_name = StringId("missile");
        ColliderRow& row = shapes.m_rows.emplace_back();
        row.m_name = StringId("missile"), row.m_collider = std::make_unique<Collider>();
        row.m_collider->m_shape = like->m_shape->copy(), row.m_collider->m_place = like->m_place;
    }
    void say_all() const {
        const CProjectileMovement& m = *moves;
        said += "missile", say(uint32_t(entity.is_going)), say_vector(entity.place.place()), say_vector(m.m_velocity), say_vector(m.m_added_speed), say(m.m_hit.m_edge);
        say_vector(m.m_hit.m_contact.m_at), say_vector(m.m_hit.m_contact.m_toward), say_vector(m.m_hit.m_contact.m_normal), say(m.m_hit.m_contact.m_share, m.m_hit.m_contact.m_says);
        if (const auto* const missile = dynamic_cast<const CMissileMovement*>(&m)) say(uint32_t(missile->m_bounces)), say_vector(ObjectPlace(entity.place).angles());
        if (const auto* const ball = dynamic_cast<const CWallfireFireBall*>(&m)) say(ball->m_through_walls);
        if (const auto* const stone = dynamic_cast<const CStalactiteMovement*>(&m)) say(uint32_t(stone->m_comes_out), stone->m_falls_by);
        said += "\n";
    }
};
std::unique_ptr<Flying> flying;
const Collider* blow = nullptr;                                      // the shape of her blow, that all have

// A bomb whose fuse is nearly burnt.
struct Laid {
    CEntity entity;
    CCharClassWeaponMovement settings;
    CBombMovement plain;
    CPowerBombMovement power;
    inline static CMorphBallMovement ball;                   // of the one who plays, and holds on to something
    CBombMovement& moves;
    explicit Laid(bool is_power) : moves(is_power ? power : plain) {
        moves.take_settings(&settings, false);
        moves.entity = &entity, entity.ways[size_t(Way::kMovement)] = &moves;
        moves.renew();
        moves.m_waited = 0.8f;
    }
    void say_all() const {
        said += "bomb", say(uint32_t(entity.is_going), uint32_t(moves.m_went_off), moves.m_radius, uint32_t(moves.m_met.size()), power.m_reach, uint32_t(ball.moves_as == BallWay::kFlies)), said += "\n";
    }
};
std::unique_ptr<Laid> laid;
std::vector<Collider*> all;

HitResult Creature::told(Hit& hit) {
    const auto touched = std::find(all.begin(), all.end(), hit.m_touched);
    said += "told " + std::to_string(number);
    say(hit.m_damage, uint32_t(hit.m_by == (shooter ? &shooter->entity : nullptr)), touched == all.end() ? 99 : uint32_t(touched - all.begin()), hit.m_edge);
    say_vector(hit.m_contact.m_at), say_vector(hit.m_contact.m_toward), say_vector(hit.m_contact.m_normal), say(hit.m_contact.m_share, hit.m_contact.m_says);
    say(hit.m_kinds, hit.m6C, hit.m70), said += "\n";
    hit.m_edge = 7, hit.m_contact.m_at.y += 1;
    return answer;
}

}  // namespace

// In place of the game's, which would need an animation.
bool msr::game::action_has(const CEntity&, const char* tag) {
    static constexpr const char* kTags[] = {"", "Gun Check Back Hang Distance", "Gun Check Back Analog Distance", "Gun Check Back Analog Fall Distance"};
    return tag_now && std::strcmp(tag, kTags[tag_now]) == 0;
}
// One without a texture, in no pass.
HeldBillboards::~HeldBillboards() = default;
HeldBillboards* msr::game::hold_billboards(const StringId&, int32_t) {
    auto* const held = new HeldBillboards;
    held->m_object.m_item->make_material();
    return held;
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    std::unique_ptr<LevelShapes> level;
    std::unique_ptr<Blocks> blocks;
    GameClock clock{};
    g_clock = &clock;
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    g_game->m_second_fade.m_rectangle = new FadeRectangle;            // for a power bomb's flash, which asks the scripts too
    lua::g_state = luaL_newstate(), make_scripts();
    std::map<uint32_t, std::unique_ptr<Creature>> creatures;
    std::vector<Billboard> pictures;
    auto& boosts = CTunableAbilityEnergyWave::s_tunable;             // 1 for each name but one, as in shots.py
    for (const Field& field : *boosts.get_class()->fields)
        if (std::holds_alternative<float>(field.initial)) field.set(boosts, 1.0f);
    boosts.autoad = 1.5f;
    CEntity creature;
    CCharClassCollisionComponent plain, only_so_far;
    only_so_far.m45 = true;
    CCollisionComponent parts[2];
    for (CCollisionComponent& part : parts) part.entity = &creature;
    parts[0].settings = &plain, parts[1].settings = &only_so_far;
    auto* const drawing = static_cast<FrameDrawing*>(std::calloc(1, sizeof(FrameDrawing)));
    drawing->m_scene = new Scene;
    g_frame_drawing = drawing;
    SceneCamera camera;
    camera.m_view->make_matrices();
    CTunableGun& numbers = CTunableGun::s_tunable;
    numbers.check_back_default_distance = 90, numbers.check_back_analog_distance = 120, numbers.check_back_analog_fall_distance = 140, numbers.check_back_hang_distance = 125;
    struct Step {
        uint32_t what, which, a, b;
    } step;
    while (std::fread(&step, sizeof step, 1, stdin) == 1) {
        Collider* const c = step.which < all.size() ? all[step.which] : nullptr;
        said.clear();
        switch (step.what) {
            case 'f':                                             // the level's two files; no shot is left
                all.clear(), creatures.clear();
                g_level_blocks = nullptr, blocks.reset();
                level = std::make_unique<LevelShapes>(), blow = nullptr;
                g_level_shapes = level.get();
                if (!level->read_walls(bytes(step.a)) || !level->read_cameras(bytes(step.b))) return 1;
                for (ColliderRow& row : level->m_walls) all.push_back(row.m_collider.get());
                g_shots = Shots();
                game_entities().m_going.clear(), flying.reset(), laid.reset();
                beams = {};
                game_entities().m_player = {};
                shooter.reset();
                continue;
            case 'k': bytes(step.a), level->use_walls(StringId("collision")); continue;   // which reading the files does in the original
            case 'p': c->m_place = read_one<Matrix>(), c->m_bounds_are_old = true; continue;
            case 't': c->m_in_tree = step.a != 0; continue;
            case 'c': if (const float by = read_one<float>(); c->m_shape) c->m_shape->scale(by); continue;
            case 'a': level->m_space.add(*c); continue;
            case 's': level->m_space.sort(); continue;
            case 'l': c->set_layers(static_cast<uint16_t>(step.a)); continue;
            case 'W': c->m_whose = Whose(step.a), c->m_part = c->m_whose == Whose::kEntitys ? &parts[step.b] : nullptr; continue;
            case 'L': {                                           // it is a creature's; a, bits: a character, a thing, dead, going, not met; b: its class's name
                static constexpr const char* kNames[] = {"None", "alpha", "metroid", "queen", "zetaevolved", "autoad", "hornoad", "", "queendoor", "alphaevolved", "alphanewborn", "gamma", "gammaevolved", "zeta", "omega", "omegaevolved"};
                auto& its = creatures[step.which];
                if (!its) its = std::make_unique<Creature>();
                CLifeComponent& life = step.a & 2 ? static_cast<CLifeComponent&>(its->thing) : its->character;
                its->number = step.which, its->its_class.name = StringId(kNames[step.b]);
                its->entity.ways[size_t(Way::kLife)] = step.a & 3 ? &life : nullptr;
                life.m_state = step.a & 4 ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
                its->entity.is_going = step.a & 8, its->unmet = step.a & 16;
                its->entity.ways[size_t(Way::kAI)] = step.a & 32 ? &its->part : nullptr;   // any will do
                its->thing.m_open_to = read_one<uint32_t>(), its->answer = HitResult(read_one<int32_t>());
                c->m_part = &its->part;
                if (blow && !its->part.find(StringId("Melee"))) {
                    ColliderRow& row = its->part.m_rows.emplace_back();
                    row.m_name = StringId("Melee"), row.m_collider = std::make_unique<Collider>();
                    row.m_collider->m_shape = blow->m_shape->copy(), row.m_collider->m_place = blow->m_place;
                }
                continue;
            }
            case 'Q': {                                           // what a shot does; a: more of its kinds
                Shot& shot = g_shots.m_shots[step.which];
                shot.m_bits |= step.a;
                for (float* const each : {&shot.m_charged_factor, &shot.m_metroid_factor, &shot.m_damage, &shot.m14, &shot.m18}) *each = read_one<float>();
                continue;
            }
            case 'S': {                                           // who shoots; a, bits: there, moves, moves as a player. b: the action's tag
                const Vector3 at = read_one<Vector3>(), speed = read_one<Vector3>();
                if (!(step.a & 1)) { shooter.reset(); continue; }
                if (!shooter) shooter = std::make_unique<Shooter>();
                shooter->entity.place.put_at(at);
                shooter->movement.real_speed = speed;
                shooter->entity.ways[size_t(Way::kMovement)] = step.a & 2 ? &shooter->movement : nullptr;
                shooter->entity.ways[size_t(Way::kPlayerMovement)] = step.a & 4 ? &shooter->movement : nullptr;
                tag_now = step.b;
                continue;
            }
            case 'F': {                                           // one more shot; a: the beam, b, bits: three, charged, +0x05, +0xB9, looks behind
                const Vector3 muzzle = read_one<Vector3>(), direction = read_one<Vector3>(), added = read_one<Vector3>();
                Shot* const shot = g_shots.take(Beam(step.a));
                if (!shot) { said = "none\n"; break; }
                shot->m_at = muzzle, shot->m_direction = direction, shot->m_added_speed = added, shot->m_bits = 0;
                shot->begin({step.b & 1 ? 2 : 0, (step.b & 2) != 0, (step.b & 4) != 0}, &hears(), shooter ? &shooter->entity : nullptr, step.b & 8);
                if (leave_gun(*shot, shooter ? &shooter->entity : nullptr, muzzle, direction, step.b & 16)) shot->m_flies = false;
                say_shot(uint32_t(shot - g_shots.m_shots.data()), *shot);
                break;
            }
            case 'z': {                                           // a gun fires; which: the beam's; a: where she aims; b, bits: in the Beam Burst, charged, 8: it can have a charge. Then a seed and its numbers
                static Aiming& aiming = *new Aiming;
                CEntity& her = shooter->entity;
                aiming.top.m_aims = uint8_t(step.a), aiming.aim.entity = &her;
                her.ways[size_t(Way::kAnimation)] = &aiming.plays, her.ways[size_t(Way::kAim)] = &aiming.aim;
                her.place.take_angles({0, read_one<float>(), 0});
                crt::seed_random(read_one<uint32_t>());
                if (g_camera_presets.empty()) add_shaking_camera();
                CTunablePowerBeam& power = CTunablePowerBeam::s_tunable;
                CTunableIceBeam& ice = CTunableIceBeam::s_tunable;
                std::unique_ptr<CBeamGun>& gun = beams[step.which];
                const auto make = [&gun]<class T>(T*) { if (!gun) gun = std::make_unique<Quiet<T>>(); };
                switch (Beam(step.which)) {
                    case Beam::kPower:
                        make((CPowerBeamGun*)nullptr), power.source.kinds = read_one<uint32_t>();
                        for (float* const each : {&power.damage, &power.charge_damage_factor, &power.boost_metroid_damage_factor, &power.heat}) *each = read_one<float>();
                        break;
                    case Beam::kIce:
                        make((CIceBeamGun*)nullptr), ice.source.kinds = read_one<uint32_t>();
                        for (float* const each : {&ice.damage, &ice.charge_damage_factor, &ice.metroid_damage_factor, &ice.heat}) *each = read_one<float>();
                        break;
                    case Beam::kWave: make((CWaveBeamGun*)nullptr), read_numbers(CTunableWaveBeam::s_tunable); break;
                    case Beam::kPlasma: make((CPlasmaBeamGun*)nullptr), read_numbers(CTunablePlasmaBeam::s_tunable), CTunablePlasmaBeam::s_tunable.perpendicular_offset = read_one<float>(); break;
                    case Beam::kSpazer: make((CSpazerBeamGun*)nullptr), read_numbers(CTunableSpazerBeam::s_tunable), CTunableSpazerBeam::s_tunable.perpendicular_offset = read_one<float>(); break;
                }
                gun->m_entity = &her, gun->m_charges = step.b & 8, gun->m_tells = StringId("OnShot");
                for (Shot& shot : g_shots.m_shots) shot.m_seconds = -1;   // which are new
                const bool fires = gun->fire({step.b & 1 ? 2 : 0, (step.b & 2) != 0});
                said += "fires", say(uint32_t(fires)), say(uint32_t(crt::random())), said += "\n";   // and whether as many numbers were drawn
                her.ways[size_t(Way::kAnimation)] = her.ways[size_t(Way::kAim)] = nullptr;
                for (uint32_t i = 0; i < Shots::kMost; ++i) {
                    const Shot& shot = g_shots.m_shots[i];
                    if (shot.m_seconds == -1) continue;
                    say_shot(i, shot), said += "told", say(shot.m_charged_factor, shot.m_metroid_factor, shot.m_damage, shot.m14, shot.m18), said += "\n";
                }
                break;
            }
            case 'T': {                                           // a step of all
                bool flew[Shots::kMost];
                for (uint32_t i = 0; i < Shots::kMost; ++i) flew[i] = g_shots.m_shots[i].m_flies;
                g_shots.step(read_one<float>());
                for (uint32_t i = 0; i < Shots::kMost; ++i)
                    if (flew[i]) say_shot(i, g_shots.m_shots[i]);
                for (uint32_t i = 0; i < Shots::kMost && !creatures.empty(); ++i)
                    if (flew[i]) said += "after " + std::to_string(i), say(uint32_t(g_shots.m_shots[i].m_met.size()), g_shots.m_shots[i].m_damage), said += "\n";
                if (hits_on) say_hits();
                if (!g_shots.m_pictures.m_shown[0][0]) break;
                for (uint32_t i = 0; i < Shots::kMost; ++i) {
                    const Shot& shot = g_shots.m_shots[i];
                    if (!shot.m_flies) continue;
                    said += "kept " + std::to_string(i), say(shot.m_kept), said += "\n";
                    for (uint32_t j = 0; j < Shot::kMostPictures; ++j)
                        if (shot.m_kept >> j & 1) said += "picture", say_picture(shot.m_pictures[j]), said += "\n";
                }
                for (uint32_t i = 0; i < kHeld; ++i) say_filled(held(i));
                break;
            }
            case 'E': g_shots.end_all(); continue;
            case 'm': {                                           // a missile leaves the gun; a: its layers; b, bits: a missile (128: an electric mine, 256: a spit, 512: a ball of fire, 1024: a stronger drivel's bomb, 2048: a stalactite), looks before, whose side it is on
                const Vector3 muzzle = read_one<Vector3>(), direction = read_one<Vector3>(), added = read_one<Vector3>();
                const uint32_t kinds = read_one<uint32_t>(), breaks = read_one<uint32_t>();
                game_entities().m_going.clear(), ++g_step_count;   // its collider is put where it is once in a step
                flying = std::make_unique<Flying>(step.b & 1, step.b & 128, step.b & 256, step.b & 512, step.b & 1024, step.b & 2048, c);
                CProjectileMovement& moves = *flying->moves;
                flying->settings.m_looks_before = step.b & 2, flying->faction.m_side = Side(step.b >> 2 & 7);
                actions_start = step.b & 32, started_action.clear();
                moves.m_layers = uint16_t(step.a), moves.how_much = step.b & 2048 ? 300 : 2750, moves.m_usual_hit.m_kinds = kinds, moves.m_breaks = breaks, moves.m_farthest = 1400;
                if (auto* const missile = dynamic_cast<CMissileMovement*>(&moves)) missile->m_slow = 1000;
                flying->entity.put_at(muzzle);
                flying->entity.place.take_angles({0, step.b & 64 ? -0x1.921fb6p+0f : 0, 0});
                moves.renew(), moves.way = direction, moves.m_added_speed = added;
                moves.set_shooter(shooter ? &shooter->entity : nullptr);
                moves.m_gun = ObjectRef(&hears());
                CMissileGun gun;
                gun.m_entity = shooter ? &shooter->entity : nullptr;
                const bool ends = gun.ends_in_gun(flying->entity, moves, muzzle, direction);
                moves.begin_play();
                said += "ends", say(ends), said += "\n", flying->say_all();
                break;
            }
            case 'j': blow = c; continue;
            case 'J': {                                           // the spit or ball is hit; a, bits: it is going, by the Screw Attack. Its life, the damage, which collider, and the contact
                flying->entity.is_going = step.a & 1, flying->life.entity = &flying->entity, flying->entity.ways[size_t(Way::kLife)] = step.b ? &flying->life : nullptr;
                flying->life.m_life = read_one<float>(), flying->life.m_most = 100;
                Hit hit;
                hit.m_damage = read_one<float>(), hit.m_touched = c, hit.m_kinds = step.a & 2 ? kScrewAttack : 0, hit.m_by = shooter ? &shooter->entity : nullptr;
                hit.m_contact.m_at = read_one<Vector3>(), hit.m_contact.m_normal = read_one<Vector3>(), hit.m_contact.m_says = read_one<uint32_t>();
                auto* const ball = dynamic_cast<CWallfireFireBall*>(flying->moves.get());
                auto* const stone = dynamic_cast<CStalactiteMovement*>(flying->moves.get());
                const bool breaks = ball ? ball->breaks(hit) : stone ? stone->breaks(hit) : dynamic_cast<CHornoadSpit&>(*flying->moves).breaks(hit);
                said += "breaks", say(uint32_t(breaks), flying->life.m_life), said += "\n";
                flying->entity.is_going = false, flying->entity.ways[size_t(Way::kLife)] = nullptr;
                break;
            }
            case 'M': ++g_step_count, flying->moves->step(read_one<float>()), flying->say_all(); break;
            case 'n': {                                           // a bomb; a: its kinds; b, bits: a power bomb, the one of that collider, who plays, is the ball
                const Vector3 at = read_one<Vector3>();
                game_entities().m_going.clear();
                laid = std::make_unique<Laid>(step.b & 1);
                laid->entity.place.put_at(at);
                (step.b & 1 ? laid->power.m_farthest_reach : laid->plain.m_farthest) = read_one<float>(), laid->moves.m_hit.m_kinds = step.a, laid->moves.m_hit.m_by = shooter ? &shooter->entity : nullptr;
                game_entities().m_player = c && c->m_part ? EntityHandle(c->m_part->entity) : EntityHandle{};
                laid->ball.moves_as = BallWay::kHolds;
                if (c && c->m_part) laid->ball.entity = c->m_part->entity, c->m_part->entity->ways[size_t(Way::kMovement)] = step.b & 2 ? &laid->ball : nullptr;
                laid->say_all();
                break;
            }
            case 'N': ++g_step_count, laid->moves.step(read_one<float>()), laid->say_all(); break;
            case 'P': crt::seed_random(1), g_shots.m_pictures.start(), say_start(); break;   // the pictures from here on, too
            case 'X': crt::seed_random(1), g_shots.m_hits.draw_chances(), g_shots.m_hits.start(), hits_on = true, say_hit_looks(); break;   // the hits from here on, too
            case 'Y': {                                           // a hit; a: the beam's, b: how it looks
                const Vector3 at = read_one<Vector3>();
                g_shots.m_hits.begin(Beam(step.a), uint8_t(step.b), at, read_one<Vector3>());
                continue;
            }
            case 'Z': {                                           // the game's camera; a: none, one that isn't moved by an animation, one that is, one that nothing moves
                static CEntity eye;
                static CCameraComponent its;
                static CCameraCtrl moves;
                eye.ways[size_t(Way::kCamera)] = step.a ? &its : nullptr;
                moves.m_name = StringId(step.a == 2 ? "ANIMATED" : "PLAYER");
                its.m_at_play.clear();
                if (step.a < 3) its.m_at_play.append(&moves);
                game_entities().m_waiting = {&eye};
                continue;
            }
            case 'G': {                                           // pictures to be filled; a: how many, b: 1 they are turned, 2 they are boxes
                HeldBillboards& of = held(step.which);
                BillboardItem& item = *of.m_object.m_item;
                item.m_piece[0] = read_one<float>(), item.m_piece[1] = read_one<float>(), item.m_times = read_one<float>();
                for (float& part : item.m_color) part = read_one<float>();
                item.m_turned = step.b & 1;
                if (step.b & 2 && !item.m_are_boxes) item.m_are_boxes = true, item.set_room(40);
                pictures.resize(step.a);
                for (Billboard& each : pictures) each = read_one<Billboard>();
                of.give(pictures.data(), step.a);
                say_filled(of);
                break;
            }
            case 'V': g_level_shapes = step.a ? level.get() : nullptr; continue;
            case 'C': {                                           // the camera; a: whether anything is drawn, b: whether there is one
                camera.m_view->m_field = read_one<float>();
                camera.m_view->m_matrices->m_view = read_one<Matrix>();
                drawing->m_on = step.a != 0;
                drawing->m_scene->m_passes[0]->m_camera = step.b ? &camera : nullptr;
                continue;
            }
            case 'w': {                                           // where a place is seen
                const Vector3 at = read_one<Vector3>();
                ScreenPoint on;
                const bool there = find_on_screen(at, 0, on);
                said = "seen", say(there, on.x, on.y), said += "\n";
                break;
            }
            case 'B':                                             // its blocks, all of them on
                blocks = std::make_unique<Blocks>(level->m_space);
                g_level_blocks = blocks.get();
                if (!blocks->read(bytes(step.a))) return 1;
                while (!blocks->turn_group(StringId("bg_all"), true)) {}
                continue;
            case 'H':
                for (const auto& group : blocks->m_groups)
                    for (size_t i = 0; i < group->m_blocks.size(); i += 2) group->m_blocks[i].m_state = BlockState::kCovered;
                continue;
            case 'R': g_block_rules = {Uncovers(step.a), step.b != 0}; continue;
            case 'D': g_shots.m_shots[step.which].m_goes_through_blocks = step.a != 0, g_shots.m_shots[step.which].m_bits = step.b; continue;
            case 'b':                                             // the blocks, and which of them hold the shots
                for (const auto& group : blocks->m_groups) {
                    said += "group " + std::to_string(group->m_id);
                    for (const Block& one : group->m_blocks) say(uint32_t(one.m_kind), uint32_t(one.m_state), one.m_back_in, one.m_back_after, one.m_off_since, one.m_grows_for, one.m_grows_in);
                    said += "\n";
                    for (const Polygon& polygon : static_cast<const PolygonsShape&>(*group->m_collider.m_shape).m_polygons) {
                        said += "wall";
                        for (const Polygon::Corner& corner : polygon.m_corners) say(corner.at.x, corner.at.y, corner.m_surface);
                        said += "\n";
                    }
                }
                for (uint32_t i = 0; i < Shots::kMost; ++i) {
                    if (!g_shots.m_shots[i].m_flies) continue;
                    said += "hit by " + std::to_string(i);
                    for (const auto& [group, block] : g_shots.m_shots[i].m_hit_blocks) say(group, block);
                    said += "\n";
                }
                break;
            default: return 1;
        }
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
    std::_Exit(0);
}

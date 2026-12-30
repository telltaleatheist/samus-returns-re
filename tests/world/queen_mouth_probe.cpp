// The Metroid Queen's mouth, on the requests of tests/world/queen_mouth.py, and what the ball lays in her, on those of tests/world/queen_inside.py; and her end, on those of tests/world/queen_dies.py. They have the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/melee_camera.h"
#include "game/camera/queen_camera.h"
#include "game/combat/damage_source.h"
#include "game/collision/collider.h"
#include "game/engine/fades.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/tunables/enemy_tunables.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_asked.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/callbacks_component.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/model_joint.h"
#include "game/world/queen_ai.h"
#include "game/world/queen_inside.h"
#include "game/world/special_energy_component.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 place() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
};

const CEntity* queen = nullptr;

struct HerLife : CEnemyLifeComponent {
    HitResult hit(Hit& hit) override {
        std::printf("hit %x %x %d%d by her %d %s\n", bits(hit.m_damage), hit.m_kinds, hit.m_without_reaction, hit.m_without_turn, hit.m_by == queen, hit.m_damage_name.c_str());
        return HitResult::kNoHarm;
    }
};
HitResult answer = HitResult::kNoHarm;
struct QueensLife : CEnemyLifeComponent {
    HitResult hit(Hit& hit) override { return std::printf("hurts the queen %x %x\n", bits(hit.m_damage), hit.m_kinds), answer; }
};
uint32_t tags = 0;                                   // that the action at play has
std::optional<Matrix> joint;

struct Laid {                                        // a bomb, or a wave of energy
    CEntity entity;
    CComponent updater;
    std::unique_ptr<CWeaponMovement> moves;
};
template <typename Kind>
struct Wave : Kind {
    void show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId& name) override {
        std::printf("shows %x %x %x %x %x %x %x '%s'\n", bits(at.x), bits(at.y), bits(at.z), bits(angles.x), bits(angles.y), bits(angles.z), bits(scale.x), name.c_str());
    }
    void did_no_harm(const Vector3& at, const Vector3& angles) override { std::printf("no harm %x %x %x %x %x %x\n", bits(at.x), bits(at.y), bits(at.z), bits(angles.x), bits(angles.y), bits(angles.z)); }
};
struct Ability : CAbility {                          // nothing is shown and no script hears of it
    Ability(const AbilityKind& kind) : CAbility(kind) {
        for (uint32_t each = kLocked; each < kNoState; ++each) m_states.add({each, nullptr, nullptr, nullptr});
        ask(kReady);
    }
};
const AbilityKind kKinds[] = {{StringId("ScanningPulse"), StringId()}, {StringId("PhaseDisplacement"), StringId()}, {StringId("EnergyShield"), StringId()}};

bool plays(const char* name, uint32_t flags, float seconds) { return std::printf("plays %s %x %x\n", name, flags, bits(seconds)), true; }

}  // namespace

bool msr::game::action_has(const CEntity&, const char* name) {
    return (tags & 1 && !std::strcmp(name, "Queen Bomb Core Damage")) || (tags & 2 && !std::strcmp(name, "Queen Power Bomb Core Damage"));
}
bool msr::game::matrix_of_joint(const CEntity&, const StringId& name, Matrix* out) { return joint && name == StringId("C01_Body_Ch") ? *out = *joint, true : false; }
bool msr::game::place_of_joint(const CEntity&, const StringId& name, Vector3* out) { return joint && name == StringId("body") ? *out = Vector3{joint->rows[0][3], joint->rows[1][3], joint->rows[2][3]}, true : false; }
const StringId* msr::game::second_joint(const CEntity&) { return nullptr; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return plays(name, flags, -1); }
bool msr::game::start_action(const CEntity&, const ActionAsked& asked) { return plays(asked.name.c_str(), 0, asked.seconds); }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;                         // all of these stay to the end
    lua::hooks.print = [](const char* text) { std::fputs(text, stdout); };
    lua::g_state = lua::new_state();
    lua::open_libraries(lua::g_state);
    if (luaL_dostring(lua::g_state, "CurrentScenario = {OnQueenDead = function(one) print('calls CurrentScenario.OnQueenDead ' .. type(one)) end, LaunchQueenSpitCutscene = function() print('calls CurrentScenario.LaunchQueenSpitCutscene') end, LaunchQueenSpitPowerBombCutscene = function() print('calls CurrentScenario.LaunchQueenSpitPowerBombCutscene') end}")) return 1;

    CEntity &entity = *new CEntity, &samus = *new CEntity, &inside = *new CEntity, &filmed = *new CEntity, &bomb = *new CEntity;
    queen = &entity;
    auto& settings = *new CCharClassQueenAIComponent;
    auto& life = *new HerLife;
    auto& input = *new CInputComponent;
    auto& colliders = *new CCollisionComponent;
    auto& abilities = *new CAbilityComponent;
    auto& says = *new CCharClassAbilityComponent;
    says.name = StringId("ABILITY");
    abilities.settings = &says;
    auto& aeion = *new CSpecialEnergyComponent;
    auto& its = *new CCharClassComponent;
    its.name = StringId("SPECIALENERGY");
    aeion.settings = &its;
    for (const AbilityKind& each : kKinds) abilities.m_abilities.push_back(std::make_unique<Ability>(each)), abilities.m_abilities.back()->m_part = &abilities;
    abilities.m_can_be_used = true;
    entity.ways[size_t(Way::kCollision)] = &colliders, entity.ways[size_t(Way::kAnimation)] = new CAnimationComponent;
    colliders.entity = &entity;
    for (CComponent* const each : std::initializer_list<CComponent*>{&life, &input, &abilities, &aeion}) each->entity = &samus;
    samus.ways[size_t(Way::kLife)] = &life, samus.ways[size_t(Way::kInput)] = &input;
    auto& camera = *new CCameraComponent;
    auto& watches = *new CQueenGrappleCameraCtrl;
    auto& blow = *new CSynchronizedBlockCameraCtrl;
    watches.m_name = StringId("QUEENGRAPPLE"), blow.m_name = StringId("SYNCRONIZEDBLOCK");
    watches.m_enabled = false;                       // so that it isn't begun
    camera.m_controllers.append(&watches), camera.m_controllers.append(&blow);
    camera.entity = &filmed, filmed.ways[size_t(Way::kCamera)] = &camera;
    game_entities().m_stepped.m_entities.append(&filmed);

    auto& queens_life = *new QueensLife;
    queens_life.entity = &entity, entity.ways[size_t(Way::kLife)] = &queens_life;
    auto& flashes = *new CFXComponent;
    flashes.entity = &inside, inside.ways[size_t(Way::kFX)] = &flashes;
    colliders.m_rows.emplace_back().m_collider = std::make_unique<Collider>();
    colliders.m_rows.back().m_goes_along = false;
    Collider& skin = *colliders.m_rows.back().m_collider;
    skin.m8A = 1, skin.m_layers = 2;
    g_game->m_first_fade.m_rectangle = new FadeRectangle;
    Laid* laid = nullptr;

    CQueenAIComponent* ai = nullptr;
    CMorphBallMovement* ball = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "numbers") {
            settings.m_shows_pull = words.next();
            for (float* const each : {&settings.m_most_grappled, &settings.m_most_stun_damage, &settings.m_most_stunned, &settings.m_inside_damage_every, &settings.m_most_inside, &CTunableCharClassAttackComponent::s_tunable.queen_inside}) *each = words.real();
            std::puts("."), std::fflush(stdout);
            continue;
        } else if (what == "new") {
            laid = nullptr;
            ai = new CQueenAIComponent;
            ai->take_settings(&settings, false);
            ai->entity = &entity, entity.ways[size_t(Way::kAI)] = ai;
            ai->m_inside = EntityHandle(&inside);
            ball = new CMorphBallMovement;
            ball->entity = &samus;
            ball->m_comes_down = 0;
            colliders.is_enabled = true, inside.on = false;
            watches.m_queen = EntityHandle(), watches.m_is_over = false, blow.m_time_left = 0;
            abilities.m_chosen = nullptr;
            for (const auto& each : abilities.m_abilities) each->make_available(true), each->m_is_on = each->m_can_be_chosen = true;
            inside.put_at({0, 0, 0}), inside.face({0, 0, 0});
            samus.put_at({0, 0, 0}), samus.face({0, 0, 0});
            input.ignore_nothing();
        } else if (what == "stands") {
            entity.place.put_at(words.place()), samus.place.put_at(words.place());
            const uint32_t who = words.next();
            ball->in_air = words.next();
            life.m_most = 99, life.set_life(words.real(), false);
            g_game->m_power_bomb = words.next() ? Handle<CEntity>(&bomb) : Handle<CEntity>();
            filmed.ways[size_t(Way::kCamera)] = words.next() ? &camera : nullptr;
            ai->m_stun_damage = words.real(), ai->m_ahead = int32_t(words.next());
            game_entities().m_player = who & 1 ? EntityHandle(&samus) : EntityHandle();
            game_entities().m_second_player = who & 2 ? EntityHandle(&samus) : EntityHandle();
            samus.ways[size_t(Way::kMorphBallMovement)] = who & 2 ? ball : nullptr;
            watches.m_queen = EntityHandle(), watches.m_is_over = false, blow.m_time_left = 1;
        } else if (what == "abilities") {
            samus.parts.clear();
            if (words.next()) samus.parts.append(&abilities), samus.parts.append(&aeion);
            const uint32_t which = words.next();
            abilities.m_chosen = which ? abilities.m_abilities[which - 1].get() : nullptr;
            aeion.m_amount = words.real();
            const uint32_t on = words.next();
            for (uint32_t i = 0; i < 3; ++i) abilities.m_abilities[i]->m_is_on = on >> i & 1;
            ball->moves_as = BallWay(words.next());
            input.ignore_nothing();
        } else if (what == "pull") {
            ai->pull_begins(samus);
        } else if (what == "stage") {
            const int32_t stage = int32_t(words.next());
            ai->pulled(samus, stage, int32_t(words.next()));
        } else if (what == "ends") {
            ai->pull_ends(samus, words.next());
        } else if (what == "push") {
            const float seconds = words.real();
            float across = words.real();
            ai->push_away(seconds, samus, across);
            std::printf("pushed %x\n", bits(across));
        } else if (what == "takes") {
            ai->takes_in();
        } else if (what == "lets") {
            ball->hold_inside(nullptr);
        } else if (what == "hurts") {                // how near she is to spitting it out, and whether she can be hurt
            ai->m_angry_at = int32_t(words.next()), ai->m_damage_inside = words.real();
            CTunableCharClassQueenAIComponent::s_tunable.inside_max_damage = words.real();
            queens_life.m_most = 9000, queens_life.set_life(9000, false);
            queens_life.m_state = words.next() ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
            answer = HitResult(words.next()), tags = words.next();
            const bool has_joint = words.next();
            Matrix its = scale_matrix(1, 1, 1);
            for (auto& row : {0, 1, 2})
                for (float& each : its.rows[row]) each = words.real();
            joint = has_joint ? std::optional(its) : std::nullopt;
            samus.ways[size_t(Way::kModelUpdater)] = has_joint || words.next() ? new CComponent : nullptr;
            flashes.m_hurt_left = 0;
        } else if (what == "harmed") {
            Hit hit;
            hit.m_damage = words.real();
            ai->was_hurt(hit);
            std::printf("harm %x inside %x\n", bits(ai->m_stun_damage), bits(ai->m_damage_inside));
        } else if (what == "bombed" || what == "power_bombed") {
            what == "bombed" ? ai->bomb_went_off_inside() : ai->power_bomb_went_off_inside();
        } else if (what == "board") {                // what was noted before: nothing, no or yes
            g_game->m_volatile_board.lock(false), g_game->m_volatile_board.clear();
            if (const uint32_t noted = words.next()) g_game->m_volatile_board.set(StringId("Boss").hash(), StringId("QueenDeadByBomb"), noted == 2);
            g_game->m_volatile_board.lock(words.next());
        } else if (what == "dies") {                 // by what, who there is, and what is hers
            static CInventoryComponent items;
            Hit hit;
            hit.m_kinds = words.next();
            const bool has_items = words.next(), has_inside = words.next(), has_balls = words.next();
            CEntity balls, arcs[3];
            CComponent parts[3];
            EntityLists& all = game_entities();
            items.entity = &samus, samus.ways[size_t(Way::kInventory)] = has_items ? &items : nullptr;
            items.set(StringId("ITEM_METROID_COUNT"), 0);
            ai->m_inside = has_inside ? EntityHandle(&inside) : EntityHandle();
            ai->m_balls = has_balls ? ObjectRef(&balls) : ObjectRef();
            ai->m_arcs.clear();
            for (uint32_t i = 0, count = words.next(); i < count; ++i) {
                const uint32_t how = words.next();   // 0: it is gone, 1: there, 2: without an entity
                parts[i].entity = how == 1 ? &arcs[i] : nullptr;
                ai->m_arcs.emplace_back(how ? &parts[i] : nullptr);
            }
            ai->died(hit);
            for (const CEntity* const each : all.m_going) std::printf("deletes %s\n", each == &entity ? "her" : each == &inside ? "inside" : each == &balls ? "balls" : each >= arcs && each < arcs + 3 ? std::string("arc ").append(1, char('0' + (each - arcs))).c_str() : "?");
            all.m_going.clear();
            entity.is_going = inside.is_going = false;
            bool by_bomb = false;
            const char kind = g_game->m_volatile_board.kind_of(StringId("Boss").hash(), StringId("QueenDeadByBomb"));
            g_game->m_volatile_board.get(StringId("Boss").hash(), StringId("QueenDeadByBomb"), &by_bomb);
            std::printf("noted %c %d metroids %.0f inside %d\n", kind, by_bomb, double(items.amount(StringId("ITEM_METROID_COUNT"))), ai->m_inside.get() != nullptr);
            ai->m_inside = EntityHandle(&inside), ai->m_balls.clear(), ai->m_arcs.clear();
            samus.ways[size_t(Way::kInventory)] = nullptr;
        } else if (what == "shown") {                // the last scene's ball, as its action asks
            struct Seen : CComponent {
                bool is = true;
                void set_visible(bool visible) override { is = visible; }
            };
            auto& seen = *new Seen;
            auto& one = *new CEntity;                // all three stay
            auto& hears = *new CCallbacksComponent;
            one.parts.append(&seen);
            CAnimatedNode* const node = nullptr;
            hears.entity = &one;
            hears.happened(64, nullptr, *node);
            std::printf("seen %d\n", seen.is);
        } else if (what == "made") {
            static const auto kinds = new CCharClassWeaponMovement;
            laid = new Laid;
            switch (words.next()) {
                case 0: laid->moves = std::make_unique<CBombQueenMovement>(); break;
                case 1: laid->moves = std::make_unique<CPowerBombQueenMovement>(); break;
                case 2: laid->moves = std::make_unique<Wave<CEnergyWaveMovement>>(); break;
                default: laid->moves = std::make_unique<Wave<CEnergyWaveQueenMovement>>(); break;
            }
            laid->moves->settings = kinds, laid->moves->entity = &laid->entity;
            laid->entity.ways[size_t(Way::kMovement)] = laid->moves.get(), laid->entity.on = true, laid->entity.waits_for_group = false;
            laid->moves->renew(), laid->moves->start();
        } else if (what == "renews") {
            laid->moves->renew();
        } else if (what == "turned_on") {
            laid->moves->turned_on();
        } else if (what == "hits") {
            laid->moves->m_hit.m_damage = words.real(), laid->moves->m_hit.m_kinds = words.next();
        } else if (what == "waits") {
            auto& bomb = dynamic_cast<CBombMovement&>(*laid->moves);
            bomb.m_waits_for = words.real(), bomb.m_stays_for = words.real();
            if (auto* const its = dynamic_cast<CPowerBombMovement*>(&bomb)) its->m_farthest_reach = words.real();
        } else if (what == "laid") {
            laid->entity.mC0 = words.real(), samus.mC0 = words.real();
            Vector3 at{1, 1, 1}, angles{1, 1, 1};
            samus.ways[size_t(Way::kMovement)] = ball;
            dynamic_cast<CBombMovement&>(*laid->moves).where_laid(samus, &at, &angles);
            samus.ways[size_t(Way::kMovement)] = nullptr;
            std::printf("laid %x %x %x turned %x %x %x\n", bits(at.x), bits(at.y), bits(at.z), bits(angles.x), bits(angles.y), bits(angles.z));
        } else if (what == "goes_off") {
            laid->moves->step(words.real());
        } else if (what == "wave") {
            auto& its = dynamic_cast<CEnergyWaveMovement&>(*laid->moves);
            laid->entity.place.put_at(words.place()), its.way = words.place(), its.how_much = words.real(), its.m_velocity = words.place(), its.m_beside = words.place();
            its.m_target = words.next() ? EntityHandle(&entity) : EntityHandle();
            its.m_joint = StringId(words.next() ? "body" : "");
            if (auto* const hers = dynamic_cast<CEnergyWaveQueenMovement*>(&its)) hers->m_leaves_ball = words.next();
            else words.next();
            its.m_left = words.real(), its.m_layers = uint16_t(words.next()), entity.on = words.next(), entity.waits_for_group = false;
        } else if (what == "remembers") {
            dynamic_cast<CProjectileMovement&>(*laid->moves).remember_place(words.real());
        } else if (what == "goes") {
            Vector3 to = laid->moves->origin;
            dynamic_cast<CProjectileMovement&>(*laid->moves).go_on(words.real(), to);
            std::printf("to %x %x %x\n", bits(to.x), bits(to.y), bits(to.z));
        } else if (what == "over") {
            std::printf("over %d\n", dynamic_cast<CProjectileMovement&>(*laid->moves).is_over(words.real()));
        } else if (what == "strikes") {
            std::printf("struck %d\n", int(laid->moves->strike(entity)));
        } else if (what == "meets") {
            Touch touch;
            touch.m_collider = Handle<Collider>(&skin);
            touch.m_contact.m_at = words.place(), touch.m_contact.m_toward = {5, 5, 5}, touch.m_contact.m_normal = {5, 5, 5};
            CEntity& whom = words.next() ? entity : inside;
            std::printf("ends %d", dynamic_cast<CProjectileMovement&>(*laid->moves).hit_entity(touch, whom));
            const Hit& hit = laid->moves->m_hit;
            const Contact& at = hit.m_contact;
            std::printf(" %x %x %x %x %x %x %x %x %x %x touched %d\n", hit.m_edge, bits(at.m_at.x), bits(at.m_at.y), bits(at.m_at.z), bits(at.m_toward.x), bits(at.m_toward.y), bits(at.m_toward.z), bits(at.m_normal.x), bits(at.m_normal.z), at.m_says, hit.m_touched == &skin);
        } else if (what == "step") {
            ai->m_states.step(*ai, words.real());
        }
        const auto put = [](const Vector3& v) { std::printf(" %x %x %x", bits(v.x), bits(v.y), bits(v.z)); };
        if (laid) {
            std::printf("flash %x going %d", bits(flashes.m_hurt_left), laid->entity.is_going);
            if (const auto* const its = dynamic_cast<const CBombMovement*>(laid->moves.get())) std::printf(" off %d waited %x stayed %x", its->m_went_off, bits(its->m_waited), bits(its->m_stayed));
            if (const auto* const its = dynamic_cast<const CBombQueenMovement*>(laid->moves.get())) std::printf(" hurts %d since %x", its->m_hurts_her, bits(its->m_since));
            if (const auto* const its = dynamic_cast<const CPowerBombQueenMovement*>(laid->moves.get())) std::printf(" hurts %d reach %x grows %d", its->m_hurts_her, bits(its->m_reach), its->m_grows);
            if (const auto* const its = dynamic_cast<const CEnergyWaveMovement*>(laid->moves.get()))
                std::printf(" way %x %x %x speed %x away %x velocity %x %x %x left %x", bits(its->way.x), bits(its->way.y), bits(its->way.z), bits(its->how_much), bits(its->m_away), bits(its->m_velocity.x), bits(its->m_velocity.y), bits(its->m_velocity.z), bits(its->m_left));
            if (const auto* const its = dynamic_cast<const CEnergyWaveQueenMovement*>(laid->moves.get())) std::printf(" leaves %d ahead %x", its->m_leaves_ball, bits(its->m_ahead));
            std::puts("");
        }
        std::printf("is %u left %x drags %d %x hurts %x in %x ahead %d camera %d %x %d solid %d inside %d", ai->m_states.soon(), bits(ai->m_state_left), ai->m_drags, bits(ai->m_dragged_for), bits(ai->m_hurts_in), bits(ai->m_inside_for),
                    ai->m_ahead, watches.m_is_over, bits(blow.m_time_left), watches.m_queen.get() == &entity, colliders.is_enabled, inside.on);
        put(inside.place.place()), put(inside.place.angles());
        std::printf("\nball %d %d%d down %x at", ball->is_inside_queen(), ball->m_was_in, ball->m_is_led_in, bits(ball->m_comes_down));
        put(samus.place.place()), std::printf(" turned"), put(samus.place.angles());
        std::printf(" ignores %d rolls %d chosen '%s' before '%s'", input.m_ignored.anything(), ball->moves_as == BallWay::kRolls, abilities.m_chosen ? abilities.m_chosen->m_kind->m_name.c_str() : "", ball->m_ability_before.c_str());
        const char* const names[] = {"scan", "slow", "armor"};
        for (uint32_t i = 0; i < 3; ++i) std::printf(" %s %d%d%d", names[i], abilities.m_abilities[i]->m_can_be_chosen, abilities.m_abilities[i]->m_is_available, abilities.m_abilities[i]->m_is_on);
        std::puts("\n."), std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);
}

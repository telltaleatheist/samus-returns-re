// A trail from its beginning until it is put away, on the requests of tests/world/trail_begins.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <vector>

#include "arachnus_parts.h"
#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/skeleton.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/actor_classes.h"
#include "game/world/audio_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/model_component.h"
#include "game/world/script_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/trail_collision.h"
#include "game/world/tsumuri_ai.h"
#include "game/world/tsumuri_trail.h"
#include "sounds_noted.h"

namespace {

// The file of an actor without parts.
struct Actors : file::Storage {
    static std::vector<uint8_t> made(const std::string& path) {
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const std::string& what) { to.write(what.c_str(), uint32_t(what.size() + 1)); };
        text("MSAD123"), text(path), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{0});
        put(int32_t{0}), put(int32_t{0});
        std::vector<uint8_t> data(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return *out = made(path), file::Status::Ok; }
    file::Status size(const std::string& path, uint64_t* out) override { return *out = made(path).size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

// The effect of the trail, and what is done with it.
struct Shown : EffectInPass {
    ParticleSystem born;
    int again = 0;
    Vector3 angles{0, 0, 0};
    Shown() { m_on = born.m_emits = false; }
    ParticleSystem* particles() override { return &born; }
    void restart() override { ++again; }
    void set_angles(const Vector3& its) override { angles = its; }
};

// The parts of the trail's actor as its class makes them.
const char* effect_name = "";
struct Effects : CFXComponent {
    static CClass s_class;
    static void declare(Declare<Effects>&) {}
    const CClass* get_class() const override { return &s_class; }
    Shown* shown = new Shown;
    Effects() {
        m_kept.push_back({.m_effect = new HeldEffect(std::unique_ptr<EffectObject>(shown), HeldEffect::kOfParticles), .m_name = StringId(effect_name)});
    }
};
constinit CClass Effects::s_class = a_class<Effects, CFXComponent>("ProbeEffects");
struct Sounds : SoundsNoted {
    static CClass s_class;
    static void declare(Declare<Sounds>&) {}
    const CClass* get_class() const override { return &s_class; }
};
constinit CClass Sounds::s_class{"ProbeSounds", &CAudioComponent::s_class, &kClassCode<Sounds>};   // so that it is the one that is heard
struct Script : CScriptComponent {
    static CClass s_class;
    static void declare(Declare<Script>&) {}
    const CClass* get_class() const override { return &s_class; }
    Script() { m_name = String("TrailScript"); }
};
constinit CClass Script::s_class = a_class<Script, CScriptComponent>("ProbeScript");

// The creature's model with the joint that the trail comes out of.
struct Model : CModelUpdaterComponent {
    DrawnModel item;
    Matrix place = scale_matrix(1, 1, 1);
    bool there = true;
    Joint* joint = nullptr;
    Model() {
        auto* const object = new ModelObject;
        auto* const skeleton = static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton)));   // else it takes a model's file
        joint = &(*new (&skeleton->m_joints) std::vector<Joint>(1))[0];
        skeleton->m_settled = true;
        object->m_skeleton.reset(skeleton);
        item.m_drawn = object;
        joint->m_place = &place;
    }
    DrawnModel* drawn_model() override { return there ? &item : nullptr; }
};

lua_Number sound_numbers[6];
uint32_t sound_has = 0;
int sound_properties(lua_State* L) {
    static constexpr const char* kNames[] = {"fRelativeGain", "fRadiusMinAtt", "fRadiusMaxAtt", "fPitch", "fFadeInTime", "fFadeOutTime"};
    lua_newtable(L);
    for (int i = 0; i < 6; ++i)
        if (sound_has >> i & 1) lua_pushnumber(L, sound_numbers[i]), lua_setfield(L, -2, kNames[i]);
    if (sound_has & 64) lua_pushstring(L, "another.wav"), lua_setfield(L, -2, "sSoundId");
    else if (sound_has & 128) lua_pushnumber(L, 7), lua_setfield(L, -2, "sSoundId");
    return 1;
}

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity&, const char*) { return false; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("plays '%s' %u\n", name, flags), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    build_classes();
    for (CClass* const each : {&Effects::s_class, &Sounds::s_class, &Script::s_class}) each->build(), const_cast<ClassTable&>(class_table()).add(each);
    crt::set_game_float_mode();
    g_game = new GameObject;
    lua_State* const L = lua::g_state = lua::new_state();
    Actors storage;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &storage))->open();
    auto& classes = *new ActorClasses(files);
    classes.load(StringId("slime"), "memory:slime");
    CCharClass& slime = *classes.find(StringId("slime"));

    CEntity &entity = *new CEntity, &points = *new CEntity, &groups = *new CEntity;   // these stay to the end
    points.name = StringId("its point");
    auto& ai = *new CTsumuriAIComponent;
    ai.entity = &entity;
    auto& other_ai = *new CAIComponent;
    other_ai.entity = &entity;
    auto& model = *new Model;
    auto& animation = *new CAnimationComponent;
    CEnemyMovement* const moves[] = {new CEnemyMovement, new CEnemyMovement};
    CCharClassComponent of_point, of_group;
    of_point.name = StringId("SPAWNPOINT"), of_group.name = StringId("SPAWNGROUP");
    auto* const point = new CSpawnPointComponent;
    auto* const group = new CSpawnGroupComponent;
    point->settings = &of_point, group->settings = &of_group;
    points.add(std::unique_ptr<CComponent>(point)), groups.add(std::unique_ptr<CComponent>(group));
    game_entities().m_stepped.add(points.name, &points);

    CCharClassTrailAttack settings;
    auto& plain = *new CTrailAttack;
    auto& drools = *new CTsumuriAcidDroolAttack;
    CTrailAttack* attack = &plain;
    CEntity* made = nullptr;
    for (CTrailAttack* const each : {&plain, static_cast<CTrailAttack*>(&drools)}) each->m_entity = &entity, each->m_its_trail = &settings;
    const auto trail_of = [&] { return made ? dynamic_cast<CTrailCollision*>(made->way(Way::kCollision)) : nullptr; };
    const auto say_all = [&] {
        std::printf("leaves %d", attack->m_leaves), say(attack->m_began), say(attack->m_last), std::printf(" %x trail %d\n", bits(attack->m_gone), bool(attack->m_trail));
        if (const CTrailCollision* const its = trail_of()) {
            std::printf("line");
            for (const Polygon::Corner& each : its->m_line.m_corners) std::printf(" %x %x", bits(each.at.x), bits(each.at.y));
            std::printf(" closed %d speeds", its->m_line.m_closed);
            for (const float each : its->m_speeds) std::printf(" %x", bits(each));
            std::printf("\nlasts %x goes at %x from", bits(its->m_lasts), bits(its->m_goes_at)), say(its->m_began);
            std::printf(" fades %x for '%s' attack %d\n", bits(its->m_fade_out), its->m_effect.c_str(), its->m_attack == attack);
            for (const ColliderRow& row : its->m_rows)
                std::printf("collider '%s' '%s' %x goes along %d its line %d %u\n", row.m_name.c_str(), row.m_kind.c_str(), row.m_layers, row.m_goes_along, row.m_collider.get() == its->m_line_collider,
                            dynamic_cast<const PolygonsShape&>(*row.m_collider->m_shape).m_polygons.size());
        }
        if (const auto* const its = made ? dynamic_cast<const Effects*>(made->way(Way::kFX)) : nullptr) {
            const Shown& shown = *its->shown;
            std::printf("effect %d again %d born %d unseen %d at", its->m_kept[0].m_was_on || shown.m_on, shown.again, shown.born.m_emits, shown.m_can_be_unseen);
            say(shown.m_place.place()), say(shown.angles), std::puts("");
        }
    };

    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        if (what == "begins") {
            entity.ways = {};
            attack = in.next() ? &drools : &plain;
            attack->m_began = attack->m_last = {0, 0, 0}, attack->m_gone = 1;
            const uint32_t how = in.next(), heard = in.next();
            if (!in.next()) attack->m_entity = nullptr;
            attack->m_trail = in.next() ? EntityHandle(&groups) : EntityHandle();
            for (CEnemyMovement* const each : moves) each->listeners.clear();
            attack->m_moves.clear();
            if (heard) attack->m_moves = ObjectRef(moves[heard - 1]), moves[heard - 1]->tells(*attack);
            if (how) entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = moves[how - 1];
            attack->m_stopped = attack->m_leaves = true, attack->m_angles = {1, 2, 3};
            made = nullptr;
            attack->CTrailAttack::begins();
            std::printf("stopped %d turned", attack->m_stopped), say(attack->m_angles), std::printf(" told by %d %d trail %d\n", !moves[0]->listeners.empty(), !moves[1]->listeners.empty(), bool(attack->m_trail));
            attack->m_entity = &entity;
        } else if (what == "makes") {
            const uint32_t way = in.next(), has_ai = in.next();
            entity.ways[size_t(Way::kAI)] = has_ai == 0 ? nullptr : has_ai == 1 ? &other_ai : static_cast<CComponent*>(&ai);
            entity.ways[size_t(Way::kAnimation)] = in.next() ? &animation : nullptr;
            entity.made_by = in.next() == 1 ? points.name : StringId();
            point->m_group = in.next() ? EntityHandle(&groups) : EntityHandle();
            settings.m_actor = StringId(in.next() ? "slime" : "none");
            slime.parts.clear();
            const auto part = [&](const char* name, const char* component) {
                auto its = std::make_unique<CCharClassComponent>();
                its->name = StringId(name), its->component = StringId(component);
                slime.parts.push_back(std::move(its));
            };
            const uint32_t line_kind = in.next(), effect = in.next(), script = in.next();
            part("AUDIO", "ProbeSounds");
            if (line_kind) part("COLLISION", line_kind == 1 ? "CCollisionComponent" : line_kind == 2 ? "CTrailCollision" : "CTsumuriAcidDroolCollision");
            effect_name = effect == 2 ? "acid" : "another";
            if (effect) part("FX", "ProbeEffects");
            if (script) part("SCRIPT", "ProbeScript");
            settings.m_effect = StringId("acid");
            lua_newtable(L);
            if (script == 2) lua_pushcclosure(L, sound_properties, 0), lua_setfield(L, -2, "GetSoundProperties");
            lua_setglobal(L, "TrailScript");
            sound_has = in.next();
            for (lua_Number& each : sound_numbers) each = in.real();
            const uint32_t joint = in.next();
            entity.ways[size_t(Way::kModelUpdater)] = joint ? &model : nullptr;
            model.there = joint != 1;
            model.joint->m_name = StringId(joint == 3 ? "DC_FX" : "DC_Other");
            model.joint->m_in_model = in.matrix();
            settings.m_lasts = in.real(), settings.m_goes_at = in.real();
            const Vector3 at = in.vector();
            entity.place = {}, entity.place.put_at(at);
            const uint32_t given = in.next();
            const float lasts = in.real(), goes_at = in.real();
            ai.m_has_trail = true;
            game_entities().m_waiting.clear(), group->m_belongings.clear();   // those of before are left as they are
            if (way) attack->make_trail(at, given & 1 ? &lasts : nullptr, given & 2 ? &goes_at : nullptr);
            else attack->CTrailAttack::event_148();
            made = game_entities().m_waiting.empty() ? nullptr : game_entities().m_waiting[0];
            if (made) {
                std::printf("made '%s' waits %d at", made->name.c_str(), made->waits_for_group), say(made->place.place());
                std::printf("\nthe group has it %d\n", !group->m_belongings.empty() && group->m_belongings[0].get() == made);
            }
            say_all();
        } else if (what == "again") {                // it begins anew while its sound is heard
            static const StringId kName("electrify");
            const uint32_t layers = in.next();
            CTrailCollision* const its = trail_of();
            if (its && in.next()) its->m_sound = 0;  // it is over by then
            if (its) its->begin(kName, kName, uint16_t(layers));
            say_all();
        } else if (what == "extends") {
            const Vector3 by = in.vector();
            const bool turned = in.next();
            model.joint->m_in_model = in.matrix();
            attack->CTrailAttack::extend(by, turned, entity);
            say_all();
        } else if (what == "ends") {
            attack->CTrailAttack::ends();
            std::printf("told by %d %d\n", !moves[0]->listeners.empty(), !moves[1]->listeners.empty());
            say_all();
        } else if (what == "away") {
            if (!in.next()) if (CTrailCollision* const its = trail_of()) its->m_attack = nullptr;
            if (CTrailCollision* const its = trail_of()) its->put_away(), std::printf("has one %d, its line %d\n", ai.m_has_trail, its->find(StringId("electrify")) != nullptr);
            say_all();
        }
        say_sounds();
        std::puts(".");
    }
    std::_Exit(0);
}

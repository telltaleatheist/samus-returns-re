// Our entities on the requests of tests/world/entities.py and entity_lists.py, which have the original's side. stdin: a command to a line; stdout: what
// each does. The components are doubles, each a class of its own that says what it is asked and leaves the rest to CComponent.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/actor_class_parts.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"

using namespace msr;
using namespace msr::game;

namespace {
ClassTable table;
unsigned bits(float value) { return std::bit_cast<uint32_t>(value); }

constexpr int kDoubles = 256, kFunctions = 160;
struct Known { std::string name; std::vector<int> functions; };
std::array<Known, kDoubles> known;
std::array<CClass, kDoubles> records;
std::vector<std::string> functions;

void show_stream(MemoryStream& stream) {
    std::vector<uint8_t> bytes(stream.size());
    MemoryStream copy;
    if (stream.size()) copy.write(stream);
    copy.move_to(0);
    copy.read(bytes.data(), copy.size());
    for (const uint8_t byte : bytes) std::printf("%02x", byte);
}

template <int I> class Double final : public CComponent {
 public:
    const CClass* get_class() const override { return &records[I]; }
    void take_settings(CCharClassComponent* given, bool its_own) override { say("take"), CComponent::take_settings(given, its_own); }
    void start() override { say("start"), CComponent::start(); }
    void prepare() override { say("prepare"), CComponent::prepare(); }
    void set_params(MemoryStream& given) override { say("params"), CComponent::set_params(given); }
    void set_scenario_params(MemoryStream& given) override { say("scenario"), CComponent::set_scenario_params(given); }
    void set_trigger_params(MemoryStream& given) override { say("trigger"), CComponent::set_trigger_params(given); }
    void pre_begin_play() override { say("pre"), CComponent::pre_begin_play(); }
    void begin_play() override { say("begin"), CComponent::begin_play(); }
    void turned_on() override { say("on"), CComponent::turned_on(); }
    void turned_off() override { say("off"), CComponent::turned_off(); }
    void step(float delta) override { say("step"), CComponent::step(delta); }
    void correct_place(Vector3& place) override {
        say_at("correct", place);
        if (place.x > 0) place = {place.y, place.z, place.x};
    }
    void placed(const Vector3& at) override { say_at("placed", at); }
    void turned(const Vector3& angles) override { say_at("turned", angles); }
    int32_t call(FunctionCall& given) override {
        std::printf("call %s %s %s %s %d ", name(), settings->name.c_str(), given.part.c_str(), given.function.c_str(), given.m30);
        show_stream(given.arguments);
        std::printf("\n");
        const int32_t answer = CComponent::call(given);
        std::printf("answer %d\n", answer);
        return answer;
    }

 private:
    const char* name() const { return records[I].name; }
    void say(const char* what) const { std::printf("%s %s %s\n", what, name(), settings ? settings->name.c_str() : "-"); }
    void say_at(const char* what, const Vector3& v) const { std::printf("%s %s %08x %08x %08x\n", what, name(), bits(v.x), bits(v.y), bits(v.z)); }
};

template <int F> void call_named(CTypedObject& object, MemoryStream& given) {
    std::printf("function %s %s ", object.get_class()->name, functions[F].c_str());
    show_stream(given);
    std::printf("\n");
}
using Call = void (*)(CTypedObject&, MemoryStream&);
template <int... F> constexpr std::array<Call, sizeof...(F)> calls_of(std::integer_sequence<int, F...>) { return {call_named<F>...}; }
constexpr auto kCalls = calls_of(std::make_integer_sequence<int, kFunctions>());

template <int I> CTypedObject* create() {
    auto* const made = new Double<I>;
    made->set_defaults();
    return made;
}
template <int I> void declare(CClass& of) {
    for (const int f : known[I].functions)
        if (const StringId id(functions[f].c_str()); !of.function(id)) of.functions->push_back({id, "", nullptr, kCalls[f]});
}
template <int... I> constexpr std::array<ClassCode, sizeof...(I)> codes_of(std::integer_sequence<int, I...>) {
    return {ClassCode{create<I>, declare<I>, nullptr, 0}...};
}
constexpr auto kCodes = codes_of(std::make_integer_sequence<int, kDoubles>());
std::array<ClassCode, kDoubles> codes = kCodes;

void show(const CEntity& e) {
    const ObjectPlace& p = e.place;
    std::printf("entity %s %s %d %d %d %d %08x %08x %08x %08x %08x %08x %08x %08x %08x %u", e.name.c_str(), e.actor_class->name.c_str(), e.actor_class->users, e.m118,
                e.waits_for_group, e.on, bits(e.mC0), bits(e.mC4), bits(e.mC8), bits(e.mCC.x), bits(e.mCC.y), bits(e.mCC.z), bits(e.mD8), bits(e.mDC),
                bits(e.drift_factor), p.m_known);
    for (const auto& row : p.m_matrix.rows)
        for (const float number : row) std::printf(" %08x", bits(number));
    for (const Vector3& v : {p.m_angles, p.m_scale}) std::printf(" %08x %08x %08x", bits(v.x), bits(v.y), bits(v.z));
    std::printf("\n");
    std::map<const CComponent*, int> places;
    int count = 0;
    for (const CComponent* const part : e.parts) {
        places[part] = count++;
        std::printf("part %s %s %d %d %08x %08x %d %d %08x %d %d\n", part->get_class()->name, part->settings->name.c_str(), part->entity == &e, part->order,
                    bits(part->interval), bits(part->m14), part->is_enabled, part->enabled(), bits(part->m20), part->draws_debug, part->m25);
    }
    std::printf("ways");
    for (const CComponent* const way : e.ways) std::printf(" %d", way ? places.at(way) : -1);
    std::printf("\n");
}

std::vector<CEntity*> every;   // null once deleted
void show(const EntityLists& lists) {
    const auto place_of = [](const CEntity* entity) { return entity ? static_cast<int>(std::find(every.begin(), every.end(), entity) - every.begin()) : -1; };
    std::printf("lists stepped");
    for (uint32_t i = 0; i < lists.m_stepped.m_names.size(); ++i)
        std::printf(" %s=%d", lists.m_stepped.m_names.begin()[i].c_str(), place_of(lists.m_stepped.m_entities.begin()[i]));
    std::printf(" idle");
    for (uint32_t i = 0; i < lists.m_idle.m_names.size(); ++i)
        std::printf(" %s=%d", lists.m_idle.m_names.begin()[i].c_str(), place_of(lists.m_idle.m_entities.begin()[i]));
    std::printf(" enemies");
    for (const CEntity* const entity : lists.m_enemies) std::printf(" %d", place_of(entity));
    std::printf(" leaving");
    for (const EntityHandle& handle : lists.m_leaving) std::printf(" %d", place_of(handle.get()));
    std::printf(" waiting");
    for (const CEntity* const entity : lists.m_waiting) std::printf(" %d", place_of(entity));
    std::printf(" marks");
    for (const CEntity* const entity : every) entity ? std::printf(" %s:%d%d", entity->name.c_str(), entity->is_new, entity->steps_with_enemies) : std::printf(" -");
    std::printf("\n");
}

Vector3 read_vector(std::istringstream& words) {
    uint32_t w[3]{};
    for (uint32_t& word : w) words >> std::hex >> word >> std::dec;
    return {std::bit_cast<float>(w[0]), std::bit_cast<float>(w[1]), std::bit_cast<float>(w[2])};
}

}  // namespace

namespace msr {
const ClassTable& class_table() { return table; }   // in place of the one in classes.cpp
}  // namespace msr

int main() {
    for (CClass* const own : std::initializer_list<CClass*>{
             &CCharClassComponent::s_class, &CCharClassModelUpdaterComponent::s_class, &CCharClassAnimationComponent::s_class, &CCharClassFXComponent::s_class,
             &CCharClassCollisionComponent::s_class, &CCharClassMenuAnimationChangeComponent::s_class, &CComponent::s_class}) {
        own->build();
        table.add(own);
    }
    lua::g_state = luaL_newstate();
    std::map<std::string, std::unique_ptr<CCharClass>> actors;
    auto kept_lists = std::make_unique<EntityLists>();
    std::unique_ptr<CEntity> entity;
    std::string line;
    int doubles = 0;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name, more;
        words >> what >> name;
        EntityLists& lists = *kept_lists;
        if (what == "actor") {
            words >> more;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < more.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(more.substr(i, 2), nullptr, 16)));
            auto& actor = actors[name] = std::make_unique<CCharClass>();
            if (!actor->read(data)) return 3;
            actor->name = StringId(name.c_str());   // as ActorClasses::use leaves it
            actor->users = 1;
        } else if (what == "function") {   // of the class that comes next
            known[static_cast<size_t>(doubles)].functions.push_back(static_cast<int>(functions.size()));
            functions.push_back(name);
        } else if (what == "class") {      // its parent comes before it
            const auto i = static_cast<size_t>(doubles++);
            bool creates = false;
            words >> more >> creates;
            known[i].name = name;
            if (!creates) codes[i].create = nullptr;
            const CClass* parent = &CComponent::s_class;
            for (const CClass& other : records)
                if (other.name && more == other.name) parent = &other;
            records[i] = {known[i].name.c_str(), parent, &codes[i]};
        } else if (what == "classes") {
            for (int i = 0; i < doubles; ++i) {
                records[static_cast<size_t>(i)].build();
                table.add(&records[static_cast<size_t>(i)]);
            }
        } else if (what == "factors") {
            auto& t = CTunableAbilityPhaseDisplacement::s_tunable;
            for (float* const factor : {&t.alpha_factor, &t.gamma_factor, &t.zeta_factor, &t.omega_factor, &t.queen_factor, &t.ridley_factor, &t.manic_miner_bot_factor})
                *factor = std::stof(name), words >> name;
        } else if (what == "make") {
            int flags = 0;
            words >> more >> flags;
            entity.reset(make_entity(lists, more.c_str(), actors.at(name).get(), static_cast<uint8_t>(flags)));
            show(*entity);
        } else if (what == "put" || what == "face") {   // `name`: whether its movement may correct it
            const Vector3 given = read_vector(words);
            what == "put" ? entity->put_at(given, name == "1") : entity->face(given);
            show(*entity);
        } else if (what == "matrix") {     // as if it had been given one, with its place
            for (auto& row : entity->place.m_matrix.rows)
                for (float& number : row) number = std::bit_cast<float>(static_cast<uint32_t>(std::stoul(name, nullptr, 16))), words >> name;
            entity->place.m_known = ObjectPlace::kMatrix;
        } else if (what == "fresh") {      // another game object
            kept_lists = std::make_unique<EntityLists>();
            every.clear();
        } else if (what == "new") {
            int flags = 0;
            words >> flags >> more;
            every.push_back(make_entity(lists, more.c_str(), actors.at(name).get(), static_cast<uint8_t>(flags)));
            show(lists);
        } else if (what == "find") {
            int flags = 0;
            words >> flags;
            const CEntity* const found = lists.find(StringId(name == "-" ? "" : name.c_str()), static_cast<uint8_t>(flags));
            std::printf("found %d\n", found ? static_cast<int>(std::find(every.begin(), every.end(), found) - every.begin()) : -1);
        } else if (what == "settle") {
            lists.settle();
            show(lists);
        } else if (what == "add" || what == "remove" || what == "delete" || what == "rename" || what == "going") {
            CEntity*& one = every[static_cast<size_t>(std::stoi(name))];
            words >> more;
            if (what == "add") lists.add(one);
            if (what == "remove") lists.remove(one);
            if (what == "delete") delete one, one = nullptr;
            if (what == "rename") one->name = StringId(more.c_str());
            if (what == "going") one->is_going = more != "0", one->mE4 = more == "2";
            show(lists);
        } else if (what == "group") {
            entity->group = name == "1" ? &table : nullptr;
        } else if (what == "turn") {
            entity->turn(name == "1");
            show(*entity);
        } else if (what == "enable") {
            words >> more;
            entity->parts[static_cast<uint32_t>(std::stoi(name))]->enable(more == "1");
            show(*entity);
        } else if (what == "ask") {
            words >> more;
            FunctionCall given;
            given.part = StringId(name == "-" ? "" : name.c_str());
            given.function = StringId(more.c_str());
            entity->call(given);
            std::printf("asked ");
            show_stream(given.arguments);
            std::printf("\n");
        } else if (what == "drop") {
            const CCharClass* const of = entity->actor_class;
            entity.reset();
            std::printf("users %d\n", of->users);
        }
    }
    return 0;
}

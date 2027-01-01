// The life part of an entity on the requests of tests/world/life.py, which has the original's side. stdin: a command to a line; stdout: what happened, the
// part, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "no_actions.h"
#include "game/world/ai_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/item_life.h"

using namespace msr;
using namespace msr::game;

namespace {

std::set<std::string> tags;
CEntity* player;
float number(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Colliders : CComponent {
    void turned_on() override { std::puts("into the space"); }
    void turned_off() override { std::puts("out of the space"); }
};
// What it is told, and then as it is.
template <class T> struct Told : T {
    HitResult hit(Hit& given) override {
        if constexpr (std::is_same_v<T, CItemLifeComponent>) return T::hit(given);
        else return HitResult::kNothing;
    }
    void lost_all(float before, const Hit& hit) override { std::printf("lost all of %x %x\n", bits(before), bits(hit.m_damage)), T::lost_all(before, hit); }
    void died(CLifeComponent::State before, const Hit* hit) override {
        std::printf("died %d %d %d\n", int(before), hit && hit->m_by && hit->m_by == player, hit && hit->m_without_action), T::died(before, hit);
    }
    void came_alive(CLifeComponent::State before) override { std::printf("alive %d\n", int(before)), T::came_alive(before); }
};
struct Rule : BreakRule {
    bool answer = false;
    bool breaks(Hit& hit) override {
        std::printf("asked %x\n", bits(hit.m_damage));
        return answer;
    }
};

std::vector<uint8_t> bytes_of(const std::string& hex) {
    std::vector<uint8_t> all;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) all.push_back(uint8_t(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return all;
}

void show(const CLifeComponent& p) {
    std::printf("part %x %x %x %d %x %d %x %d %d %x %x '%s' '%s' %x %x %x %x %d\n", bits(p.m_most), bits(p.m_life), bits(p.m3C), p.m_keeps_last, bits(p.m44), p.m_cannot_be_hurt,
                bits(p.m_not_hurt_for), p.m_only_reacts, int(p.m_state), bits(p.m_alive_for), bits(p.m_dead_for), p.m_hit_joint.c_str(), p.m_when_hurt.c_str(), bits(p.m_hit_shift.x),
                bits(p.m_hit_shift.y), bits(p.m_hit_shift.z), bits(p.m_hurt_at), p.mB0);
}

}  // namespace

// In place of the game's, which would need an animation.
bool msr::game::action_has(const CEntity&, const char* tag) { return tags.contains(tag); }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity entity, hers;
    player = &hers;
    game_entities().m_player = EntityHandle(&hers);
    entity.on = true;
    CCharClassItemLifeComponent settings;
    CInventoryComponent items;
    Colliders colliders;
    Rule rule;
    std::unique_ptr<CLifeComponent> part;
    CItemLifeComponent* item = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return number(next()); };
        if (what == "new") {
            words >> text;
            item = nullptr;
            if (text == "item") part = std::make_unique<Told<CItemLifeComponent>>(), item = static_cast<CItemLifeComponent*>(part.get());
            else part = std::make_unique<Told<CCharacterLifeComponent>>();
            part->entity = &entity, part->settings = &settings;
        } else if (what == "poke") {
            CLifeComponent& p = *part;
            p.m_most = real(), p.m_life = real(), p.m3C = real(), p.m_keeps_last = next(), p.m44 = real(), p.m_cannot_be_hurt = next(), p.m_not_hurt_for = real();
            p.m_only_reacts = next(), p.m_state = CLifeComponent::State(next()), p.m_alive_for = real(), p.m_dead_for = real(), p.m_leaves_space = next(), p.m_hurt_at = real(), p.mB0 = next();
            p.m_hit_joint.set("DC_Root"), p.m_when_hurt.set("");
        } else if (what == "around") {                            // the tags of the action, whether there are colliders, and an inventory with what
            tags.clear();
            const uint32_t which = next();
            if (which & 1) tags.insert("Ignore Damage");
            if (which & 2) tags.insert("Ignore Death");
            entity.ways[size_t(Way::kCollision)] = which & 4 ? &colliders : nullptr;
            entity.ways[size_t(Way::kInventory)] = which & 8 ? &items : nullptr;
            CInventoryComponent fresh;
            const_cast<OrderedTable<uint32_t, float>&>(items.amounts()).clear();
            const float most = real(), life = real();
            if (which & 16) items.set(StringId("ITEM_MAX_LIFE"), most);
            if (which & 32) items.set(StringId("ITEM_CURRENT_LIFE"), life);
        } else if (what == "life") {
            part->set_life(real(), true);
        } else if (what == "most") {
            part->set_most(real());
        } else if (what == "die") {
            const uint32_t how = next();
            part->die(how & 1, how & 2);
        } else if (what == "lose_to") {
            Hit hit;
            hit.m_damage = real();
            std::printf("answers %d\n", int(part->lose_to(hit)));
        } else if (what == "step") {
            part->step(real());
        } else if (what == "gain_part") {
            std::printf("answers %d\n", part->gain_part(real()));
        } else if (what == "lose") {
            std::printf("answers %d\n", part->lose(real()));
        } else if (what == "lose_part") {
            std::printf("answers %d\n", part->lose_part(real()));
        } else if (what == "renew") {
            part->renew();
        } else if (what == "level") {
            part->level_changed();
        } else if (what == "params") {
            MemoryStream given;
            const float most = real();
            given.write(&most, 4);
            const uint32_t how = next();             // it has an AI part, and that has its settings
            CAIComponent ai;
            const CCharClassAIComponent its;
            ai.m_own = how > 1 ? &its : nullptr;
            entity.ways[size_t(Way::kAI)] = how ? &ai : nullptr;
            part->set_params(given);
            entity.ways[size_t(Way::kAI)] = nullptr;
        } else if (what == "lets") {
            std::printf("answers %d\n", int(part->lets_through(next(), nullptr)));
        } else if (what == "event") {                             // its kind; for both arguments: 2 for none, or what it says
            const auto kind = int16_t(next());
            NamedValues given;
            for (const char* const name : {"Launch Dead Animation", "Set Player As Instigator"})
                if (const uint32_t said = next(); said != 2) given.set(name_hash(name), said != 0);
            part->happened(kind, &given);
        } else if (what == "call" || what == "function") {
            std::string hex;
            std::getline(words, line);
            std::istringstream rest(line);
            int from_file = 0;
            rest >> text >> from_file >> hex;
            FunctionCall given;
            given.function = StringId(text.c_str()), given.m30 = from_file != 0;
            const std::vector<uint8_t> all = bytes_of(hex);
            given.arguments.write(all.data(), uint32_t(all.size()));
            if (what == "function") {
                call_function(*part, given.function, given.arguments);
            } else {
                if (!from_file) given.arguments.move_to(0);
                std::printf("answers %d", part->call(given));
                uint8_t held[0x200];
                given.arguments.move_to(0);
                const uint32_t size = given.arguments.read(held, sizeof held);
                std::printf(" ");
                for (uint32_t i = 0; i < size; ++i) std::printf("%02x", held[i]);
                std::printf("\n");
            }
        } else if (what == "factors") {
            using C = CCharClassItemLifeComponent;
            for (float C::*const which : {&C::m_power_beam, &C::m_wave_beam, &C::m_spazer_beam, &C::m_plasma_beam, &C::m_ice_beam, &C::m_charge_beam, &C::m_weapon_boost, &C::m_missile,
                                          &C::m_super_missile, &C::m_bomb, &C::m_screw_attack, &C::m_spin_attack})
                settings.*which = real();
        } else if (what == "item_hit") {                          // the entity's state, who is asked, what hits
            const uint32_t how = next();
            entity.is_going = how & 1, entity.on = how & 2, part->is_enabled = how & 4, entity.waits_for_group = how & 8;
            item->m_open_to = next();
            rule.answer = how & 32, item->m_rule = how & 16 ? &rule : nullptr;
            Hit hit;
            hit.m_kinds = next(), hit.m_damage = real();
            const HitResult result = part->hit(hit);
            std::printf("answers %d %x %d\n", int(result), bits(hit.m_damage), entity.is_going);
            entity.is_going = false, game_entities().m_going.clear();
        }
        show(*part);
        if (item) std::printf("open to %x\n", item->m_open_to);
        std::puts(".");
        std::fflush(stdout);
    }
}

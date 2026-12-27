// Our shared pool of pictures, and the pictures of our drops, on the requests of tests/world/picture_pool.py and drop_looks.py, which have the original's side. stdin: a request to a line, numbers as their bits in hexadecimal; stdout: what came of it, to a line too.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/graphics/picture_pool.h"
#include "game/graphics/scene.h"
#include "game/reflection/class_table.h"
#include "game/world/entity.h"
#include "game/world/flying_drops.h"

using namespace msr;
using namespace msr::game;

// One without a texture, in no pass.
HeldBillboards::~HeldBillboards() = default;
HeldBillboards* msr::game::hold_billboards(const StringId&, int32_t pass) {
    if (pass != kPassWorld) std::exit(1);
    auto* const held = new HeldBillboards;
    held->m_object.m_item->make_material();
    return held;
}

namespace {

constexpr int kThings = 4;
PictureStrip strips[kThings];
PictureMovement movements[kThings];
PictureCarrier carriers[kThings];
CEntity entities[kThings];
std::string told;

void say(uint32_t value) {
    char text[12];
    std::snprintf(text, sizeof text, "%x ", value);
    told += text;
}
void say(float value) { say(std::bit_cast<uint32_t>(value)); }
void say(const Vector3& v) { say(v.x), say(v.y), say(v.z); }
template <typename T, size_t N>
void say(const T (&all)[N]) { for (const T& each : all) say(each); }
template <typename T>
void say_which(const T* one, const T (&all)[kThings]) { say(one ? uint32_t(one - all) + 1 : 0); }

void say_drawn(const Billboard& b) {
    say(b.m_at), say(b.m_color);
    for (const uint32_t each : {uint32_t(b.m_column), uint32_t(b.m_row), uint32_t(uint8_t(b.m_across)), uint32_t(uint8_t(b.m_up)), uint32_t(b.m_turn)}) say(each);
}

void say_picture(const PooledPicture& p) {
    say(uint32_t(p.m_index)), say_which(p.m_carrier, carriers), say(uint32_t(p.m_shown)), say(uint32_t(p.m_steps)), say(p.m_place), say(uint32_t(p.m_turn));
    say_which(p.m_next_strip, strips), say_which(p.m_strip, strips), say(p.m_strip_time), say(p.m_size);
    const MovementPlayer& m = p.m_moves;
    say_which(m.m_next, movements), say(m.m_usual_factor), say_which(m.m_movement, movements), say(uint32_t(m.m_flags)), say(m.m_time), say(m.m_factor), say(m.m_shift), say(m.m_size), say(uint32_t(m.m_turn)), say(m.m_alpha);
    say(uint32_t(p.m_place_is_own)), say(p.m_columns), say(p.m_rows), say(p.m_color), say(p.m_color_now), say(p.m_fade_length), say(p.m_fade_left), say(p.m_fade_to), say(p.m_fade_from), say(uint32_t(p.m_hides_after_fade));
    say_drawn(*p.m_drawn);
}

void say_item(const HeldBillboards& its) {
    const BillboardItem& item = *its.m_object.m_item;
    say(uint32_t(its.m_object.m_can_be_unseen)), say(uint32_t(its.m_object.m_on)), say(item.m_room), say(item.m_piece), say(item.m_times);
    for (const int32_t each : item.m_blend) say(uint32_t(each));
    say(item.m_color), say(uint32_t(item.m_turned)), say(item.m_node.m0C);
    const resource::MaterialState& state = item.m_material.m_state;
    say(state.flags), say(uint32_t(state.depth_test)), say(uint32_t(state.depth_write)), say(state.blending);
}

// Of a drop's picture: all but what has no place in a line of numbers, whose strip and movement are said by their names.
void say_group(const PictureGroup& group, bool all) {
    for (const PooledPicture& p : group.m_pictures) {
        if (!all && !p.m_shown) continue;
        const MovementPlayer& m = p.m_moves;
        say(uint32_t(&p - group.m_pictures.data()));
        told += std::string(p.m_strip ? p.m_strip->m_name.c_str() : "-") + " " + (m.m_movement ? std::to_string(m.m_movement->m_places.size()) : "-") + " ";
        say(uint32_t(p.m_steps)), say(p.m_place), say(uint32_t(p.m_turn)), say(p.m_strip_time), say(p.m_size), say(m.m_time), say(m.m_factor), say(m.m_size), say(uint32_t(m.m_turn)), say(m.m_alpha);
        say(uint32_t(p.m_place_is_own)), say(p.m_color), say(p.m_color_now), say(p.m_fade_left), say_drawn(*p.m_drawn);
    }
}

void say_groups(bool all) {
    for (const int32_t id : {flying_drops().m_plain_pictures, flying_drops().m_lit_pictures}) {
        const PictureGroup& group = *picture_pool().group(id);
        say(uint32_t(id)), say(uint32_t(group.m_on)), say(uint32_t(group.m_held->m_object.m_on)), say_group(group, all);
    }
}

void say_movement(const char* bank) {
    const PictureMovement* const its = picture_pool().movement(StringId(bank), StringId("relax"));
    say(uint32_t(its->m_loops)), say(uint32_t(its->m_places.size())), say(uint32_t(its->m_sizes.size())), say(uint32_t(its->m_turns.size())), say(uint32_t(its->m_alphas.size()));
    for (const Vector3& each : its->m_places) say(each);
    for (const float each : its->m_sizes) say(each);
    for (const uint8_t each : its->m_turns) say(uint32_t(each));
    for (const float each : its->m_alphas) say(each);
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    PicturePool& pool = picture_pool();
    PictureGroup* group = nullptr;
    bool strip_stays = false, movement_stays = false;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        const auto reals = [&real](auto& all) { for (float& each : all) each = real(); };
        const auto pick = [](uint32_t which, auto& all) { return which ? &all[which - 1] : nullptr; };
        told.clear();
        if (what == "add") {
            crt::seed_random(next());
            const StringId texture(next() ? "some/texture" : "");
            PictureGroupSettings its;
            its.m_count = next(), its.m_columns = next(), its.m_rows = next(), reals(its.m_color), its.m_any_brightness = real(), reals(its.m_any_color);
            its.m_adds = next(), its.m_depth_test = next(), its.m_turned = next(), its.m_on = next();
            const int32_t id = pool.add(texture, its);
            say(uint32_t(id)), say(uint32_t(crt::random()));
            if (id >= 0) {
                group = pool.group(id);
                say(uint32_t(group->m_id)), say(uint32_t(group->m_on)), say_item(*group->m_held);
                for (const PooledPicture& each : group->m_pictures) say_picture(each);
                if (its.m_count % 2) {   // the others have nobody to ask
                    group->m_strip_ended = [&strip_stays](PooledPicture& p, const PictureStrip& its) { told += "strip ", say(uint32_t(&p - p.m_group->m_pictures.data())), say_which(&its, strips); return strip_stays; };
                    group->m_movement_ended = [&movement_stays](PooledPicture& p, const PictureMovement& its) { told += "movement ", say(uint32_t(&p - p.m_group->m_pictures.data())), say_which(&its, movements); return movement_stays; };
                }
            }
        } else if (what == "strip") {
            PictureStrip& its = strips[next()];
            its.m_name = StringId(("strip" + std::to_string(next())).c_str());
            its.m_count = next(), its.m_column = next(), its.m_row = next(), its.m_loops = next(), its.m_across = int32_t(next()), its.m_up = int32_t(next()), its.m_speed = real();
        } else if (what == "movement") {
            PictureMovement& its = movements[next()];
            its = {};
            its.m_name = StringId(("movement" + std::to_string(next())).c_str());
            its.m_loops = next();
            const uint32_t frames = next(), has = next();
            for (uint32_t i = 0; i < frames; ++i) {
                its.m_places.push_back(three());
                const float size = real(), alpha = real();
                const auto turn = uint8_t(next());
                if (has & 1) its.m_sizes.push_back(size);
                if (has & 2) its.m_turns.push_back(turn);
                if (has & 4) its.m_alphas.push_back(alpha);
            }
        } else if (what == "carrier") {
            const uint32_t which = next();
            PictureCarrier& its = carriers[which];
            its.m_entity = next() ? &entities[which] : nullptr;
            entities[which].place.put_at(three());
            its.m_shown = next(), its.m_scale = real(), its.m_place = three(), its.m_turn = uint8_t(next()), its.m_shift = three();
        } else if (what == "stays") {
            strip_stays = next(), movement_stays = next();
        } else if (what == "looks") {                        // all that the drops are given at the program's start
            crt::seed_random(next());
            flying_drops().make_pictures();
            for (const int32_t id : {flying_drops().m_plain_pictures, flying_drops().m_lit_pictures}) {
                say_item(*pool.group(id)->m_held);
                say(pool.group(id)->m_held->m_object.m_item->m_mix[1]);
            }
            say_groups(true);
            for (const char* const each : {"Spin", "Scl", "Sclfadein", "SpinScl"}) say_movement(each);
            say(uint32_t(crt::random()));
        } else if (what == "has") {
            std::string bank, name;
            words >> bank >> name;
            const PictureStrip* const its = pool.strip(StringId(bank.c_str()), StringId(name.c_str()));
            if (its) say(its->m_count), say(its->m_column), say(its->m_row), say(uint32_t(its->m_loops)), say(uint32_t(its->m_across)), say(uint32_t(its->m_up)), say(its->m_speed);
        } else if (what == "fly") {
            const DropKind kind = DropKind(next());
            const Vector3 toward = three();
            const float distance = real(), seconds = real();
            const Vector3 at = three();
            flying_drops().start({kind, &entities[0], toward, distance, StringId(""), {0, 0, 0}, {0, 0, 0}, seconds, false, false, false}, at, nullptr);
            say_groups(false), say(uint32_t(crt::random()));
        } else if (what == "drop") {
            FlyingDrop& its = flying_drops().m_drops[next()];
            const uint32_t how = next();
            if (how == 0) its.use(next());
            if (how == 1) its.show(next());
            if (how == 2) its.set_size(real());
            if (how == 3) its.set_opacity(real());
            if (how == 4) its.put_at(three());
            say(uint32_t(its.m_used)), say(uint32_t(its.m_shown)), say(its.m_at), say(its.m_opacity), say(its.m_size), say(uint32_t(its.m_pictures.size()));
        } else if (what == "all") {
            pool.step(real()), say_groups(false);
        } else if (what == "step") {
            pool.step(real());
            const BillboardsInPass& object = group->m_held->m_object;
            say(object.m_item->m_count), say(uint32_t(object.m_item->m_all == group->m_drawn.data())), say(uint32_t(object.m_refilled));
            for (const PooledPicture& each : group->m_pictures) say_picture(each);
        } else {
            PooledPicture& p = group->m_pictures[next()];
            if (what == "reset") p.reset();
            if (what == "place") p.set_place(three());
            if (what == "turn") p.set_turn(uint8_t(next()));
            if (what == "show") { const uint32_t which = next(); p.start_strip(pick(which, strips), next()); }
            if (what == "move") {
                const float factor = real();
                const PictureMovement* const its = pick(next(), movements);
                const uint32_t frame = next();
                p.m_moves.start(factor, its, frame, uint8_t(next()));
            }
            if (what == "fade") {
                float from[4], to[4];
                const float seconds = real();
                reals(from), reals(to);
                const bool show = next();
                p.fade(seconds, from, to, show, next());
            }
            if (what == "set") {
                p.m_carrier = pick(next(), carriers), p.m_place_is_own = next(), p.m_shown = next(), p.m_steps = next(), p.m_next_strip = pick(next(), strips), p.m_size = real();
                p.m_moves.m_next = pick(next(), movements), p.m_moves.m_usual_factor = real();
            }
            say(uint32_t(p.is_shown())), say_picture(p);
        }
        std::printf("%s\n", told.c_str());
        std::fflush(stdout);
    }
    pool.end();
}

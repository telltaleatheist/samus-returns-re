// Our models as effects in a pass, for tests/graphics/model_effect_in_pass.py: of each its middle, its radius and the three colors of each of its two materials, and what is done with it, each as eight words. After each it
// says how the object, its item and the colors stand, and for how long the item was stepped.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "crt/arm_float.h"
#include "effect_in_pass_said.h"
#include "game/graphics/drawer.h"
#include "game/graphics/model_effect_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/skeleton.h"
#include "game/resource/model_file.h"

namespace {

template <class T> bool take(T& value) { return std::fread(&value, sizeof value, 1, stdin) == 1; }

void say(ModelEffectInPass& one, float stepped) {
    std::printf("object %d %d %d %d %d\n", one.m_seen, one.m_can_be_unseen, one.m_shown, one.m_on, one.m_moved);
    say_bits("numbers", one.m_alpha, one.m_fade_left, one.m_until_turned, stepped);
    say_place("place", one.m_place), say_bounds(one.m_bounds);
    std::printf("item %d\n", one.m_item->m_shown);
    say_place("place", one.m_item->m_place), say_bounds(one.m_item->m_bounds);
    for (const Material& material : one.m_item->model()->m_materials) {
        std::printf("material");
        for (const float* const color : material.m_mix)
            for (int i = 0; i < 4; ++i) std::printf(" %x", bits(color[i]));
        std::puts("");
    }
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    Drawer drawer;
    g_drawer = &drawer;
    struct {
        Vector3 middle;
        float radius, colors[2][3][4];
        uint32_t count;
    } its;
    while (take(its)) {
        ModelEffectInPass one;
        drawer.m_speed = 1.0f;
        resource::ModelMaterial from[2]{};
        auto* const model = new ModelObject;
        model->m_skeleton.reset(static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton))));   // it is made from a file otherwise
        model->m_skeleton->m_settled = true;
        for (int i = 0; i < 2; ++i) {
            std::copy_n(its.colors[i][0], 12, from[i].colors.mix[0]);
            Material& material = model->m_materials.emplace_back();
            material.m_from = &from[i];
            material.take_file_colors();
        }
        one.m_item->m_drawn = model;
        one.m_item->m_shown = true;
        one.m_item->m_place.put_at(its.middle);
        one.m_item->m_bounds.set_center(its.middle), one.m_item->m_bounds.set_radius(its.radius);
        one.stand_as_item();
        // A color of a third material, which there is none of, tells by its change how far the item is stepped.
        const auto stepped = [&one] { return one.m_item->m_changes[0].m_left; };
        const auto wind_up = [&one] { one.m_item->m_changes[0].m_left = one.m_item->m_changes[0].m_seconds = 1.0f, one.m_item->m_changes[0].m_material = 2, one.m_item->m_changes[0].m_which = 1, one.m_item->m_change_count = 1; };
        wind_up();
        say(one, stepped());
        for (uint32_t i = 0; i < its.count; ++i) {
            uint32_t what[8];
            if (!take(what)) return 1;
            const auto number = [&](int n) { return std::bit_cast<float>(what[n]); };
            const Vector3 three{number(1), number(2), number(3)}, more{number(4), number(5), number(6)};
            if (what[0] >= 14) {   // while these colors change
                DrawnModel& item = *one.m_item;
                item.m_change_count = what[6] & 15;
                for (uint32_t n = 0; n < item.m_change_count; ++n) {
                    const uint32_t its = what[6] >> 4 * (n + 1) & 15;
                    item.m_changes[n].m_material = its / 3, item.m_changes[n].m_which = its % 3;
                }
                if (what[0] == 14) one.set_alpha(number(1));
                else one.set_mix_color(what[1], {number(2), number(3), number(4), number(5)});
                std::printf("changes");
                for (uint32_t n = 0; n < item.m_change_count; ++n) std::printf(" %u:%u", item.m_changes[n].m_material, item.m_changes[n].m_which);
                std::puts("");
                wind_up();
                say(one, stepped());
                continue;
            }
            switch (what[0]) {
                case 0: one.step(number(1)); break;
                case 1: one.set_place(three); break;
                case 2: one.set_angles(three); break;
                case 3: one.set_scale(three); break;
                case 4: one.set_on(what[1]); break;
                case 5: one.set_shown(what[1]); break;
                case 6: one.make_ready(what[1]); break;
                case 7: one.set_can_be_unseen(what[1]); break;
                case 8: one.m_fade_seconds = one.m_fade_left = number(1), one.m_fade_from = number(2), one.m_fade_to = number(3), one.m_off_after_fade = what[4]; break;
                case 9: one.m_until_turned = number(1), one.m_turned_on = what[2]; break;
                case 10: one.m_least_speed = number(1), one.m_with_scene = what[2], drawer.m_speed = number(3); break;
                default: {
                    ObjectPlace other;
                    other.put_at(three), other.take_angles(more);
                    if (what[7]) other.matrix();
                    one.take_place(other);
                }
            }
            say(one, stepped());
            wind_up();
        }
        std::fflush(stdout);
    }
    return 0;
}

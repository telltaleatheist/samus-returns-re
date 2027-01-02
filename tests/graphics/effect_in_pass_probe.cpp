// Our effects in a pass, for tests/graphics/effect_in_pass.py: of each its file, the seed, where its sets lie, and what is done with it, each as eight words. After each it says how the
// object, its item and the effect stand.
#include <bit>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "effect_in_pass_said.h"
#include "crt/arm_float.h"
#include "game/file/pack_manager.h"
#include "game/graphics/drawer.h"
#include "game/graphics/effect_in_pass.h"

namespace {

struct OneFile : file::Storage {
    std::vector<uint8_t> data;
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        if (path != "one") return file::Status::NotFound;
        *out = data;
        return file::Status::Ok;
    }
    file::Status size(const std::string&, uint64_t*) override { return file::Status::NotFound; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

template <class T> bool take(T& value) { return std::fread(&value, sizeof value, 1, stdin) == 1; }

}  // namespace

int main() {
    crt::set_game_float_mode();
    Drawer drawer;
    g_drawer = &drawer;
    OneFile rom, save;
    const auto files = file::start_files(&rom, &save);
    const auto resources = resource::start_resources(&files->devices);
    resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
    uint32_t size, seed, count;
    while (take(size)) {
        rom.data.resize(size);
        if (std::fread(rom.data.data(), 1, size, stdin) != size || !take(seed) || !take(count)) return 1;
        auto* const file = resources->load(StringId("one"), resource::Group::Graphics, resource::kPlain);
        if (!file) return 2;
        {
            EffectInPass one;
            drawer.m_speed = 1.0f;
            crt::seed_random(seed);
            one.show_file(file);
            for (ParticleSet& set : one.m_item->effect()->m_sets)
                if (!take(set.m_stands_for)) return 1;
            say(one);
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t what[8];
                if (!take(what)) return 1;
                const auto number = [&](int n) { return std::bit_cast<float>(what[n]); };
                const Vector3 three{number(1), number(2), number(3)}, more{number(4), number(5), number(6)};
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
                    case 9: one.m_until_turned = number(1), one.m_turned_on = what[2], one.m_off_at_end = what[3], one.m_left = number(4); break;
                    case 10: one.m_least_speed = number(1), one.m_with_scene = what[2], drawer.m_speed = number(3); break;
                    case 11: one.m_item->effect()->restart(); break;
                    case 12: {
                        Bounds other;
                        other.set_center(three), other.set_radius(more.x);
                        one.set_sphere(other);
                        break;
                    }
                    case 16: one.set_mix_color(what[1], {number(2), number(3), number(4), number(5)}); break;
                    default: {
                        ObjectPlace other;
                        other.put_at(three), other.take_angles(more);
                        if (what[7]) other.matrix();
                        one.take_place(other);
                    }
                }
                say(one);
            }
        }
        std::fflush(stdout);
        if (resources->give_back(file) != 0) return 3;
    }
    return 0;
}

// Whether a graphics card has been asked for all that the materials in ways_ready.py's files need, before anything is drawn. Each file comes after its kind,
// m a model and p an effect, and its size. Says how many materials there were, and the ways that aren't ready, in numbers.
#include <array>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "check.h"
#include "game/file/pack_manager.h"
#include "game/resource/model_file.h"
#include "game/resource/particle_file.h"
#include "platform/gfx/draw_rules.h"

using namespace msr;
using namespace msr::game;

namespace {

const std::vector<gfx::Way> made = gfx::ways_at_start();
std::set<std::array<uint32_t, 5>> told;   // the last: it writes its depth
int count = 0;

void look_at(const resource::ModelMaterial& material) {
    ++count;
    const resource::MaterialState& state = material.state;
    gfx::DrawSettings s = plain_settings(8, 8);
    s.depth_range.by_w = true;
    s.depth.test = state.depth_test, s.depth.write = state.depth_write, s.depth.compare = uint8_t(state.depth_compare);
    if (state.blend) {
        s.blend.color_equation = s.blend.alpha_equation = uint8_t(state.blending[0]);
        s.blend.color_source = s.blend.alpha_source = uint8_t(state.blending[1]);
        s.blend.color_target = s.blend.alpha_target = uint8_t(state.blending[2]);
    }
    const gfx::Program program = gfx::find_program((std::string(material.shader ? material.shader : "") + "_ctr").c_str());
    if (program == gfx::Program::kNone || s.blend.color_equation > 2) return void(told.insert({uint32_t(program), s.blend.color_equation, s.blend.color_source, s.blend.color_target, state.depth_test && state.depth_write}));
    const gfx::ShaderDraw draw = gfx::make_shader_draw(s, {}, program, 8);
    if (!gfx::is_ready(made, {program, draw.by_distance, draw.rules})) told.insert({uint32_t(program), s.blend.color_equation, s.blend.color_source, s.blend.color_target, state.depth_test && state.depth_write});
}

}  // namespace

int main() {
    char kind;
    for (uint32_t size; std::fread(&kind, 1, 1, stdin) == 1 && std::fread(&size, 4, 1, stdin) == 1;) {
        std::vector<uint8_t> bytes(size);
        if (std::fread(bytes.data(), 1, size, stdin) != size) return 2;
        if (kind == 'm') {
            const resource::ModelFile file(bytes);
            for (const auto& each : file.materials()) look_at(each);
        } else {
            const resource::ParticleFile file(bytes);
            for (const auto& each : file.materials()) look_at(each);
        }
    }
    std::printf("%d materials\n", count);
    for (const auto& [program, equation, from, below, writes] : told)
        std::printf("not ready: program %u, mixing %u %u %u%s\n", program, equation, from, below, writes ? ", writing its depth" : "");
    return told.empty() && count ? 0 : 1;
}

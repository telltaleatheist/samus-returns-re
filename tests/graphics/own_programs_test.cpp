// Which draws are of one kind, and the thread that makes the programs, with a made-up maker in place of the graphics card's (docs/renderer.md, "Programs of their own").
#include "platform/gfx/own_programs.h"

#include <atomic>
#include <chrono>
#include <stdexcept>

#include "check.h"

using namespace msr::gfx;

namespace {

ShaderDraw two_stages() {
    ShaderDraw d = {};
    d.program = Program::kStandard;
    PixelNumbers& p = d.pixel;
    p.alpha_test[3] = 2;
    for (int i = 0; i < 2; ++i) {
        const int32_t from[4] = {3, 0, 15, 1}, part[4] = {0, 1, 0, 0};
        std::copy(from, from + 4, p.color_from[i]);
        std::copy(part, part + 4, p.color_part[i]);
        std::copy(from, from + 4, p.alpha_from[i]);
    }
    p.linear_looks[3] = 1;
    return d;
}

void kinds() {
    const ShaderDraw first = two_stages();
    const Kind kind = kind_of(first);
    const auto is_one = [&](const char* what, bool wanted, const std::function<void(ShaderDraw&)>& change) {
        ShaderDraw other = first;
        change(other);
        same(what, kind_of(other) == kind, wanted);
    };
    is_one("other colors", true, [](ShaderDraw& d) { d.pixel.constants[0][1] = 0.5f, d.pixel.fog_color[0] = 1, d.pixel.alpha_test[2] = 9; });
    is_one("a third input that the operation doesn't read", true, [](ShaderDraw& d) { d.pixel.color_from[0][2] = 5, d.pixel.color_part[0][2] = 3; });
    is_one("a stage after the last", true, [](ShaderDraw& d) { d.pixel.color_from[2][0] = 4; });
    is_one("what the last stages keep", true, [](ShaderDraw& d) { d.pixel.keeps_color[0] = d.pixel.keeps_alpha[1] = 1; });
    is_one("the border of a texture that isn't read", true, [](ShaderDraw& d) { d.pixel.looks[1][2] = 1; });
    is_one("lights that no stage takes", true, [](ShaderDraw& d) { d.lights.overall[3] = 3, d.lights.table_uses[0][0] = 1; });
    is_one("an alpha test that all pass", true, [](ShaderDraw& d) { d.pixel.alpha_test[0] = d.pixel.alpha_test[1] = 1; });
    is_one("another input", false, [](ShaderDraw& d) { d.pixel.color_from[1][1] = 4; });
    is_one("another part of it", false, [](ShaderDraw& d) { d.pixel.alpha_part[1][0] = 2; });
    is_one("another operation", false, [](ShaderDraw& d) { d.pixel.alpha_from[0][3] = 8; });
    is_one("another scale", false, [](ShaderDraw& d) { d.pixel.color_part[1][3] = 1; });
    is_one("one stage more", false, [](ShaderDraw& d) { d.pixel.alpha_test[3] = 3; });
    is_one("the border of one that is", false, [](ShaderDraw& d) { d.pixel.looks[0][3] = 1; });
    is_one("another texture read", false, [](ShaderDraw& d) { d.pixel.linear_looks[3] = 3; });
    is_one("an alpha test that none pass", false, [](ShaderDraw& d) { d.pixel.alpha_test[0] = 1; });
    is_one("fog", false, [](ShaderDraw& d) { d.pixel.fog_color[3] = 1; });
    is_one("light without a lamp", false, [](ShaderDraw& d) { d.lights.uses[0] = 1; });
    ShaderDraw lit = first;
    lit.lights.uses[0] = 1, lit.lights.overall[3] = 2;
    const Kind by_two = kind_of(lit);
    lit.lights.places[2][3] = 1;
    CHECK(kind_of(lit) == by_two);
    lit.lights.places[1][3] = 1;
    CHECK(!(kind_of(lit) == by_two));
}

Kind numbered(int i) {
    Kind k;
    k.choices[0] = int8_t(i % 100), k.choices[1] = int8_t(i / 100);
    return k;
}
SDL_GPUGraphicsPipeline* made_up(int i) { return reinterpret_cast<SDL_GPUGraphicsPipeline*>(uintptr_t(1000 + i)); }

struct MadeUp : ProgramMaker {
    std::atomic<int>* made;
    std::atomic<bool>* may_go;
    std::atomic<bool>* is_gone;
    int fails = -1, throws = -1;
    ~MadeUp() override {
        if (is_gone) *is_gone = true;
    }
    SDL_GPUGraphicsPipeline* make(const OwnJob& job, std::string* why_not) override {
        while (!*may_go) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        const int i = job.kind.choices[0] + 100 * job.kind.choices[1];
        ++*made;
        if (i == fails) return *why_not = "made up", nullptr;
        if (i == throws) throw std::runtime_error("thrown");
        return made_up(i);
    }
};

void the_thread() {
    std::atomic<int> made = 0;
    std::atomic<bool> may_go = false, is_gone = false;
    auto maker = std::make_unique<MadeUp>();
    maker->made = &made, maker->may_go = &may_go, maker->is_gone = &is_gone, maker->fails = 7, maker->throws = 9;
    OwnPrograms own(std::move(maker));
    std::vector<std::string> told;
    own.on_failure = [&](const std::string& why) { told.push_back(why); };
    const Way way = {Program::kFlat, false, {}};
    Way other = way;
    other.rules.cull = SDL_GPU_CULLMODE_BACK;
    constexpr int kKinds = 300;
    CHECK(!own.is_making());
    for (int round = 0; round < 3; ++round)
        for (int i = 0; i < kKinds; ++i) CHECK(!own.find(way, numbered(i)));
    CHECK(!own.find(other, numbered(7)) && own.is_making());
    may_go = true;
    while (own.is_making()) own.find(way, numbered(0)), std::this_thread::yield();
    same("made, each asked for once", made, kKinds + 1);
    same("pipelines", (long long)own.made(), kKinds - 2);
    for (int i = 0; i < kKinds; ++i) CHECK(own.find(way, numbered(i)) == (i == 7 || i == 9 ? nullptr : made_up(i)));
    CHECK((told == std::vector<std::string>{"made up", "thrown"}));   // once for a kind, with two ways of it
    CHECK(!own.find(other, numbered(9)) && !own.is_making());          // and not again
    CHECK(!own.find(other, numbered(3)) && own.is_making());
    while (own.is_making()) own.find(way, numbered(0)), std::this_thread::yield();
    CHECK(own.find(other, numbered(3)) == made_up(3));
    for (int i = 0; i < int(OwnPrograms::kMost) + 50; ++i) own.find(way, numbered(i));
    own.end();
    CHECK(is_gone && !own.is_making() && made <= int(OwnPrograms::kMost));
    same("let go of", (long long)own.all().size(), (long long)own.made());
    CHECK(own.find(way, numbered(5)) == made_up(5) && !own.find(other, numbered(5)));
}

void ended_in_the_midst() {
    std::atomic<int> made = 0;
    std::atomic<bool> may_go = false, is_gone = false;
    auto maker = std::make_unique<MadeUp>();
    maker->made = &made, maker->may_go = &may_go, maker->is_gone = &is_gone;
    auto own = std::make_unique<OwnPrograms>(std::move(maker));
    for (int i = 0; i < 50; ++i) own->find({Program::kFlat, false, {}}, numbered(i));
    std::thread later([&] { std::this_thread::sleep_for(std::chrono::milliseconds(30)), may_go = true; });
    own->end();
    later.join();
    CHECK(is_gone && made <= 1 && !own->is_making());
    same("what was made is kept to be let go of", (long long)own->all().size(), made);
    OwnPrograms none(nullptr);
    CHECK(!none.find({Program::kFlat, false, {}}, numbered(1)) && !none.is_making());
}

}  // namespace

int main() {
    kinds();
    the_thread();
    ended_in_the_midst();
    return finish("own programs");
}

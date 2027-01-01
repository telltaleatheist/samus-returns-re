// Each kind's own pixel program on the computer's graphics card, without a window, beside the one for all: made-up kinds and made-up shapes, by each of the
// vertex programs. The same but for single pixels, and at the very same depth (docs/renderer.md, "Programs of their own"). `own_pictures_test <seed>` for others.
#include "platform/gfx/own_programs.h"

#include <algorithm>
#include <cstdlib>
#include <random>

#include "check.h"
#include "platform/gfx/draw_rules.h"
#include "platform/gfx/graphics_card.h"

using namespace msr::gfx;

namespace {

constexpr int kSize = 192;
std::mt19937 rng(496);
int any(int count) { return int(rng() % unsigned(count)); }
float part() { return float(any(256)) / 255; }
float around(float middle, float by) { return middle + by * (2 * float(any(10001)) / 10000 - 1); }

GraphicsCard::Texture textures[3];

void any_kind(ShaderDraw& d, bool full) {
    PixelNumbers& p = d.pixel;
    LightNumbers& l = d.lights;
    const int stages = full ? 6 : any(7), reads = full ? 7 : any(8), lights = full ? 8 : any(3) ? -1 : any(4);
    const auto source = [&] {
        for (;;) {
            constexpr int kAll[] = {0, 1, 2, 3, 4, 5, 13, 14, 15, 15};
            const int s = kAll[any(10)];
            if ((s == 1 || s == 2) && lights < 0) continue;
            if (s >= 3 && s <= 5 && !(reads >> (s - 3) & 1)) continue;
            return s;
        }
    };
    constexpr int kHow[] = {0, 1, 2, 3, 4, 5, 8, 9}, kParts[] = {0, 0, 0, 1, 2, 3, 4, 5, 8, 9, 12, 13};
    for (int i = 0; i < 6; ++i) {
        for (int k = 0; k < 3; ++k) {
            p.color_from[i][k] = source(), p.alpha_from[i][k] = source();
            p.color_part[i][k] = kParts[any(12)], p.alpha_part[i][k] = any(8);
        }
        p.color_from[i][3] = kHow[any(8)], p.alpha_from[i][3] = kHow[any(8)];
        p.color_part[i][3] = any(4) ? 0 : any(3), p.alpha_part[i][3] = any(4) ? 0 : any(3);
        for (float& c : p.constants[i]) c = part();
    }
    for (int i = 0; i < 4; ++i) p.keeps_color[i] = !any(4), p.keeps_alpha[i] = !any(4), p.kept_at_first[i] = part(), p.fog_color[i] = part();
    p.alpha_test[0] = any(2), p.alpha_test[1] = 1 + any(7), p.alpha_test[2] = any(200), p.alpha_test[3] = stages;
    p.fog_color[3] = float(any(3));
    for (int i = 0; i < 64; ++i)
        for (int k = 0; k < 2; ++k) p.fog_table[i][2 * k] = 1 - float(2 * i + k) / 128, p.fog_table[i][2 * k + 1] = -1.0f / 128;
    for (int i = 0; i < 3; ++i) {
        p.looks[i][0] = p.looks[i][1] = 64, p.looks[i][2] = float(any(2)), p.looks[i][3] = float(any(2)), p.linear_looks[i] = 3;
        for (float& c : p.borders[i]) c = part();
        d.looks[i] = {SDL_GPU_FILTER_LINEAR, SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE};
    }
    p.linear_looks[3] = reads;
    l.uses[0] = lights >= 0, l.uses[1] = float(any(2)), l.uses[2] = float(any(2)), l.overall[3] = float(std::max(lights, 0));
    for (int i = 0; i < 3; ++i) {
        l.overall[i] = part() / 4;
        l.table_uses[i][0] = float(any(2)), l.table_uses[i][1] = float(any(3)), l.table_uses[i][2] = 1;
    }
    for (auto& table : d.light_tables.steps)
        for (int i = 0; i < 256; ++i) {
            const uint32_t one = uint32_t(i * 16) | 8u << 16;
            static_assert(sizeof table[i] == sizeof one);
            std::memcpy(&table[i], &one, sizeof one);
        }
    for (int i = 0; i < 8; ++i)
        for (int k = 0; k < 4; ++k) {
            l.places[i][k] = k < 3 ? around(0, 2) : float(any(2)), l.diffuse[i][k] = k < 3 ? part() : float(any(2));
            l.first[i][k] = k < 3 ? part() : 0.05f, l.second[i][k] = k < 3 ? part() : 0.2f;
        }
}

// Shapes that lie over the whole picture at odd places: every row is a little off from one that leaves a place as it is.
void any_shape(ShaderDraw& d) {
    VertexNumbers& v = d.vertex;
    for (auto& row : v.rows)
        for (float& n : row) n = around(0, 1);
    const auto nearly = [&](int first, float by) {
        for (int r = 0; r < 3; ++r)
            for (int k = 0; k < 4; ++k) v.rows[first + r][k] = around(k == r ? 1.0f : 0.0f, by);
    };
    nearly(0, 0.07f), nearly(4, 0.05f), nearly(8, 0.06f);
    for (int joint = 19; joint < 79; joint += 3) nearly(joint, 0.08f);
    for (int k = 0; k < 4; ++k) v.rows[3][k] = around(k == 3 ? 1.0f : 0.0f, 0.06f);
    for (int k = 0; k < 4; ++k) v.rows[25][k] = around(k == 1 ? -1.0f : 0.0f, 0.05f), v.rows[26][k] = around(k == 0 ? 1.0f : 0.0f, 0.05f);
    v.rows[80][3] = around(0.05f, 0.03f);
    for (int k = 0; k < 3; ++k) v.rows[95][k] = float(any(3));
    v.depth[0] = around(0.5f, 0.2f), v.depth[1] = around(0.35f, 0.03f), v.depth[2] = around(0.5f, 0.03f), v.depth[3] = d.by_distance;
    v.switches[0] = uint32_t(any(1 << 12)), v.switches[1] = uint32_t(any(5)), v.switches[2] = 0, v.switches[3] = 1;
    d.vertices.resize(3 * 40);
    for (ShaderVertex& corner : d.vertices) {
        for (auto& input : corner.inputs)
            for (float& n : input) n = part();
        for (int k = 0; k < 3; ++k) corner.inputs[0][k] = around(0, 0.9f);
        corner.inputs[3][0] = float(any(20)), corner.inputs[3][1] = float(any(20)), corner.inputs[3][2] = float(any(20));
        const float a = part() / 2, b = part() / 2;
        corner.inputs[4][0] = a, corner.inputs[4][1] = b, corner.inputs[4][2] = 1 - a - b;
    }
}

ShaderDraw made_up(Program program, bool full) {
    ShaderDraw d = {};
    d.program = program;
    d.by_distance = facts_of(program).is_material && any(3) == 0;
    d.viewport = {0, 0, kSize, kSize, 0, 1};
    d.rules.blend.color_write_mask = 15;
    d.rules.depth_stencil.enable_depth_test = d.rules.depth_stencil.enable_depth_write = true;
    d.rules.depth_stencil.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;   // of those at one depth the last is seen, as it is again when only that depth is drawn
    any_kind(d, full);
    any_shape(d);
    return d;
}

// Black over all, whatever lies there, and the depths stay.
ShaderDraw black() {
    ShaderDraw d = {};
    d.program = Program::kFlat;
    d.viewport = {0, 0, kSize, kSize, 0, 1};
    d.rules.blend.color_write_mask = 15;
    d.rules.depth_stencil.compare_op = SDL_GPU_COMPAREOP_ALWAYS;
    for (Look& look : d.looks) look = {SDL_GPU_FILTER_NEAREST, SDL_GPU_FILTER_NEAREST, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE};
    d.vertex.rows[25][1] = -1, d.vertex.rows[26][0] = 1;
    for (const auto& at : {std::array{-1.0f, -1.0f}, std::array{3.0f, -1.0f}, std::array{-1.0f, 3.0f}}) {
        ShaderVertex corner = {};
        corner.inputs[0][0] = at[0], corner.inputs[0][1] = at[1], corner.inputs[1][3] = 1;
        d.vertices.push_back(corner);
    }
    return d;
}

struct Card {
    std::unique_ptr<GraphicsCard> its;
    GraphicsCard::Picture picture;

    Card() {
        GraphicsCard::Failure failure;
        its = GraphicsCard::open(&failure, true);
        if (!its) std::printf("%s\n", failure.why.c_str()), std::exit(1);
        picture = its->make_picture(kSize, kSize);
        std::mt19937 texels(1);
        for (auto& t : textures) {
            std::vector<uint8_t> rgba(64 * 64 * 4);
            for (uint8_t& b : rgba) b = uint8_t(texels());
            t = its->make_texture(64, 64, rgba.data());
        }
        its->on_no_own_program = [](const std::string& why) { std::printf("no own program: %s\n", why.c_str()), ++failures; };
    }
    bool draw(const ShaderDraw& d) { return its->draw(picture, d, {{textures[0]}, {textures[1]}, {textures[2]}}); }
    void clear() {
        Clear all;
        all.color = all.depth = true, all.rgba[0] = all.rgba[2] = all.rgba[3] = 1;
        CHECK(its->clear(picture, all));
    }
    Image read() {
        Image out;
        if (!its->read(picture, &out)) std::printf("%s\n", its->problem().c_str()), std::exit(1);
        return out;
    }
    void ready(const ShaderDraw& d) {   // its own program, by asking until there is one
        its->draw_with_own_programs(true);
        do {
            CHECK(draw(d));
            SDL_Delay(1);
        } while (its->is_making_programs());
    }
};

// Two compilers add up in another order, and a stage's color that lies on the edge between two whole 255ths may be cut down to the other one: 1 of 255, and a
// later stage's scale or the alpha test can make more of it. So many pixels at most; anything else that is wrong shows in far more.
struct Apart {
    int pixels = 0, by_more = 0, most = 0;
    bool is_same(int of) const { return pixels <= 1 + of / 1000 && by_more <= 1 + of / 10000; }
};
Apart compare(const Image& a, const Image& b) {
    Apart out;
    for (size_t i = 0; i < a.rgba.size(); i += 4) {
        int most = 0;
        for (size_t k = 0; k < 4; ++k) most = std::max(most, std::abs(a.rgba[i + k] - b.rgba[i + k]));
        out.pixels += most > 0, out.by_more += most > 1, out.most = std::max(out.most, most);
    }
    return out;
}

// By every vertex program: the picture by the one for all; then black over it, and its own where the depth is exactly the same.
void the_same_picture(Card& card) {
    int painted = 0, off = 0, by_more = 0, drawn = 0;
    size_t before = 0;
    for (size_t program = 1; program < size_t(Program::kCount); ++program)
        for (int i = 0; i < 3; ++i, ++drawn) {
            const ShaderDraw d = made_up(Program(program), drawn == 0);
            card.its->draw_with_own_programs(false);
            card.clear();
            CHECK(card.draw(d));
            const Image wanted = card.read();
            ShaderDraw again = d;
            again.rules.depth_stencil.enable_depth_write = false;
            again.rules.depth_stencil.compare_op = SDL_GPU_COMPAREOP_EQUAL;
            card.ready(again);
            same("a pipeline of its own", (long long)(card.its->own_programs() - before), 1);
            before = card.its->own_programs();
            card.its->draw_with_own_programs(false);
            card.clear();
            CHECK(card.draw(d));
            CHECK(card.draw(black()));
            card.its->draw_with_own_programs(true);
            CHECK(card.draw(again));
            Image got = card.read();
            int there = 0;
            for (size_t at = 0; at < got.rgba.size(); at += 4) {   // where nothing was drawn the first time there is black now
                const uint8_t* const w = &wanted.rgba[at];
                if (w[0] == 255 && w[1] == 0 && w[2] == 255 && w[3] == 255) std::copy(w, w + 4, &got.rgba[at]);
                else ++there;
            }
            const Apart apart = compare(wanted, got);
            painted += there > 200, off += apart.pixels, by_more += apart.by_more;
            if (!apart.is_same(there) && ++failures < 12)
                std::printf("%s %d: %d of %d pixels apart, %d by more than 1, by %d at most\n", facts_of(Program(program)).entry, i, apart.pixels, there, apart.by_more, apart.most);
        }
    std::printf("%d kinds, %d of them seen; %d pixels apart in all, %d by more than 1\n", drawn, painted, off, by_more);
    CHECK(painted * 3 > drawn * 2);
}

// While they are being made every picture is whole, and the same.
void meanwhile() {
    Card card;
    std::vector<ShaderDraw> draws;
    for (int i = 0; i < 8; ++i) draws.push_back(made_up(Program(4 + any(22)), false));
    const auto picture = [&] {
        card.clear();
        for (const ShaderDraw& d : draws) CHECK(card.draw(d));
        return card.read();
    };
    const Image wanted = picture();
    card.its->draw_with_own_programs(true);
    CHECK(!card.its->is_making_programs());
    int pictures = 0, in_between = 0;
    const auto is_whole = [&] { return compare(wanted, picture()).is_same(kSize * kSize); };
    do {
        CHECK(is_whole());
        ++pictures;
        in_between += card.its->own_programs() > 0 && card.its->is_making_programs();
    } while (card.its->is_making_programs());
    CHECK(is_whole() && pictures > 1);
    same("programs of their own", (long long)card.its->own_programs(), (long long)draws.size());
    std::printf("%d pictures while 8 were made, %d of them with some there\n", pictures, in_between);
}

void gone_in_the_midst() {
    for (int wait : {0, 20, 150}) {
        Card card;
        card.its->draw_with_own_programs(true);
        for (int i = 0; i < 6; ++i) CHECK(card.draw(made_up(Program(4 + any(22)), false)));
        SDL_Delay(Uint32(wait));
    }
}

}  // namespace

// How long the card is at what it was given: all of it, and no more once it was waited for.
void timed() {
    constexpr uint64_t kSecond = 1'000'000'000;
    Card card;
    const auto took = [&](int draws) {
        card.clear();
        for (int i = 0; i < draws; ++i) CHECK(card.draw(made_up(Program(4 + i % 22), false)));
        const uint64_t t = card.its->time_work(kSecond);
        CHECK(t > 0 && t < kSecond);
        card.read();
        return t;
    };
    card.read();
    CHECK(card.its->time_work(kSecond) == 0);
    took(200);   // the first has the pipelines to make
    SDL_Delay(500);
    const uint64_t few = took(2), many = took(1000);   // more than wait at once
    std::printf("2 draws took %.2f ms, 1000 %.2f\n", double(few) / 1e6, double(many) / 1e6);
    CHECK(many > few && few < kSecond / 2);   // the pause isn't the card's
    CHECK(card.its->time_work(kSecond) == 0);
    card.clear();
    const uint64_t since = SDL_GetTicksNS();
    for (int i = 0; i < 200; ++i) CHECK(card.draw(made_up(Program(4 + i % 22), false)));
    CHECK(card.its->time_work(1) >= 1 && SDL_GetTicksNS() - since < kSecond);
}

int main(int count, char** arguments) {
    if (!start_unseen()) return 1;
    if (count > 1) rng.seed(unsigned(std::atoi(arguments[1])));
    std::string api;
    {
        Card card;
        api = card.its->api();
        the_same_picture(card);
    }
    meanwhile();
    gone_in_the_midst();
    timed();
    return finish(api.c_str());
}

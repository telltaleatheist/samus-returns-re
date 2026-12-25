// The vertex programs in the player's shader files, run as the console's graphics chip runs them, for the tests only: what ours are compared with.
// Written after 3dbrew's pages "SHBIN" and "GPU/Shader Instruction Set", for the instructions that the materials' programs have.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using Number4 = std::array<float, 4>;

class OriginalProgram {
public:
    std::array<Number4, 96> rows{};
    uint32_t switches = 0;
    std::array<std::array<uint8_t, 3>, 4> loops{};   // how often after the first time, the first number, the step
    std::array<Number4, 16> inputs{};
    std::array<Number4, 16> outputs{};   // by the program's own registers

    explicit OriginalProgram(const std::vector<uint8_t>& file) {
        size_t at = 0;
        while (at + 4 <= file.size() && std::memcmp(&file[at], "DVLB", 4)) ++at;
        if (at + 12 > file.size()) stop("no program in the file");
        const auto word = [&](size_t from) {
            uint32_t v;
            if (from + 4 > file.size()) stop("it ends too soon");
            std::memcpy(&v, &file[from], 4);
            return v;
        };
        const size_t shared = at + 8 + 4 * size_t(word(at + 4)), own = at + word(at + 8);
        for (uint32_t i = 0; i < word(shared + 12); ++i) code_.push_back(word(shared + word(shared + 8) + 4 * i));
        for (uint32_t i = 0; i < word(shared + 20); ++i) shapes_.push_back(word(shared + word(shared + 16) + 8 * i));
        first_ = word(own + 8);
        for (uint32_t i = 0; i < word(own + 0x1C); ++i) {
            const size_t one = own + word(own + 0x18) + 20 * size_t(i);
            if ((word(one) & 0xFFFF) != 2) stop("a constant that isn't four numbers");
            for (size_t k = 0; k < 4; ++k) constants_.push_back({word(one) >> 16, uint32_t(k), number24(word(one + 4 + 4 * k))});
        }
    }

    void run() {
        for (const Constant& c : constants_) rows.at(c.row)[c.part] = c.value;
        ended_ = false;
        steps_ = 0;
        run(first_, uint32_t(code_.size()));
    }

private:
    struct Constant {
        uint32_t row, part;
        float value;
    };

    [[noreturn]] static void stop(const char* why) {
        std::printf("the original's program: %s\n", why);
        std::exit(1);
    }
    static float number24(uint32_t bits) {
        const int exponent = int(bits >> 16 & 0x7F);
        if (exponent == 0) return 0;
        return std::ldexp(1 + float(bits & 0xFFFF) / 65536, exponent - 63) * (bits >> 23 & 1 ? -1.0f : 1.0f);
    }
    static float times(float a, float b) { return a == 0 || b == 0 ? 0 : a * b; }   // on the chip nothing times infinity is nothing

    Number4 source(uint32_t number, uint32_t ways, uint32_t index) const {
        Number4 from;
        if (number < 16) from = inputs[number];
        else if (number < 32) from = own_[number - 16];
        else from = rows.at(size_t(int(number) - 32 + (index == 1 ? moved_[0] : index == 2 ? moved_[1] : index == 3 ? turn_ : 0)));
        Number4 out;
        for (uint32_t i = 0; i < 4; ++i) out[i] = from[ways >> (7 - 2 * i) & 3] * (ways & 1 ? -1.0f : 1.0f);
        return out;
    }
    void set(uint32_t number, uint32_t shape, const Number4& value) {
        Number4& to = number < 16 ? outputs[number] : own_[number - 16];
        for (uint32_t i = 0; i < 4; ++i)
            if (shape >> (3 - i) & 1) to[i] = value[i];
    }
    static bool compare(uint32_t how, float a, float b) {
        switch (how) {
            case 0: return a == b;
            case 1: return a != b;
            case 2: return a < b;
            case 3: return a <= b;
            case 4: return a > b;
            case 5: return a >= b;
        }
        return true;
    }
    bool holds(uint32_t word) const {
        const bool x = compared_[0] == (word >> 25 & 1), y = compared_[1] == (word >> 24 & 1);
        switch (word >> 22 & 3) {
            case 0: return x || y;
            case 1: return x && y;
            case 2: return x;
        }
        return y;
    }

    void run(uint32_t from, uint32_t end) {
        for (uint32_t at = from; at < end && !ended_;) {
            if (++steps_ > 10000 || at >= code_.size()) stop("it doesn't end");
            const uint32_t w = code_[at++], what = w >> 26, there = w >> 10 & 0xFFF, count = w & 0xFF;
            if (what >= 0x38) {   // a times b plus c
                const uint32_t shape = shapes_.at(w & 0x1F);
                const Number4 a = source(w >> 17 & 0x1F, shape >> 4, 0), b = source(w >> 10 & 0x7F, shape >> 13, w >> 22 & 3), c = source(w >> 5 & 0x1F, shape >> 22, 0);
                Number4 out;
                for (size_t i = 0; i < 4; ++i) out[i] = times(a[i], b[i]) + c[i];
                set(w >> 24 & 0x1F, shape, out);
                continue;
            }
            switch (what) {
                case 0x21: continue;
                case 0x22: ended_ = true; continue;
                case 0x24: run(there, there + count); continue;
                case 0x26:
                    if (switches >> (w >> 22 & 15) & 1) run(there, there + count);
                    continue;
                case 0x27:
                case 0x28:
                    if (what == 0x27 ? bool(switches >> (w >> 22 & 15) & 1) : holds(w)) run(at, there);
                    else run(there, there + count);
                    at = there + count;
                    continue;
                case 0x29: {
                    const auto [again, first, step] = loops.at(w >> 22 & 3);
                    turn_ = first;
                    for (int i = 0; i <= again && !ended_; ++i, turn_ += step) run(at, there + 1);   // its last instruction is named, not the one after
                    at = there + 1;
                    continue;
                }
            }
            const uint32_t shape = shapes_.at(w & 0x7F);
            const Number4 a = source(w >> 12 & 0x7F, shape >> 4, w >> 19 & 3), b = source(w >> 7 & 0x1F, shape >> 13, 0);
            const uint32_t to = w >> 21 & 0x1F;
            if (what == 0x2E || what == 0x2F) {
                compared_ = {compare(w >> 24 & 7, a[0], b[0]), compare(w >> 21 & 7, a[1], b[1])};
                continue;
            }
            Number4 out{};
            const float three = times(a[0], b[0]) + times(a[1], b[1]) + times(a[2], b[2]);
            switch (what) {
                case 0: for (size_t i = 0; i < 4; ++i) out[i] = a[i] + b[i]; break;
                case 1: out.fill(three); break;
                case 2: out.fill(three + times(a[3], b[3])); break;
                case 8: for (size_t i = 0; i < 4; ++i) out[i] = times(a[i], b[i]); break;
                case 0xC: for (size_t i = 0; i < 4; ++i) out[i] = a[i] > b[i] ? a[i] : b[i]; break;
                case 0xD: for (size_t i = 0; i < 4; ++i) out[i] = a[i] < b[i] ? a[i] : b[i]; break;
                case 0xE: out.fill(1 / a[0]); break;
                case 0xF: out.fill(1 / std::sqrt(a[0])); break;
                case 0x12:
                    for (size_t i = 0; i < 2; ++i)
                        if (shape >> (3 - i) & 1) moved_[i] = int(a[i]);
                    continue;
                case 0x13: out = a; break;
                default: stop("an instruction not known here");
            }
            set(to, shape, out);
        }
    }

    std::vector<uint32_t> code_, shapes_;
    std::vector<Constant> constants_;
    uint32_t first_ = 0, steps_ = 0;
    std::array<Number4, 16> own_{};
    std::array<int, 2> moved_{};
    int turn_ = 0;
    std::array<bool, 2> compared_{};
    bool ended_ = false;
};

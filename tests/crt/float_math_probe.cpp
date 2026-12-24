// Our side of tests/crt/compare_float_math.py: float_math_probe NAME reads floats from stdin, one or two for each call as
// the function takes, and writes each result. All as their bits.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "crt/arm_float.h"
#include "crt/float_math.h"

namespace {

using namespace msr::crt;

struct Entry {
    const char* name;
    float (*one)(float);
    float (*two)(float, float);
};

constexpr Entry kFunctions[] = {
    {"sin", f32_sin, nullptr},     {"cos", f32_cos, nullptr},   {"tan", f32_tan, nullptr},     {"asin", f32_asin, nullptr},
    {"acos", f32_acos, nullptr},   {"atan", f32_atan, nullptr}, {"atan2", nullptr, f32_atan2}, {"exp", f32_exp, nullptr},
    {"log", f32_log, nullptr},     {"log10", f32_log10, nullptr}, {"pow", nullptr, f32_pow},   {"sinh", f32_sinh, nullptr},
    {"cosh", f32_cosh, nullptr},   {"tanh", f32_tanh, nullptr},
};

}  // namespace

int main(int count, char** arguments) {
    for (const Entry& entry : kFunctions) {
        if (count != 2 || std::strcmp(entry.name, arguments[1]) != 0)
            continue;
        set_game_float_mode();
        std::vector<uint32_t> in(entry.two ? 1 << 17 : 1 << 16), out;
        while (const size_t n = std::fread(in.data(), 4, in.size(), stdin)) {
            out.clear();
            for (size_t i = 0; i < n; i += entry.two ? 2 : 1) {
                const float a = std::bit_cast<float>(in[i]);
                out.push_back(std::bit_cast<uint32_t>(entry.two ? entry.two(a, std::bit_cast<float>(in[i + 1])) : entry.one(a)));
            }
            std::fwrite(out.data(), 4, out.size(), stdout);
        }
        return 0;
    }
    std::fprintf(stderr, "float_math_probe NAME, the name of a function\n");
    return 2;
}

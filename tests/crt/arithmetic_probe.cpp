// The game's arithmetic on made-up numbers, a digest of all results for each kind of sum, so that two computers can be compared without the game.
//     arithmetic_probe                    the digests
//     arithmetic_probe FILE               compares them with those in FILE
//     arithmetic_probe --all KIND         every case of one kind, with its result: what differs first between two computers, a diff tells
// docs/arm-arithmetic.md, "On every computer". Built as the game's own code is, in its float mode.
#include <array>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/float_math.h"
#include "crt/random.h"

#if defined(_MSC_VER)
#define KEPT __declspec(noinline)
#else
#define KEPT __attribute__((noinline))
#endif

namespace {

using namespace msr::crt;

using Case = std::array<uint32_t, 3>;
float f(uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t b(float x) { return std::bit_cast<uint32_t>(x); }
uint64_t b(double x) { return std::bit_cast<uint64_t>(x); }
double wide(const Case& c) { return std::bit_cast<double>(uint64_t{c[0]} << 32 | c[1]); }
int32_t s(uint32_t x) { return static_cast<int32_t>(x); }

// Our own draw, the same everywhere: none of the C++ library's, which each has in its own way.
struct Draw {
    uint64_t state = 0x9E3779B97F4A7C15u;
    uint32_t any() {
        state ^= state << 13, state ^= state >> 7, state ^= state << 17;
        return static_cast<uint32_t>(state * 0x2545F4914F6CDD1Du >> 32);
    }
    uint32_t below(uint32_t count) { return any() % count; }
    uint32_t number();
};

// Zeros, denormals, the smallest normal numbers, where fractions end, the integers' limits, the largest, infinity, NaNs; and around where the C library's
// functions change their way.
constexpr uint32_t kSpecial[] = {0x00000000, 0x00000001, 0x00400000, 0x007FFFFF, 0x00800000, 0x00800001, 0x01000000, 0x3EFFFFFF, 0x3F000000, 0x3F000001, 0x3F7FFFFF,
                                 0x3F800000, 0x3F800001, 0x3FC00000, 0x40200000, 0x4B000000, 0x4B7FFFFF, 0x4B800000, 0x4EFFFFFF, 0x4F000000, 0x4F000001, 0x4F7FFFFF,
                                 0x4F800000, 0x7F7FFFFF, 0x7F800000, 0x7FC00000, 0x7FC12345, 0x7F800001, 0x7FA00000, 0x3F490FDB, 0x46490E49, 0x33800000, 0x39800000,
                                 0x42B17218, 0x42AEAC4F, 0x3F0C9F54, 0x41102CB3, 0x3F700000, 0x1F000000, 0x5F000000, 0x42FC0000, 0x43160000};

uint32_t Draw::number() {
    const uint32_t kind = below(8), sign = any() & 0x80000000;
    if (kind == 0) return kSpecial[below(uint32_t(std::size(kSpecial)))] | sign;
    if (kind == 1) return any();
    if (kind == 2) return kSpecial[below(uint32_t(std::size(kSpecial)))] + below(81) - 40;
    return sign | (115 + below(29)) << 23 | (any() & 0x7FFFFF);   // as the game's own: 2^-12 to 2^17
}

// The one difference that is accepted (docs/arm-arithmetic.md): a product just short of the smallest normal number, which only an x86-64 rounds up to it.
bool is_product_in_between(const Case& c) {
    const double product = std::fabs(to_f64(f(c[0])) * to_f64(f(c[1])));
    return product < 0x1p-126 && product >= 0x1p-126 * (1 - 0x1p-24);
}

// What the C libraries do with a denormal is their own, for they work on its bits: no arithmetic of the game's makes one (the same page).
bool is_denormal(uint32_t bits) { return (bits & 0x7F800000) == 0 && (bits & 0x7FFFFFFF) != 0; }
bool is_of_denormal(const Case& c) { return is_denormal(c[0]); }
bool may_leave_denormal(const Case& c) { return is_denormal(c[0]) || (std::fabs(to_f64(f(c[1]))) < 0x1p-100 && (c[1] & 0x7FFFFFFF) != 0); }   // the rest by so small a number

KEPT int32_t plus(int32_t x, int32_t y) { return x + y; }
KEPT int32_t minus(int32_t x, int32_t y) { return x - y; }
KEPT int32_t times(int32_t x, int32_t y) { return x * y; }
KEPT bool grows(int32_t x) { return x + 1 > x; }
KEPT bool is_more(int32_t x, int32_t y) { return x + y > x; }
KEPT int32_t steps(int32_t from, int32_t by) {
    int32_t count = 0;
    for (int32_t i = from; i > 0 && count < 40; i += by) ++count;
    return count;
}
KEPT float sum_of(const float* from, int count) {
    float sum = 0;
    for (int i = 0; i < count; ++i) sum += from[i];
    return sum;
}
KEPT float dot_of(const float* x, const float* y, int count) {
    float sum = 0;
    for (int i = 0; i < count; ++i) sum += x[i] * y[i];
    return sum;
}

uint64_t digest_of(const char* text) {
    uint64_t h = 0xCBF29CE484222325u;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 0x100000001B3u;
    return h;
}
template <class... Given>
uint64_t written(const char* format, Given... given) {
    char text[400];
    std::snprintf(text, sizeof text, format, given...);
    return digest_of(text);
}

struct Kind {
    const char* name;
    uint64_t (*result)(const Case&);
    int given = 1;            // how many of the three numbers it takes
    enum { kFloats, kWords, kDouble } what = kFloats;
    bool (*is_left_out)(const Case&) = nullptr;
};

constexpr int kCases = 1'000'000;

const Kind kKinds[] = {
    {"sin", [](const Case& c) -> uint64_t { return b(f32_sin(f(c[0]))); }},
    {"cos", [](const Case& c) -> uint64_t { return b(f32_cos(f(c[0]))); }},
    {"tan", [](const Case& c) -> uint64_t { return b(f32_tan(f(c[0]))); }},
    {"asin", [](const Case& c) -> uint64_t { return b(f32_asin(f(c[0]))); }},
    {"acos", [](const Case& c) -> uint64_t { return b(f32_acos(f(c[0]))); }},
    {"atan", [](const Case& c) -> uint64_t { return b(f32_atan(f(c[0]))); }},
    {"atan2", [](const Case& c) -> uint64_t { return b(f32_atan2(f(c[0]), f(c[1]))); }, 2},
    {"exp", [](const Case& c) -> uint64_t { return b(f32_exp(f(c[0]))); }},
    {"log", [](const Case& c) -> uint64_t { return b(f32_log(f(c[0]))); }},
    {"log10", [](const Case& c) -> uint64_t { return b(f32_log10(f(c[0]))); }},
    {"pow", [](const Case& c) -> uint64_t { return b(f32_pow(f(c[0]), f(c[1]))); }, 2},
    {"sinh", [](const Case& c) -> uint64_t { return b(f32_sinh(f(c[0]))); }},
    {"cosh", [](const Case& c) -> uint64_t { return b(f32_cosh(f(c[0]))); }},
    {"tanh", [](const Case& c) -> uint64_t { return b(f32_tanh(f(c[0]))); }},

    {"add", [](const Case& c) -> uint64_t { return b(canonical(f(c[0]) + f(c[1]))); }, 2},
    {"subtract", [](const Case& c) -> uint64_t { return b(canonical(f(c[0]) - f(c[1]))); }, 2},
    {"multiply", [](const Case& c) -> uint64_t { return b(canonical(f(c[0]) * f(c[1]))); }, 2, Kind::kFloats, is_product_in_between},
    {"divide", [](const Case& c) -> uint64_t { return b(canonical(f(c[0]) / f(c[1]))); }, 2},
    {"square_root", [](const Case& c) -> uint64_t { return b(canonical(std::sqrt(f(c[0])))); }},
    {"multiply_add", [](const Case& c) -> uint64_t { return b(canonical(f(c[2]) + f(c[0]) * f(c[1]))); }, 3, Kind::kFloats, is_product_in_between},
    {"multiply_subtract", [](const Case& c) -> uint64_t { return b(canonical(f(c[2]) - f(c[0]) * f(c[1]))); }, 3, Kind::kFloats, is_product_in_between},
    {"remainder_by_floor", [](const Case& c) -> uint64_t { return b(canonical(f(c[0]) - std::floor(f(c[0]) / f(c[1])) * f(c[1]))); }, 2},   // Lua's %
    {"double_add", [](const Case& c) -> uint64_t { return b(canonical(wide(c) + to_f64(f(c[2])))); }, 3, Kind::kDouble},
    {"double_multiply", [](const Case& c) -> uint64_t { return b(canonical(wide(c) * to_f64(f(c[2])))); }, 3, Kind::kDouble},

    {"floor", [](const Case& c) -> uint64_t { return b(canonical(std::floor(f(c[0])))); }},
    {"ceil", [](const Case& c) -> uint64_t { return b(canonical(std::ceil(f(c[0])))); }},
    {"trunc", [](const Case& c) -> uint64_t { return b(canonical(std::trunc(f(c[0])))); }},
    {"fmod", [](const Case& c) -> uint64_t { return b(canonical(std::fmod(f(c[0]), f(c[1])))); }, 2, Kind::kFloats, may_leave_denormal},
    {"frexp", [](const Case& c) -> uint64_t { int e = 0; const float part = std::frexp(f(c[0]), &e); return uint64_t{b(canonical(part))} << 32 | uint32_t(std::isfinite(f(c[0])) ? e : 0); }, 1, Kind::kFloats, is_of_denormal},
    {"ldexp", [](const Case& c) -> uint64_t { return b(canonical(std::ldexp(f(c[0]), int(c[1] % 300) - 150))); }, 2},
    {"modf", [](const Case& c) -> uint64_t { double whole; const double rest = std::modf(to_f64(f(c[0])), &whole); return uint64_t{b(to_f32(rest))} << 32 | b(to_f32(whole)); }},
    {"fabs", [](const Case& c) -> uint64_t { return b(std::fabs(f(c[0]))); }},

    {"float_to_s32", [](const Case& c) -> uint64_t { return uint32_t(to_s32(f(c[0]))); }},
    {"float_to_u32", [](const Case& c) -> uint64_t { return to_u32(f(c[0])); }},
    {"float_to_s16", [](const Case& c) -> uint64_t { return uint16_t(static_cast<int16_t>(to_s32(f(c[0])))); }},
    {"s32_to_float", [](const Case& c) -> uint64_t { return b(static_cast<float>(s(c[0]))); }, 1, Kind::kWords},
    {"u32_to_float", [](const Case& c) -> uint64_t { return b(static_cast<float>(c[0])); }, 1, Kind::kWords},
    {"float_to_double", [](const Case& c) -> uint64_t { return b(to_f64(f(c[0]))); }},
    {"double_to_float", [](const Case& c) -> uint64_t { return b(to_f32(wide(c))); }, 2, Kind::kDouble},
    {"compares", [](const Case& c) -> uint64_t {
         const float x = f(c[0]), y = f(c[1]);
         const bool holds[] = {x == y, x != y, x < y, x <= y, x > y, x >= y, lt_or_nan(x, y), le_or_nan(x, y), gt_or_nan(x, y), ge_or_nan(x, y), x == 0, x != x};
         uint64_t out = 0;
         for (const bool each : holds) out = out << 1 | uint64_t{each};
         return out;
     }, 2},
    {"bits_are_zero", [](const Case& c) -> uint64_t { return (b(f(c[0])) & 0x7FFFFFFF) == 0; }},

    {"wrapped_add", [](const Case& c) -> uint64_t { return uint32_t(plus(s(c[0]), s(c[1]))); }, 2, Kind::kWords},
    {"wrapped_subtract", [](const Case& c) -> uint64_t { return uint32_t(minus(s(c[0]), s(c[1]))); }, 2, Kind::kWords},
    {"wrapped_multiply", [](const Case& c) -> uint64_t { return uint32_t(times(s(c[0]), s(c[1]))); }, 2, Kind::kWords},
    {"wrapped_compares", [](const Case& c) -> uint64_t { return uint64_t{grows(s(c[0]))} << 1 | uint64_t{is_more(s(c[0]), s(c[1]))}; }, 2, Kind::kWords},
    {"wrapped_loop", [](const Case& c) -> uint64_t { return uint32_t(steps(s(c[0]), s(c[1] | 0x08000000))); }, 2, Kind::kWords},
    {"shifts", [](const Case& c) -> uint64_t { return uint64_t{lsl(c[0], c[1]) ^ lsr(c[0], c[1])} << 32 | uint32_t(asr(s(c[0]), c[1])); }, 2, Kind::kWords},
    {"integer_divide", [](const Case& c) -> uint64_t { const auto d = divide(s(c[0]), s(c[1])); return uint64_t{uint32_t(d.quotient)} << 32 | uint32_t(d.remainder); }, 2, Kind::kWords},
    {"unsigned_divide", [](const Case& c) -> uint64_t { const auto d = divide(c[0], c[1]); return uint64_t{d.quotient} << 32 | d.remainder; }, 2, Kind::kWords},

    // The seed once in a while, as the game does, and what comes after it.
    {"random", [](const Case& c) -> uint64_t { if (c[0] % 1000 == 0) seed_random(c[0]); return uint32_t(msr::crt::random()); }, 1, Kind::kWords},

    // Numbers as text, by the PC's C library: a label's count, a script's vector, a clock, and numbers in the scripts.
    // Not "%g", which the game writes in its log alone: macOS leaves a zero at the end of some.
    {"text_whole", [](const Case& c) -> uint64_t { return written("%.0f %.1f", to_f64(f(c[0])), to_f64(f(c[0]))); }},
    {"text_hundredths", [](const Case& c) -> uint64_t { return written("%.2f", to_f64(f(c[0]))); }},
    {"text_of_lua", [](const Case& c) -> uint64_t { char text[64]; *std::to_chars(text, text + 63, to_f64(f(c[0])), std::chars_format::general, 7).ptr = '\0'; return digest_of(text); }},
    {"number_of_text", [](const Case& c) -> uint64_t {
         char text[64];
         std::snprintf(text, sizeof text, "%d.%09ue%d", s(c[0]) >> 12, c[1] % 1'000'000'000, int(c[2] % 90) - 45);
         float read = 0;
         const int count = std::sscanf(text, "%f", &read);
         return uint64_t{b(to_f32(std::strtod(text, nullptr)))} << 32 | (b(read) + uint32_t(count));
     }, 3, Kind::kWords},
};

uint64_t mixed(uint64_t digest, uint64_t with) {
    digest = (digest ^ with) * 0xFF51AFD7ED558CCDu;
    return digest ^ digest >> 32;
}

// The digest of a kind, and how many cases were left out as accepted.
uint64_t run(const Kind& kind, int* left_out, bool tells) {
    Draw draw;
    draw.state ^= digest_of(kind.name);
    uint64_t digest = 1;
    *left_out = 0;
    for (int i = 0; i < kCases; ++i) {
        Case c = {};
        for (int k = 0; k < kind.given; ++k) c[size_t(k)] = kind.what == Kind::kWords ? draw.any() >> draw.below(32) : draw.number();
        if (kind.what == Kind::kWords && draw.below(4) == 0) c[draw.below(2)] = 0u - c[0];
        if (kind.what == Kind::kDouble && draw.below(2)) c[0] = (c[0] & 0x80000000) | (0x360 + draw.below(0x120)) << 20 | (draw.any() & 0xFFFFF);   // about what a float can hold
        if (kind.is_left_out && kind.is_left_out(c)) {
            ++*left_out;
            continue;
        }
        const uint64_t result = kind.result(c);
        digest = mixed(digest, result);
        if (tells) std::printf("%d: %08X %08X %08X gives %016llX\n", i, c[0], c[1], c[2], static_cast<unsigned long long>(result));
    }
    return digest;
}

std::string line(const char* name, uint64_t digest) {
    char text[100];
    std::snprintf(text, sizeof text, "%-20s %016llX", name, static_cast<unsigned long long>(digest));
    return text;
}

// Sums of many, which a compiler may want to take several at a time.
uint64_t many_at_once() {
    Draw draw;
    uint64_t digest = 1;
    std::vector<float> x(64), y(64);
    for (int i = 0; i < kCases / 64; ++i) {
        for (size_t k = 0; k < x.size(); ++k) x[k] = f((draw.any() & 0x807FFFFF) | (115 + draw.below(29)) << 23), y[k] = f((draw.any() & 0x807FFFFF) | (115 + draw.below(29)) << 23);
        const int count = int(draw.below(65));
        digest = mixed(mixed(digest, b(sum_of(x.data(), count))), b(dot_of(x.data(), y.data(), count)));
    }
    return digest;
}

}  // namespace

int main(int count, char** arguments) {
    set_game_float_mode();
    if (count == 3 && std::strcmp(arguments[1], "--all") == 0) {
        int left_out;
        for (const Kind& kind : kKinds)
            if (std::strcmp(kind.name, arguments[2]) == 0) return run(kind, &left_out, true), 0;
        return std::printf("there is no such kind\n"), 2;
    }
    std::vector<std::string> lines;
    for (const Kind& kind : kKinds) {
        int left_out;
        lines.push_back(line(kind.name, run(kind, &left_out, false)));
        if (left_out > kCases / 10) return std::printf("%s: %d cases left out\n", kind.name, left_out), 1;
    }
    lines.push_back(line("many_at_once", many_at_once()));
    if (count != 2) {
        for (const std::string& each : lines) std::printf("%s\n", each.c_str());
        return 0;
    }
    std::ifstream file(arguments[1]);
    std::vector<std::string> wanted;
    for (std::string each; std::getline(file, each);)
        if (!each.empty() && each[0] != '#') wanted.push_back(each.substr(0, each.find_last_not_of('\r') + 1));
    int other = lines.size() == wanted.size() ? 0 : 1;
    for (size_t i = 0; i < lines.size() && i < wanted.size(); ++i)
        if (lines[i] != wanted[i]) ++other, std::printf("%s here, %s\n", lines[i].c_str(), wanted[i].c_str());
    std::printf("%zu kinds of sums, %d other than they should be\n", lines.size(), other);
    return other ? 1 : 0;
}

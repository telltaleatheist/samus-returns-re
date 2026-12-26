// The built vertex programs' marks that make every one of them work out a corner's place alike, and the steps they take to it (docs/renderer.md, "The same
// place in every program"). Reads the Vulkan and the Metal form as they stand; tools/build_shaders.py looks at Direct3D's. Draws nothing.
#include <map>
#include <set>
#include <string>
#include <string_view>

#include "check.h"
#include "platform/gfx/built_shaders.h"

namespace {

// By SPIR-V's own numbers.
enum Op : uint32_t { kExtInst = 12, kConstant = 43, kVariable = 59, kLoad = 61, kStore = 62, kAccessChain = 65, kDecorate = 71, kShuffle = 79, kExtract = 81, kInsert = 82,
                     kFAdd = 129, kFSub = 131, kFMul = 133, kFDiv = 136, kFRem = 140, kTimesFirst = 142, kTimesLast = 146, kDot = 148, kPhi = 245 };
constexpr uint32_t kBuiltIn = 11, kInvariant = 18, kLocation = 30, kNoContraction = 42, kPosition = 0;

struct Step {
    uint32_t op;
    std::vector<uint32_t> rest;   // after its type and its own number
};

struct Program {
    std::map<uint32_t, Step> steps;
    std::map<uint32_t, std::map<uint32_t, uint32_t>> marks;
    std::vector<std::pair<uint32_t, uint32_t>> stores;
    std::set<uint32_t> walked;
    int unmarked = 0, joined = 0, marked = 0;

    explicit Program(const msr::gfx::ShaderBytes& bytes) {
        std::vector<uint32_t> words(bytes.size / 4);
        std::memcpy(words.data(), bytes.data, words.size() * 4);
        for (size_t i = 5; i < words.size() && words[i] >> 16; i += words[i] >> 16) {
            const uint32_t op = words[i] & 0xFFFF, count = words[i] >> 16;
            const uint32_t* w = &words[i];
            if (op == kDecorate)
                marks[w[1]][w[2]] = count > 3 ? w[3] : 0;
            else if (op == kStore)
                stores.push_back({w[1], w[2]});
            else if (count >= 3 && (op == 1 || op == kExtInst || (op >= 41 && op <= 46) || (op >= kVariable && op != kStore && op != 72)))
                steps[w[2]] = {op, {w + 3, w + count}};
        }
    }

    bool has(uint32_t id, uint32_t mark) const {
        const auto m = marks.find(id);
        return m != marks.end() && m->second.count(mark);
    }

    // Which of the words that follow are steps too.
    static bool is_step(const Step& s, size_t i) {
        switch (s.op) {
        case kConstant: case kVariable: return false;
        case kLoad: case kExtract: return i == 0;
        case kShuffle: case kInsert: return i < 2;
        case kExtInst: return i > 1;
        case kPhi: return i % 2 == 0;
        default: return true;
        }
    }

    // Back from a value to all that it is made of. Which row is read is no part of it.
    void walk(uint32_t id) {
        const auto found = steps.find(id);
        if (found == steps.end() || !walked.insert(id).second)
            return;
        const Step& s = found->second;
        joined += s.op == kDot || s.op == kExtInst;
        if (s.op == kFAdd || s.op == kFSub || s.op == kFMul || s.op == kFDiv || s.op == kFRem || (s.op >= kTimesFirst && s.op <= kTimesLast))
            ++(has(id, kNoContraction) ? marked : unmarked);
        for (size_t i = 0; i < s.rest.size(); ++i)
            if (is_step(s, i) && !(s.op == kAccessChain && i > 0))
                walk(s.rest[i]);
    }

    // The steps to a value written out as a number, the same for two programs that take the same ones.
    std::map<uint32_t, size_t> known;
    size_t written(uint32_t id) {
        if (const auto k = known.find(id); k != known.end())
            return k->second;
        const auto found = steps.find(id);
        if (found == steps.end())
            return 0;
        const Step& s = found->second;
        std::string text = std::to_string(s.op);
        for (size_t i = 0; i < s.rest.size(); ++i)
            if (is_step(s, i))
                text += "," + std::to_string(written(s.rest[i]));
            else if (s.op != kPhi && !(s.op == kExtInst && i == 0))
                text += ":" + std::to_string(s.rest[i]);
        if (has(id, kLocation))
            text += "@" + std::to_string(marks[id][kLocation]);
        return known[id] = std::hash<std::string>{}(text);
    }
};

}  // namespace

int main() {
    int programs = 0;
    std::map<size_t, int> ways;
    for (unsigned i = 0; i < msr::gfx::kBuiltShaderCount; ++i) {
        const msr::gfx::BuiltShader& b = msr::gfx::kBuiltShaders[i];
        const std::string name = b.name;
        if (name.find("vertex") == std::string::npos)
            continue;
        ++programs;
        Program p(b.spirv);
        size_t way = 0;
        int places = 0;
        for (const auto& [to, value] : p.stores)
            if (p.has(to, kBuiltIn) && p.marks[to][kBuiltIn] == kPosition) {
                ++places;
                same((name + ", Vulkan: the place is marked").c_str(), p.has(to, kInvariant), 1);
                p.walk(value);
                way = p.written(value);
            }
        same((name + ": places it gives").c_str(), places, 1);
        same((name + ", Vulkan: steps to the place without the mark").c_str(), p.unmarked, 0);
        same((name + ", Vulkan: dot products and the like on the way").c_str(), p.joined, 0);
        CHECK(p.marked > 8);
        const std::string_view metal(reinterpret_cast<const char*>(b.msl.data), b.msl.size);
        same((name + ", Metal: the place is marked").c_str(), metal.find("float4 gl_Position [[position, invariant]]") != metal.npos, 1);
        if (p.marked > 100)   // a material's
            ++ways[way];
    }
    same("vertex programs", programs, 25);
    // Those of the materials: 19 alike, and the three that can take the depth farther away.
    same("ways to the place", (long long)ways.size(), 2);
    for (const auto& [way, count] : ways)
        CHECK(count == 19 || count == 3);
    return finish("The same place in every program");
}

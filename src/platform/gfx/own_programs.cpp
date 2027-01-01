// SPDX-License-Identifier: MIT
#include "platform/gfx/own_programs.h"

#include <algorithm>
#include <cstring>
#include <exception>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3dcompiler.h>
#endif

#include "platform/gfx/built_shaders.h"
#include "platform/gfx/draw_rules.h"

namespace msr::gfx {

Kind kind_of(const ShaderDraw& what) {
    const PixelNumbers& p = what.pixel;
    const LightNumbers& l = what.lights;
    Kind kind;
    auto& c = kind.choices;
    const auto set = [&c](size_t at, int value) { c[at] = int8_t(value); };
    const int stages = std::clamp(p.alpha_test[3], 0, 6);
    const auto stage = [&](size_t from, size_t part, const int32_t (&its_from)[4], const int32_t (&its_part)[4]) {
        const int how = its_from[3];
        const int inputs = how == 4 || how == 8 || how == 9 ? 3 : how == 1 || how == 2 || how == 3 || how == 5 ? 2 : 1;
        for (size_t i = 0; i < size_t(inputs); ++i) {
            const int source = its_from[i];
            set(from + i, source <= 5 || source == 13 || source == 14 ? source : 15);
            set(part + i, its_part[i]);
        }
        set(from + 3, inputs == 1 ? 0 : how);
        set(part + 3, its_part[3]);
    };
    for (size_t i = 0; i < size_t(stages); ++i) {
        stage(Kind::kColorFrom + 4 * i, Kind::kColorPart + 4 * i, p.color_from[i], p.color_part[i]);
        stage(Kind::kAlphaFrom + 4 * i, Kind::kAlphaPart + 4 * i, p.alpha_from[i], p.alpha_part[i]);
        if (i < 4 && i + 2 < size_t(stages)) {   // what it keeps is there for the stage after the next
            set(Kind::kKeepsColor + i, p.keeps_color[i] != 0);
            set(Kind::kKeepsAlpha + i, p.keeps_alpha[i] != 0);
        }
    }
    set(Kind::kStages, stages);
    set(Kind::kReads, p.linear_looks[3] & 7);
    for (size_t i = 0; i < 3; ++i)
        set(Kind::kBorders + i, (p.linear_looks[3] >> i & 1) && (p.looks[i][2] != 0 || p.looks[i][3] != 0));
    set(Kind::kAlphaTest, p.alpha_test[0] && p.alpha_test[1] != 1 && p.alpha_test[1] >= 0 && p.alpha_test[1] < 8 ? p.alpha_test[1] : -1);
    set(Kind::kFog, int(p.fog_color[3]));
    set(Kind::kLights, -1);
    for (size_t i = 0; i < 3; ++i)
        set(Kind::kTables + i, -1);
    if (l.uses[0] != 0) {
        const size_t lights = size_t(std::clamp(int(l.overall[3]), 0, 8));
        set(Kind::kLights, int(lights));
        set(Kind::kFresnel, l.uses[1] != 0);
        set(Kind::kFresnel + 1, l.uses[2] != 0);
        for (size_t i = 0; i < 3; ++i)
            if (l.table_uses[i][0] != 0)
                set(Kind::kTables + i, int(l.table_uses[i][1]));
        for (size_t i = 0; i < lights; ++i) {
            set(Kind::kPoints + i, l.places[i][3] != 0);
            set(Kind::kFallsOff + i, l.diffuse[i][3] != 0);
        }
    }
    return kind;
}

size_t OwnPrograms::Hash::operator()(const Kind& kind) const {
    uint64_t sum = 0xCBF29CE484222325;
    for (const int8_t c : kind.choices)
        sum = (sum ^ uint8_t(c)) * 0x100000001B3;
    return size_t(sum);
}

OwnPrograms::OwnPrograms(std::unique_ptr<ProgramMaker> maker) : maker_(std::move(maker)) {
    if (!maker_)
        return;
    try {
        thread_ = std::thread([this] { run(); });
    } catch (const std::system_error&) {
        maker_.reset();   // there can be no thread: today's program draws everything
    }
}

OwnPrograms::~OwnPrograms() { end(); }

void OwnPrograms::end() {
    if (thread_.joinable()) {
        {
            const std::lock_guard lock(mutex_);
            ends_ = true;
        }
        changed_.notify_all();
        thread_.join();
    }
    take_answers();
    jobs_.clear();
    answered_ = asked_;
    maker_.reset();
}

SDL_GPUGraphicsPipeline* OwnPrograms::find(const Way& way, const Kind& kind) {
    if (has_answers_.load(std::memory_order_acquire))
        take_answers();
    const auto [found, is_new] = kinds_.try_emplace(kind);
    Its& its = found->second;
    for (const Entry& e : its.entries)
        if (e.way.program == way.program && e.way.by_distance == way.by_distance && e.way.rules == way.rules)
            return e.pipeline;
    if (its.failed || !maker_ || asked_ >= kMost)
        return nullptr;
    its.entries.push_back({way, nullptr});
    {
        const std::lock_guard lock(mutex_);
        jobs_.push_back({{way, kind}, &its, its.entries.size() - 1});
    }
    ++asked_;
    changed_.notify_all();
    return nullptr;
}

void OwnPrograms::take_answers() {
    std::vector<Answer> answers;
    {
        const std::lock_guard lock(mutex_);
        answers.swap(answers_);
        has_answers_.store(false, std::memory_order_relaxed);
    }
    for (const Answer& a : answers) {
        ++answered_;
        a.its->entries[a.entry].pipeline = a.pipeline;
        if (a.pipeline)
            ++made_;
        else if (!std::exchange(a.its->failed, true) && on_failure)
            on_failure(a.why_not);
    }
}

std::vector<SDL_GPUGraphicsPipeline*> OwnPrograms::all() {
    std::vector<SDL_GPUGraphicsPipeline*> out;
    for (const auto& [kind, its] : kinds_)
        for (const Entry& e : its.entries)
            if (e.pipeline)
                out.push_back(e.pipeline);
    return out;
}

void OwnPrograms::run() {
    std::unique_lock lock(mutex_);
    for (;;) {
        changed_.wait(lock, [this] { return !jobs_.empty() || ends_; });
        if (ends_)
            return;
        const Asked asked = std::move(jobs_.front());
        jobs_.pop_front();
        lock.unlock();
        Answer answer{asked.its, asked.entry, nullptr, {}};
        try {
            answer.pipeline = maker_->make(asked.job, &answer.why_not);
        } catch (const std::exception& e) {   // for want of memory
            answer.why_not = e.what();
        }
        lock.lock();
        answers_.push_back(std::move(answer));
        has_answers_.store(true, std::memory_order_release);
    }
}

SDL_GPUGraphicsPipeline* make_pipeline(SDL_GPUDevice* device, const Way& way, const PipelineParts& parts) {
    const SDL_GPUVertexBufferDescription buffer = {0, sizeof(ShaderVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    SDL_GPUVertexAttribute inputs[kProgramInputs];
    for (uint32_t i = 0; i < kProgramInputs; ++i)
        inputs[i] = {i, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, i * uint32_t(sizeof ShaderVertex::inputs[0])};
    SDL_GPUColorTargetDescription target = {};
    target.format = parts.color_format;
    target.blend_state = way.rules.blend;
    SDL_GPUGraphicsPipelineCreateInfo p = {};
    p.vertex_shader = parts.vertex;
    p.fragment_shader = parts.pixel;
    p.vertex_input_state = {&buffer, 1, inputs, kProgramInputs};
    p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    p.rasterizer_state.enable_depth_clip = true;
    p.rasterizer_state.cull_mode = way.rules.cull;
    p.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    p.depth_stencil_state = way.rules.depth_stencil;
    p.target_info.color_target_descriptions = &target;
    p.target_info.num_color_targets = 1;
    p.target_info.has_depth_stencil_target = true;
    p.target_info.depth_stencil_format = parts.depth_format;
    return SDL_CreateGPUGraphicsPipeline(device, &p);
}

namespace {

SDL_GPUShader* make_shader(SDL_GPUDevice* device, SDL_GPUShaderFormat format, const std::string& code, const char* entry, bool vertex) {
    SDL_GPUShaderCreateInfo s = {};
    s.format = format;
    s.code = reinterpret_cast<const Uint8*>(code.data());
    s.code_size = code.size();
    s.entrypoint = entry;
    s.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
    s.num_uniform_buffers = vertex ? 1 : 3;
    s.num_samplers = vertex ? 0 : 3;
    return SDL_CreateGPUShader(device, &s);
}

std::string text_of(const ShaderBytes& bytes) { return {reinterpret_cast<const char*>(bytes.data), bytes.size}; }

// The choices as the text of a program wants them, before it.
std::string told(const Kind& kind, const char* as) {
    std::string out;
    for (size_t i = 0; i < Kind::kCount; ++i)
        out += as + std::to_string(i) + " = " + std::to_string(kind.choices[i]) + ";\n";
    return out;
}

// SPIR-V with each of its specialization constants set: SDL has no other way to give them (3.4.12). Empty when they aren't all there.
std::string with_constants(const ShaderBytes& bytes, const Kind& kind) {
    enum : uint32_t { kConstant = 50, kDecorate = 71, kNumber = 1 };
    std::vector<uint32_t> words(bytes.size / 4);
    std::memcpy(words.data(), bytes.data, words.size() * 4);
    std::unordered_map<uint32_t, uint32_t> numbers;   // of each that has one
    size_t set = 0;
    for (size_t i = 5; i < words.size() && words[i] >> 16; i += words[i] >> 16) {
        const uint32_t op = words[i] & 0xFFFF, count = words[i] >> 16;
        if (i + count > words.size())
            return {};
        if (op == kDecorate && count == 4 && words[i + 2] == kNumber) {
            numbers[words[i + 1]] = words[i + 3];
        } else if (op == kConstant && count == 4) {
            const auto found = numbers.find(words[i + 2]);
            if (found == numbers.end() || found->second >= Kind::kCount)
                return {};
            words[i + 3] = uint32_t(int32_t(kind.choices[found->second]));
            ++set;
        }
    }
    return set == Kind::kCount ? std::string(reinterpret_cast<const char*>(words.data()), words.size() * 4) : std::string();
}

class Maker : public ProgramMaker {
public:
    Maker(SDL_GPUDevice* device, SDL_GPUShader* const* vertex_programs, SDL_GPUTextureFormat color_format, SDL_GPUTextureFormat depth_format)
        : device_(device), vertex_programs_(vertex_programs), color_format_(color_format), depth_format_(depth_format) {}
    ~Maker() override {
        for (const Kept& k : pixel_)
            SDL_ReleaseGPUShader(device_, k.shader);
    }

    SDL_GPUGraphicsPipeline* make(const OwnJob& job, std::string* why_not) override {
        const auto failed = [&](const char* what) {
            if (why_not->empty())
                *why_not = std::string(what) + ": " + SDL_GetError();
            return nullptr;
        };
        SDL_ClearError();
        SDL_GPUShader* const vertex = vertex_for(job.way.program, why_not);
        if (!vertex)
            return failed("the vertex program");
        SDL_GPUShader* const pixel = pixel_for(job.way.by_distance, job.kind, why_not);
        if (!pixel)
            return failed("the pixel program");
        SDL_GPUGraphicsPipeline* const made = make_pipeline(device_, job.way, {vertex, pixel, color_format_, depth_format_});
        return made ? made : failed("the pipeline");
    }

protected:
    virtual SDL_GPUShader* vertex_for(Program program, std::string*) { return vertex_programs_[size_t(program)]; }
    virtual SDL_GPUShader* make_pixel(bool by_distance, const Kind& kind, std::string* why_not) = 0;
    static const char* entry(bool by_distance) { return by_distance ? "mixed_color_by_distance" : "mixed_color"; }

    SDL_GPUDevice* const device_;

private:
    struct Kept {
        bool by_distance;
        Kind kind;
        SDL_GPUShader* shader;
    };
    SDL_GPUShader* pixel_for(bool by_distance, const Kind& kind, std::string* why_not) {
        for (const Kept& k : pixel_)
            if (k.by_distance == by_distance && k.kind == kind)
                return k.shader;
        SDL_GPUShader* const made = make_pixel(by_distance, kind, why_not);
        if (made)
            pixel_.push_back({by_distance, kind, made});
        return made;
    }

    SDL_GPUShader* const* const vertex_programs_;
    const SDL_GPUTextureFormat color_format_, depth_format_;
    std::vector<Kept> pixel_;
};

class VulkanMaker : public Maker {
    using Maker::Maker;
    SDL_GPUShader* make_pixel(bool by_distance, const Kind& kind, std::string* why_not) override {
        const std::string code = with_constants(kOwnShaders.spirv[by_distance], kind);
        if (code.empty()) {
            *why_not = "the pixel program's constants aren't as they should be";
            return nullptr;
        }
        return make_shader(device_, SDL_GPU_SHADERFORMAT_SPIRV, code, entry(by_distance), false);
    }
};

class MetalMaker : public Maker {
    using Maker::Maker;
    SDL_GPUShader* make_pixel(bool by_distance, const Kind& kind, std::string*) override {
        return make_shader(device_, SDL_GPU_SHADERFORMAT_MSL, told(kind, "constant int choice_") + text_of(kOwnShaders.msl[by_distance]), entry(by_distance), false);
    }
};

#ifdef _WIN32
// Direct3D takes a pixel program of Windows' own compiler only beside a vertex program of the same, so that one makes both.
class WindowsMaker : public Maker {
public:
    WindowsMaker(SDL_GPUDevice* device, SDL_GPUShader* const* vertex_programs, SDL_GPUTextureFormat color_format, SDL_GPUTextureFormat depth_format, HMODULE library, pD3DCompile compile)
        : Maker(device, vertex_programs, color_format, depth_format), library_(library), compile_(compile) {}
    ~WindowsMaker() override {
        for (SDL_GPUShader* const s : vertex_)
            SDL_ReleaseGPUShader(device_, s);
        FreeLibrary(library_);
    }

private:
    SDL_GPUShader* vertex_for(Program program, std::string* why_not) override {
        SDL_GPUShader*& its = vertex_[size_t(program)];
        if (const char* const name = facts_of(program).entry; !its && name)
            its = compiled(text_of(kOwnShaders.hlsl), name, true, why_not);
        return its;
    }
    SDL_GPUShader* make_pixel(bool by_distance, const Kind& kind, std::string* why_not) override {
        return compiled("#define OWN\n" + told(kind, "static const int choice_") + text_of(kOwnShaders.hlsl), entry(by_distance), false, why_not);
    }
    SDL_GPUShader* compiled(const std::string& text, const char* name, bool vertex, std::string* why_not) {
        ID3DBlob *code = nullptr, *says = nullptr;
        const HRESULT result = compile_(text.data(), text.size(), nullptr, nullptr, nullptr, name, vertex ? "vs_5_1" : "ps_5_1", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &says);
        SDL_GPUShader* made = nullptr;
        if (SUCCEEDED(result) && code)
            made = make_shader(device_, SDL_GPU_SHADERFORMAT_DXBC, {static_cast<const char*>(code->GetBufferPointer()), code->GetBufferSize()}, name, vertex);
        else
            *why_not = says ? std::string(static_cast<const char*>(says->GetBufferPointer())) : "Windows' compiler gave " + std::to_string(result);
        if (code)
            code->Release();
        if (says)
            says->Release();
        return made;
    }

    HMODULE library_;
    pD3DCompile compile_;
    SDL_GPUShader* vertex_[size_t(Program::kCount)] = {};
};

std::unique_ptr<ProgramMaker> windows_maker(SDL_GPUDevice* device, SDL_GPUShader* const* vertex_programs, SDL_GPUTextureFormat color_format, SDL_GPUTextureFormat depth_format, std::string* why_not) {
    const HMODULE library = LoadLibraryExW(L"d3dcompiler_47.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);   // from there alone, never from beside us
    const auto compile = library ? reinterpret_cast<pD3DCompile>(reinterpret_cast<void*>(GetProcAddress(library, "D3DCompile"))) : nullptr;
    if (compile)
        return std::make_unique<WindowsMaker>(device, vertex_programs, color_format, depth_format, library, compile);
    if (library)
        FreeLibrary(library);
    *why_not = "Windows has no d3dcompiler_47.dll";
    return nullptr;
}
#endif

}  // namespace

std::unique_ptr<ProgramMaker> program_maker(SDL_GPUDevice* device, SDL_GPUShader* const* vertex_programs, SDL_GPUTextureFormat color_format, SDL_GPUTextureFormat depth_format, std::string* why_not) {
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
    if (formats & SDL_GPU_SHADERFORMAT_MSL)
        return std::make_unique<MetalMaker>(device, vertex_programs, color_format, depth_format);
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV)
        return std::make_unique<VulkanMaker>(device, vertex_programs, color_format, depth_format);
#ifdef _WIN32
    if (formats & SDL_GPU_SHADERFORMAT_DXBC)
        return windows_maker(device, vertex_programs, color_format, depth_format, why_not);
#endif
    *why_not = "this graphics API has no way to make them";
    return nullptr;
}

}  // namespace msr::gfx

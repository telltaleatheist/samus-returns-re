// SPDX-License-Identifier: MIT
// Each kind of surface gets a pixel program of its own, which asks nothing while it draws. They are made on a thread of their own while the game goes on, and
// until one is ready today's program draws, which can do every kind. docs/renderer.md, "Programs of their own".
#pragma once
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "platform/gfx/shader_draw.h"

namespace msr::gfx {

// All that a pixel's program chooses by, of one draw: what isn't used is always the same, so draws that need the same program are of one kind.
// tools/build_shaders.py, own_choices, has them in the same order.
struct Kind {
    enum : size_t {
        kColorFrom = 0, kColorPart = 24, kAlphaFrom = 48, kAlphaPart = 72,   // six stages, four each
        kKeepsColor = 96, kKeepsAlpha = 100, kStages = 104, kReads = 105, kBorders = 106,
        kAlphaTest = 109,                                                    // how it compares; -1: not at all
        kFog = 110, kLights = 111,                                           // how many; -1: no stage takes any of it
        kFresnel = 112, kTables = 114,                                       // what each is looked up by; -1: it is off
        kPoints = 117, kFallsOff = 125, kCount = 133
    };
    std::array<int8_t, kCount> choices = {};
    bool operator==(const Kind&) const = default;
};
Kind kind_of(const ShaderDraw& what);

struct OwnJob {
    Way way;
    Kind kind;
};

// What the thread does. Nobody else calls it after the thread has begun, and it is gone when the thread has ended.
class ProgramMaker {
public:
    virtual ~ProgramMaker() = default;
    virtual SDL_GPUGraphicsPipeline* make(const OwnJob& job, std::string* why_not) = 0;
};

// Of all but the constructor and the destructor: for the thread that draws.
class OwnPrograms {
public:
    explicit OwnPrograms(std::unique_ptr<ProgramMaker> maker);
    ~OwnPrograms();   // waits for the one that is being made, and asks for no more
    OwnPrograms(const OwnPrograms&) = delete;
    OwnPrograms& operator=(const OwnPrograms&) = delete;

    // Null while there is none. The first time it is asked for, and the thread gets to it after those asked for before.
    SDL_GPUGraphicsPipeline* find(const Way& way, const Kind& kind);
    bool is_making() const { return asked_ > answered_; }
    bool can_make() const { return maker_ != nullptr; }
    size_t made() const { return made_; }
    std::vector<SDL_GPUGraphicsPipeline*> all();   // once the thread is at rest or ended, for who lets go of them
    void end();                                    // the same as the destructor; `find` still gives what is there
    // Told once for each kind that can't have one. That kind stays with today's program.
    std::function<void(const std::string& why)> on_failure;

    static constexpr size_t kMost = 1024;   // the whole game has far fewer; beyond it none is made

private:
    struct Entry {
        Way way;
        SDL_GPUGraphicsPipeline* pipeline = nullptr;
    };
    struct Its {
        std::vector<Entry> entries;
        bool failed = false;
    };
    struct Hash {
        size_t operator()(const Kind& kind) const;
    };
    struct Answer {
        Its* its;
        size_t entry;
        SDL_GPUGraphicsPipeline* pipeline;
        std::string why_not;
    };
    struct Asked {
        OwnJob job;
        Its* its;       // only handed back
        size_t entry;
    };
    void run();
    void take_answers();

    std::unordered_map<Kind, Its, Hash> kinds_;   // its values stay where they are
    size_t asked_ = 0, answered_ = 0, made_ = 0;

    std::unique_ptr<ProgramMaker> maker_;
    std::mutex mutex_;                            // for the three below it
    std::condition_variable changed_;
    std::deque<Asked> jobs_;
    std::vector<Answer> answers_;
    bool ends_ = false;
    std::atomic<bool> has_answers_ = false;
    std::thread thread_;
};

// What each of our pipelines is made with. The shaders are someone else's and outlive the thread.
struct PipelineParts {
    SDL_GPUShader *vertex, *pixel;
    SDL_GPUTextureFormat color_format, depth_format;
};
SDL_GPUGraphicsPipeline* make_pipeline(SDL_GPUDevice* device, const Way& way, const PipelineParts& parts);

// For the device's own graphics API. `vertex_programs`: by Program. Null where it can't be done, such as without Windows' compiler.
std::unique_ptr<ProgramMaker> program_maker(SDL_GPUDevice* device, SDL_GPUShader* const* vertex_programs, SDL_GPUTextureFormat color_format, SDL_GPUTextureFormat depth_format, std::string* why_not);

}  // namespace msr::gfx

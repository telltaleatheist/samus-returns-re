// SPDX-License-Identifier: MIT
// The computer's graphics card through SDL's GPU API: pictures of our own to draw in, cleared, copied, read back and saved.
// It knows nothing of the game's settings. One thread uses it, the one that made it. docs/renderer.md.
// Adapted from the A Link Between Worlds rebuild's renderer.
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "platform/gfx/built_shaders.h"
#include "platform/gfx/own_programs.h"
#include "platform/gfx/shader_draw.h"

namespace msr::gfx {

// A picture in memory: 8 bits each of red, green, blue and alpha, the top row first.
struct Image {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;

    bool save_png(const std::string& path) const;   // as a screen shows it, so without its alpha. The path is UTF-8; SDL_GetError() says why not
    // The console keeps its pictures lying on their left side: each row runs up the screen. This stands one up.
    Image upright() const;
};

struct Rect {
    int x = 0, y = 0, width = 0, height = 0;   // from the top left corner
};

// The largest piece of `into_width` by `into_height` with the proportions of `width` by `height`, in the middle.
Rect fitted(int width, int height, int into_width, int into_height);

struct Clear {
    bool color = false, depth = false;
    float rgba[4] = {0, 0, 0, 0};
    float to_depth = 1;
};

class GraphicsCard {
public:
    using Picture = int;   // -1 is none
    using Texture = int;

    struct Failure {
        bool no_graphics = false;   // this computer, or SDL's video driver, has no card for us; else something of ours is broken
        std::string why;
    };

    // Every shader is made here, so a broken one is known at once. `debug` turns on the graphics API's own checks.
    static std::unique_ptr<GraphicsCard> open(Failure* failure, bool debug = false);
    ~GraphicsCard();
    GraphicsCard(const GraphicsCard&) = delete;
    GraphicsCard& operator=(const GraphicsCard&) = delete;

    const char* api() const;   // as SDL names it: "metal", "vulkan", "direct3d12"

    // -1 or false when the graphics API refuses, and problem() says why.
    Picture make_picture(int width, int height);   // black, with depths of its own
    Picture make_copy(int width, int height);      // black, and only ever copied to and read
    // With more `sizes` than one, each is half the one before, and `rgba` has them one after the other.
    Texture make_texture(int width, int height, const uint8_t* rgba, int sizes = 1);
    bool resize_picture(Picture picture, int width, int height);   // what was in it is stretched to that; the depths begin anew
    void forget_picture(Picture picture);   // the same as forget_texture
    void forget_texture(Texture texture);   // let go once what was asked for with it is done
    int height(Picture picture) const { return pictures_.at(size_t(picture)).height; }
    bool clear(Picture picture, const Clear& what);
    // What a texture of the shader's is: one of ours, or a picture other than the one drawn in, or neither when it isn't read.
    struct Source {
        Texture texture = -1;
        Picture picture = -1;
    };
    bool draw(Picture in, const ShaderDraw& what, const Source (&sources)[3]);
    // Colors only, stretched to fit.
    bool copy(Picture from, const Rect& source, Picture to, const Rect& target);
    // The picture's colors, once everything asked for before is done.
    bool read(Picture picture, Image* out);

    // Pictures are shown in that window from here on; it has to outlive this. `vsync`: each waits for the screen's refresh.
    bool show_in(SDL_Window* window, bool vsync);
    // The picture in the window, as large as fits, with black around it. False when nothing was shown: the window may be hidden.
    bool show(Picture picture);

    // The card is still at something that it was given so long ago.
    // Gives the card what waits, and waits until it is done with all that it was given since the last picture was shown, but no longer than that. How long that took, in ns,
    // `longest` at least if it isn't done. 0: there was nothing.
    uint64_t time_work(uint64_t longest);
    bool is_behind(uint64_t ns) const { return !at_work_.empty() && SDL_GetTicksNS() - at_work_.front().since > ns && !SDL_QueryGPUFence(device_, at_work_.front().fence); }

    const std::string& problem() const { return problem_; }
    // Pieces of work that the card hasn't been given yet. It gets them when a picture is shown or read, and at the latest when so many
    // wait: too much at once is lost without an error (docs/renderer.md, "The window").
    static constexpr uint32_t kMostWaiting = 256;
    // The same for the vertices that wait with them, and how many times the card may still be at such work while more is made ready: so what
    // is drawn faster than the card draws it takes no more and more memory (docs/renderer.md, "Memory").
    static constexpr uint32_t kMostVertexBytes = 32u << 20;
    static constexpr size_t kMostAtWork = 2;
    uint32_t waiting() const { return commands_ ? waiting_ : 0; }
    size_t pipelines() const { return pipelines_.size(); }   // one for each program and set of rules drawn with, and those of ways_at_start()
    // Told of a way of drawing that the card's driver had to be given in the midst of it all, which can hold up the picture: once for each.
    std::function<void(const Way& way)> on_late_way;
    // From here on each kind of surface gets a pixel program of its own, made on a thread of its own; none is asked for or used after `false`. A picture drawn with
    // one may be another by 1 of 255 in single pixels. docs/renderer.md, "Programs of their own".
    void draw_with_own_programs(bool on);
    bool has_own_programs() const { return uses_own_ && own_->can_make(); }
    bool is_making_programs() const { return uses_own_ && own_->is_making(); }
    size_t own_programs() const { return own_ ? own_->made() : 0; }   // pipelines: one for each kind and Way
    std::function<void(const std::string& why)> on_no_own_program;   // once for each kind that can't have one, or once for all

private:
    struct PictureParts {
        SDL_GPUTexture *color, *depth;   // no depth: a copy
        int width, height;
    };
    bool make_parts(int width, int height, bool with_depth, PictureParts* out);
    Picture keep(const PictureParts& parts);
    bool blacken(Picture picture);
    void stretch(const PictureParts& a, const Rect& source, const PictureParts& b, const Rect& target);   // while nothing is drawn
    struct LookKept {
        Look look;
        SDL_GPUSampler* sampler;
    };

    struct Work {
        SDL_GPUFence* fence;
        uint64_t since;  // when the card was given it, in ns
        bool is_shown;   // in the window
    };

    GraphicsCard() = default;
    bool start();
    bool fail(const char* what);   // problem() from SDL's error; false
    SDL_GPUCommandBuffer* commands();
    SDL_GPUCopyPass* uploading();         // after commands()
    SDL_GPURenderPass* draw_in(Picture picture, const Clear& first);
    void stop_drawing();                  // before anything else is asked of `commands_`
    bool submit(bool is_shown = false);   // what waits, once the card is at no more than kMostAtWork
    void rest_until_done(const Work& work);
    void rest_until_window_is_free();     // for its next picture
    bool finish();                 // submit(), and wait until all is done
    SDL_GPUShader* make_shader(const char* name, bool vertex, uint32_t samplers);
    SDL_GPUTexture* make(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int width, int height, int sizes = 1);
    SDL_GPUGraphicsPipeline* pipeline(const Way& way);
    SDL_GPUSampler* sampler(const Look& look);
    bool upload(const std::vector<ShaderVertex>& vertices, uint32_t* start);   // where they lie in `vertices_`

    SDL_GPUDevice* device_ = nullptr;
    SDL_Window* window_ = nullptr;
    SDL_GPUCommandBuffer* commands_ = nullptr;
    SDL_GPURenderPass* drawing_ = nullptr;    // in `commands_`, open from one draw to the next
    Picture drawn_in_ = -1;                   // the picture it draws in
    SDL_GPUCommandBuffer* uploads_ = nullptr; // what goes to the card before `commands_`, none without it
    SDL_GPUCopyPass* uploading_ = nullptr;    // in `uploads_`, open until they go
    uint32_t waiting_ = 0;
    uint32_t vertex_bytes_ = 0;               // of what waits
    std::deque<Work> at_work_;                // what the card was given, the oldest first
    uint64_t begun_ = 0;                      // when it was given the first since the last picture was shown, in ns; 0: nothing since
    SDL_GPUTextureFormat depth_format_ = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUShader* programs_[size_t(Program::kCount)] = {};
    SDL_GPUShader *color_ = nullptr, *color_by_distance_ = nullptr;
    SDL_GPUBuffer* vertices_ = nullptr;
    SDL_GPUTransferBuffer* vertices_up_ = nullptr;
    uint32_t vertices_size_ = 0, vertices_used_ = 0;   // in bytes. The draws lie one after another in both buffers
    std::vector<PictureParts> pictures_;
    std::vector<SDL_GPUTexture*> textures_;   // null: let go
    std::vector<Way> ways_;                          // that it has pipelines for
    std::vector<SDL_GPUGraphicsPipeline*> pipelines_;   // by their places there
    std::vector<LookKept> looks_;
    Texture unread_ = -1;   // 0, 0, 0, 0: bound where a draw reads nothing, or a texture that is off
    std::unique_ptr<OwnPrograms> own_;                  // from when it was first asked for
    bool uses_own_ = false;
    std::string problem_;
};

}  // namespace msr::gfx

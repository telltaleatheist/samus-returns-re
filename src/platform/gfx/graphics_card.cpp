// SPDX-License-Identifier: MIT
#include "platform/gfx/graphics_card.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <tuple>
#include <utility>

#include "platform/gfx/draw_rules.h"

namespace msr::gfx {
namespace {

constexpr SDL_GPUTextureFormat kColorFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr SDL_GPUShaderFormat kShaderFormats = SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL;

bool inside(const Rect& r, int width, int height) {
    return r.x >= 0 && r.y >= 0 && r.width > 0 && r.height > 0 && r.width <= width - r.x && r.height <= height - r.y;
}

}  // namespace

bool Image::save_png(const std::string& path) const {
    if (width <= 0 || height <= 0 || rgba.size() != size_t(width) * size_t(height) * 4)
        return SDL_SetError("the picture is empty");
    SDL_Surface* const s = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
    if (!s)
        return false;
    const size_t row = size_t(width) * 4;
    for (int y = 0; y < height; ++y) {
        uint8_t* const to = static_cast<uint8_t*>(s->pixels) + ptrdiff_t(y) * s->pitch;
        std::memcpy(to, &rgba[size_t(y) * row], row);
        for (size_t x = 3; x < row; x += 4)
            to[x] = 255;
    }
    const bool saved = SDL_SavePNG(s, path.c_str());
    SDL_DestroySurface(s);
    return saved;
}

Image Image::upright() const {
    Image out{height, width, std::vector<uint8_t>(rgba.size())};
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            std::memcpy(&out.rgba[(size_t(width - 1 - x) * size_t(height) + size_t(y)) * 4], &rgba[(size_t(y) * size_t(width) + size_t(x)) * 4], 4);
    return out;
}

std::unique_ptr<GraphicsCard> GraphicsCard::open(Failure* failure, bool debug) {
    std::unique_ptr<GraphicsCard> card(new GraphicsCard);
    card->device_ = SDL_CreateGPUDevice(kShaderFormats | SDL_GPU_SHADERFORMAT_DXBC, debug, nullptr);   // the last for own_programs.h alone
    if (card->device_ && !(SDL_GetGPUShaderFormats(card->device_) & kShaderFormats)) {   // a Direct3D 12 too old for ours
        SDL_DestroyGPUDevice(card->device_);
        card->device_ = SDL_CreateGPUDevice(kShaderFormats, debug, nullptr);
    }
    if (!card->device_)
        card->fail("no graphics device");
    else if (card->start())
        return card;
    if (failure)
        *failure = {!card->device_, card->problem_};
    return nullptr;
}

SDL_GPUShader* GraphicsCard::make_shader(const char* name, bool vertex, uint32_t samplers) {
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device_);
    const bool metal = formats & SDL_GPU_SHADERFORMAT_MSL, direct3d = formats & SDL_GPU_SHADERFORMAT_DXIL;
    const BuiltShader* const end = kBuiltShaders + kBuiltShaderCount;
    const BuiltShader* const b = std::find_if(kBuiltShaders, end, [&](const BuiltShader& s) { return std::strcmp(s.name, name) == 0; });
    SDL_GPUShader* made = nullptr;
    if (b == end) {
        SDL_SetError("it is not among the built ones");
    } else {
        const ShaderBytes& form = metal ? b->msl : direct3d ? b->dxil : b->spirv;
        SDL_GPUShaderCreateInfo s = {};
        s.format = metal ? SDL_GPU_SHADERFORMAT_MSL : direct3d ? SDL_GPU_SHADERFORMAT_DXIL : SDL_GPU_SHADERFORMAT_SPIRV;
        s.code = form.data;
        s.code_size = form.size;
        s.entrypoint = name;
        s.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
        s.num_uniform_buffers = vertex ? 1 : 3;
        s.num_samplers = samplers;
        made = SDL_CreateGPUShader(device_, &s);
    }
    if (!made)
        fail((std::string("the shader ") + name + " could not be made").c_str());
    return made;
}

bool GraphicsCard::start() {
    // SDL promises one of the two; 24 bits is what the console has.
    for (const SDL_GPUTextureFormat f : {SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT, SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT})
        if (depth_format_ == SDL_GPU_TEXTUREFORMAT_INVALID &&
            SDL_GPUTextureSupportsFormat(device_, f, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET))
            depth_format_ = f;
    if (depth_format_ == SDL_GPU_TEXTUREFORMAT_INVALID)
        return fail("no depth format with a stencil");
    for (size_t i = 0; i < std::size(programs_); ++i)
        if (const char* const entry = facts_of(Program(i)).entry; entry && !(programs_[i] = make_shader(entry, true, 0)))
            return false;
    if (!(color_ = make_shader("mixed_color", false, 3)) || !(color_by_distance_ = make_shader("mixed_color_by_distance", false, 3)))
        return false;
    for (const Way& each : ways_at_start())
        if (!pipeline(each))
            return false;
    const uint8_t nothing[4] = {};
    unread_ = make_texture(1, 1, nothing);
    return unread_ >= 0;
}

GraphicsCard::~GraphicsCard() {
    if (!device_)
        return;
    if (own_)
        own_->end();
    finish();
    for (SDL_GPUGraphicsPipeline* const p : own_ ? own_->all() : std::vector<SDL_GPUGraphicsPipeline*>())
        SDL_ReleaseGPUGraphicsPipeline(device_, p);
    for (SDL_GPUGraphicsPipeline* const p : pipelines_)
        SDL_ReleaseGPUGraphicsPipeline(device_, p);
    for (const LookKept& l : looks_)
        SDL_ReleaseGPUSampler(device_, l.sampler);
    for (SDL_GPUShader* const s : programs_)
        SDL_ReleaseGPUShader(device_, s);
    for (SDL_GPUShader* const s : {color_, color_by_distance_})
        SDL_ReleaseGPUShader(device_, s);
    for (const PictureParts& p : pictures_) {
        SDL_ReleaseGPUTexture(device_, p.color);
        SDL_ReleaseGPUTexture(device_, p.depth);
    }
    for (SDL_GPUTexture* const t : textures_)
        SDL_ReleaseGPUTexture(device_, t);
    SDL_ReleaseGPUBuffer(device_, vertices_);
    SDL_ReleaseGPUTransferBuffer(device_, vertices_up_);
    if (window_)
        SDL_ReleaseWindowFromGPUDevice(device_, window_);
    SDL_DestroyGPUDevice(device_);
}

bool GraphicsCard::fail(const char* what) {
    problem_ = std::string(what) + ": " + SDL_GetError();
    return false;
}

const char* GraphicsCard::api() const { return SDL_GetGPUDeviceDriver(device_); }

// SDL sees that work is done only as more is submitted, and by its fence. So a fence is let go after that, not at once: SDL would give it to
// the new work, take the old for unfinished from then on, and never get its buffers back (3.4.12, Metal).
// SDL's own wait for a fence keeps a processor core busy on Metal (3.4.12), so ours comes first. SDL is asked after it all the same.
void GraphicsCard::rest_until_done(const Work& work) {
    constexpr uint64_t kRest = 500'000, kLongest = 1'000'000'000;   // in ns
    for (const uint64_t since = SDL_GetTicksNS(); !SDL_QueryGPUFence(device_, work.fence) && SDL_GetTicksNS() - since < kLongest;)
        SDL_DelayNS(kRest);
}

// SDL has two pictures on their way to a window at most, and waits for the older one when it is asked for a third.
uint64_t GraphicsCard::time_work(uint64_t longest) {
    constexpr uint64_t kRest = 250'000;   // in ns
    if (!submit() || !begun_ || at_work_.empty())
        return 0;
    for (;;) {
        const bool done = SDL_QueryGPUFence(device_, at_work_.back().fence);
        const uint64_t took = SDL_GetTicksNS() - begun_;
        if (done || took >= longest)
            return took;
        SDL_DelayNS(kRest);
    }
}

void GraphicsCard::rest_until_window_is_free() {
    size_t shown = 0;
    for (size_t i = at_work_.size(); i-- > 0;)
        if (at_work_[i].is_shown && ++shown == 2)
            return rest_until_done(at_work_[i]);
}

bool GraphicsCard::submit(bool is_shown) {
    if (!commands_)
        return true;
    stop_drawing();
    size_t done = 0;
    for (; at_work_.size() - done >= kMostAtWork; ++done) {
        rest_until_done(at_work_[done]);
        if (!SDL_WaitForGPUFences(device_, true, &at_work_[done].fence, 1))
            fail("the graphics card did not finish its work");
    }
    if (uploading_)
        SDL_EndGPUCopyPass(std::exchange(uploading_, nullptr));
    if (uploads_ && !SDL_SubmitGPUCommandBuffer(std::exchange(uploads_, nullptr)))
        fail("the graphics card did not take its work");
    SDL_GPUFence* const fence = SDL_SubmitGPUCommandBufferAndAcquireFence(std::exchange(commands_, nullptr));
    for (; done; --done) {
        SDL_ReleaseGPUFence(device_, at_work_.front().fence);
        at_work_.pop_front();
    }
    if (!fence)
        return fail("the graphics card did not take its work");
    at_work_.push_back({fence, SDL_GetTicksNS(), is_shown});
    if (!begun_)
        begun_ = at_work_.back().since;
    return true;
}

bool GraphicsCard::finish() {
    const bool taken = submit(), idle = SDL_WaitForGPUIdle(device_);
    begun_ = 0;
    for (; !at_work_.empty(); at_work_.pop_front())
        SDL_ReleaseGPUFence(device_, at_work_.front().fence);
    return taken && (idle || fail("the graphics card did not finish its work"));
}

// Asked for once at the start of each piece of work, so what waits is whole here and can go.
SDL_GPUCommandBuffer* GraphicsCard::commands() {
    if (waiting_ >= kMostWaiting || vertex_bytes_ >= kMostVertexBytes)
        submit();
    if (!commands_) {
        commands_ = SDL_AcquireGPUCommandBuffer(device_);
        waiting_ = vertex_bytes_ = 0;
        if (!commands_)
            fail("no command buffer");
    }
    ++waiting_;
    return commands_;
}

// What is sent up lies where no draw that waits reads, so it can all go before them, and the draws needn't stop for it.
SDL_GPUCopyPass* GraphicsCard::uploading() {
    if (!uploads_)
        uploads_ = SDL_AcquireGPUCommandBuffer(device_);
    if (uploads_ && !uploading_)
        uploading_ = SDL_BeginGPUCopyPass(uploads_);
    if (!uploading_)
        fail("nothing could be sent to the graphics card");
    return uploading_;
}

void GraphicsCard::stop_drawing() {
    if (drawing_)
        SDL_EndGPURenderPass(std::exchange(drawing_, nullptr));
    drawn_in_ = -1;
}

// Beginning to draw costs the card far more than a draw does, so draws in the same picture go on in the same pass.
SDL_GPURenderPass* GraphicsCard::draw_in(Picture picture, const Clear& first) {
    if (drawing_ && drawn_in_ == picture && !first.color && !first.depth)
        return drawing_;
    stop_drawing();
    const PictureParts& p = pictures_.at(size_t(picture));
    SDL_GPUColorTargetInfo color = {};
    color.texture = p.color;
    color.clear_color = {first.rgba[0], first.rgba[1], first.rgba[2], first.rgba[3]};
    color.load_op = first.color ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo depth = {};
    depth.texture = p.depth;
    depth.clear_depth = first.to_depth;
    depth.load_op = depth.stencil_load_op = first.depth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    depth.store_op = depth.stencil_store_op = SDL_GPU_STOREOP_STORE;
    drawing_ = SDL_BeginGPURenderPass(commands_, &color, 1, p.depth ? &depth : nullptr);
    if (drawing_)
        drawn_in_ = picture;
    return drawing_;
}

SDL_GPUTexture* GraphicsCard::make(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int width, int height, int sizes) {
    SDL_GPUTextureCreateInfo t = {};
    t.type = SDL_GPU_TEXTURETYPE_2D;
    t.format = format;
    t.usage = usage;
    t.width = uint32_t(std::max(width, 0));
    t.height = uint32_t(std::max(height, 0));
    t.layer_count_or_depth = 1;
    t.num_levels = uint32_t(sizes);
    return SDL_CreateGPUTexture(device_, &t);
}

bool GraphicsCard::make_parts(int width, int height, bool with_depth, PictureParts* out) {
    PictureParts p = {make(kColorFormat, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height), nullptr, width, height};
    if (p.color && with_depth)
        p.depth = make(depth_format_, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, width, height);
    if (!p.color || (with_depth && !p.depth)) {
        fail("no room for a picture");
        SDL_ReleaseGPUTexture(device_, p.color);
        return false;
    }
    *out = p;
    return true;
}

bool GraphicsCard::blacken(Picture picture) {   // a new one holds whatever was in its memory
    Clear all;
    all.color = all.depth = true;
    return clear(picture, all);
}

GraphicsCard::Picture GraphicsCard::make_picture(int width, int height) {
    PictureParts p;
    return make_parts(width, height, true, &p) ? keep(p) : -1;
}

GraphicsCard::Picture GraphicsCard::make_copy(int width, int height) {
    PictureParts p;
    return make_parts(width, height, false, &p) ? keep(p) : -1;
}

GraphicsCard::Picture GraphicsCard::keep(const PictureParts& parts) {
    pictures_.push_back(parts);
    const Picture made = int(pictures_.size()) - 1;
    return blacken(made) ? made : -1;
}

bool GraphicsCard::resize_picture(Picture picture, int width, int height) {
    PictureParts p;
    if (!make_parts(width, height, pictures_.at(size_t(picture)).depth != nullptr, &p))
        return false;
    stop_drawing();
    const PictureParts before = std::exchange(pictures_.at(size_t(picture)), p);
    const bool done = blacken(picture);
    if (done) {
        stop_drawing();
        stretch(before, {0, 0, before.width, before.height}, p, {0, 0, width, height});
    }
    SDL_ReleaseGPUTexture(device_, before.color);   // the card lets go of them once it is done with them
    SDL_ReleaseGPUTexture(device_, before.depth);
    return done;
}

GraphicsCard::Texture GraphicsCard::make_texture(int width, int height, const uint8_t* rgba, int sizes) {
    SDL_GPUCopyPass* const pass = commands() ? uploading() : nullptr;
    if (!pass)
        return -1;
    uint32_t bytes = 0;
    for (int i = 0; i < sizes; ++i)
        bytes += uint32_t(width >> i) * uint32_t(height >> i) * 4;
    const SDL_GPUTransferBufferCreateInfo b = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
    SDL_GPUTexture* const texture = make(kColorFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height, sizes);
    SDL_GPUTransferBuffer* const up = texture ? SDL_CreateGPUTransferBuffer(device_, &b) : nullptr;
    void* const at = up ? SDL_MapGPUTransferBuffer(device_, up, false) : nullptr;
    if (!at) {
        fail("no room for a texture");
        SDL_ReleaseGPUTexture(device_, texture);
        SDL_ReleaseGPUTransferBuffer(device_, up);
        return -1;
    }
    std::memcpy(at, rgba, bytes);
    SDL_UnmapGPUTransferBuffer(device_, up);
    for (uint32_t i = 0, start = 0; i < uint32_t(sizes); ++i) {
        const uint32_t w = uint32_t(width) >> i, h = uint32_t(height) >> i;
        const SDL_GPUTextureTransferInfo from = {up, start, w, h};
        const SDL_GPUTextureRegion to = {texture, i, 0, 0, 0, 0, w, h, 1};
        SDL_UploadToGPUTexture(pass, &from, &to, false);
        start += w * h * 4;
    }
    SDL_ReleaseGPUTransferBuffer(device_, up);   // kept by SDL until the copy is done
    const auto free = std::find(textures_.begin(), textures_.end(), nullptr);
    if (free != textures_.end()) {
        *free = texture;
        return int(free - textures_.begin());
    }
    textures_.push_back(texture);
    return int(textures_.size()) - 1;
}

void GraphicsCard::forget_picture(Picture picture) {
    stop_drawing();
    PictureParts& its = pictures_.at(size_t(picture));
    SDL_ReleaseGPUTexture(device_, std::exchange(its.color, nullptr));
    SDL_ReleaseGPUTexture(device_, std::exchange(its.depth, nullptr));
}

void GraphicsCard::forget_texture(Texture texture) {
    SDL_ReleaseGPUTexture(device_, std::exchange(textures_.at(size_t(texture)), nullptr));
}

Rect fitted(int width, int height, int into_width, int into_height) {
    const bool wide = int64_t(into_width) * height > int64_t(into_height) * width;   // room left at the sides
    const int w = wide ? int(int64_t(into_height) * width / height) : into_width;
    const int h = wide ? into_height : int(int64_t(into_width) * height / width);
    return {(into_width - w) / 2, (into_height - h) / 2, w, h};
}

bool GraphicsCard::clear(Picture picture, const Clear& what) {
    if (!commands())
        return false;
    return draw_in(picture, what) || fail("a picture could not be cleared");
}

bool PixelRules::operator==(const PixelRules& other) const {
    const auto blend_fields = [](const SDL_GPUColorTargetBlendState& b) {
        return std::tie(b.src_color_blendfactor, b.dst_color_blendfactor, b.color_blend_op, b.src_alpha_blendfactor, b.dst_alpha_blendfactor, b.alpha_blend_op,
                        b.color_write_mask, b.enable_blend, b.enable_color_write_mask);
    };
    const auto stencil_fields = [](const SDL_GPUStencilOpState& s) { return std::tie(s.fail_op, s.pass_op, s.depth_fail_op, s.compare_op); };
    const auto depth_fields = [](const SDL_GPUDepthStencilState& d) {
        return std::tie(d.compare_op, d.compare_mask, d.write_mask, d.enable_depth_test, d.enable_depth_write, d.enable_stencil_test);
    };
    return cull == other.cull && blend_fields(blend) == blend_fields(other.blend) && depth_fields(depth_stencil) == depth_fields(other.depth_stencil) &&
           stencil_fields(depth_stencil.front_stencil_state) == stencil_fields(other.depth_stencil.front_stencil_state) &&
           stencil_fields(depth_stencil.back_stencil_state) == stencil_fields(other.depth_stencil.back_stencil_state);
}

SDL_GPUGraphicsPipeline* GraphicsCard::pipeline(const Way& way) {
    for (size_t i = 0; i < ways_.size(); ++i)
        if (ways_[i].program == way.program && ways_[i].by_distance == way.by_distance && ways_[i].rules == way.rules)
            return pipelines_[i];
    SDL_GPUGraphicsPipeline* const pipe = make_pipeline(device_, way, {programs_[size_t(way.program)], way.by_distance ? color_by_distance_ : color_, kColorFormat, depth_format_});
    if (!pipe) {
        fail("a way of drawing could not be made");
        return nullptr;
    }
    if (on_late_way && !is_ready(ways_, way))
        on_late_way(way);
    ways_.push_back(way);
    pipelines_.push_back(pipe);
    return pipe;
}

void GraphicsCard::draw_with_own_programs(bool on) {
    uses_own_ = on;
    if (!on || own_)
        return;
    std::string why_not;
    std::unique_ptr<ProgramMaker> maker = program_maker(device_, programs_, kColorFormat, depth_format_, &why_not);
    const bool is_there = maker != nullptr;
    own_ = std::make_unique<OwnPrograms>(std::move(maker));
    own_->on_failure = [this](const std::string& why) {
        if (on_no_own_program)
            on_no_own_program(why);
    };
    if (!is_there)
        own_->on_failure(why_not);
}

SDL_GPUSampler* GraphicsCard::sampler(const Look& look) {
    for (const LookKept& l : looks_)
        if (l.look == look)
            return l.sampler;
    SDL_GPUSamplerCreateInfo s = {};
    s.mag_filter = look.up;
    s.min_filter = look.down;
    s.address_mode_u = look.across;
    s.address_mode_v = look.along;
    s.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    s.mipmap_mode = look.between_sizes ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    s.min_lod = look.first_size;
    s.max_lod = look.last_size;
    SDL_GPUSampler* const made = SDL_CreateGPUSampler(device_, &s);
    if (made)
        looks_.push_back({look, made});
    else
        fail("no sampler");
    return made;
}

// The vertices sent ahead of the draw that uses them, behind those of the draws before. Only when the buffers are full does SDL give its next
// ones, whole new ones while the card is still to read the others: asked for each draw, they were 20 times what the vertices need.
bool GraphicsCard::upload(const std::vector<ShaderVertex>& vertices, uint32_t* start) {
    SDL_GPUCopyPass* const pass = uploading();
    if (!pass)
        return false;
    const uint32_t bytes = uint32_t(vertices.size() * sizeof(ShaderVertex));
    if (bytes > vertices_size_) {
        SDL_ReleaseGPUBuffer(device_, vertices_);
        SDL_ReleaseGPUTransferBuffer(device_, vertices_up_);
        vertices_size_ = std::max<uint32_t>(bytes, 4u << 20);
        vertices_used_ = 0;
        const SDL_GPUBufferCreateInfo b = {SDL_GPU_BUFFERUSAGE_VERTEX, vertices_size_, 0};
        const SDL_GPUTransferBufferCreateInfo u = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, vertices_size_, 0};
        vertices_ = SDL_CreateGPUBuffer(device_, &b);
        vertices_up_ = SDL_CreateGPUTransferBuffer(device_, &u);
    }
    if (bytes > vertices_size_ - vertices_used_)
        vertices_used_ = 0;
    const bool next = vertices_used_ == 0;
    void* const at = vertices_ && vertices_up_ ? SDL_MapGPUTransferBuffer(device_, vertices_up_, next) : nullptr;
    if (!at) {
        vertices_size_ = 0;
        return fail("no room for the vertices");
    }
    std::memcpy(static_cast<uint8_t*>(at) + vertices_used_, vertices.data(), bytes);
    SDL_UnmapGPUTransferBuffer(device_, vertices_up_);
    const SDL_GPUTransferBufferLocation from = {vertices_up_, vertices_used_};
    const SDL_GPUBufferRegion to = {vertices_, vertices_used_, bytes};
    SDL_UploadToGPUBuffer(pass, &from, &to, next);
    *start = vertices_used_;
    vertices_used_ += bytes;
    vertex_bytes_ += bytes;
    return true;
}

bool GraphicsCard::draw(Picture in, const ShaderDraw& what, const Source (&sources)[3]) {
    if (what.vertices.empty() || what.viewport.w <= 0 || what.viewport.h <= 0)
        return true;
    const PictureParts& p = pictures_.at(size_t(in));
    SDL_GPUTextureSamplerBinding textures[3];
    for (int i = 0; i < 3; ++i) {
        const Source& s = sources[i];
        textures[i].texture = s.picture >= 0 ? pictures_.at(size_t(s.picture)).color : textures_.at(size_t(s.texture >= 0 ? s.texture : unread_));
        textures[i].sampler = sampler(what.looks[i]);
        if (!textures[i].sampler)
            return false;
        if (!textures[i].texture || s.picture == in) {
            SDL_SetError("a texture that was let go, or the picture drawn in");
            return fail("nothing could be drawn");
        }
    }
    const Way way = {what.program, what.by_distance, what.rules};
    SDL_GPUGraphicsPipeline* pipe = uses_own_ ? own_->find(way, kind_of(what)) : nullptr;
    if (!pipe)
        pipe = pipeline(way);
    uint32_t start = 0;
    if (!pipe || !commands() || !upload(what.vertices, &start))
        return false;
    SDL_GPURenderPass* const pass = draw_in(in, {});
    if (!pass)
        return fail("nothing could be drawn");
    const SDL_GPUBufferBinding buffer = {vertices_, start};
    const SDL_Rect whole = {0, 0, p.width, p.height};
    SDL_BindGPUGraphicsPipeline(pass, pipe);
    SDL_BindGPUVertexBuffers(pass, 0, &buffer, 1);
    SDL_BindGPUFragmentSamplers(pass, 0, textures, 3);
    SDL_SetGPUViewport(pass, &what.viewport);
    SDL_SetGPUScissor(pass, &whole);
    SDL_SetGPUBlendConstants(pass, {what.blend_color[0], what.blend_color[1], what.blend_color[2], what.blend_color[3]});
    SDL_PushGPUVertexUniformData(commands_, 0, &what.vertex, sizeof what.vertex);
    SDL_PushGPUFragmentUniformData(commands_, 0, &what.pixel, sizeof what.pixel);
    SDL_PushGPUFragmentUniformData(commands_, 1, &what.light_tables, sizeof what.light_tables);
    SDL_PushGPUFragmentUniformData(commands_, 2, &what.lights, sizeof what.lights);
    SDL_DrawGPUPrimitives(pass, uint32_t(what.vertices.size()), 1, 0, 0);
    return true;
}

void GraphicsCard::stretch(const PictureParts& a, const Rect& source, const PictureParts& b, const Rect& target) {
    SDL_GPUBlitInfo blit = {};
    blit.source = {a.color, 0, 0, uint32_t(source.x), uint32_t(source.y), uint32_t(source.width), uint32_t(source.height)};
    blit.destination = {b.color, 0, 0, uint32_t(target.x), uint32_t(target.y), uint32_t(target.width), uint32_t(target.height)};
    blit.load_op = SDL_GPU_LOADOP_LOAD;
    blit.filter = SDL_GPU_FILTER_LINEAR;
    SDL_BlitGPUTexture(commands_, &blit);
}

bool GraphicsCard::copy(Picture from, const Rect& source, Picture to, const Rect& target) {
    const PictureParts &a = pictures_.at(size_t(from)), &b = pictures_.at(size_t(to));
    if (from == to || !inside(source, a.width, a.height) || !inside(target, b.width, b.height)) {
        SDL_SetError("the same picture, or a piece outside it");
        return fail("a picture could not be copied");
    }
    if (!commands())
        return false;
    stop_drawing();
    stretch(a, source, b, target);
    return true;
}

bool GraphicsCard::read(Picture picture, Image* out) {
    const PictureParts& p = pictures_.at(size_t(picture));
    if (!commands())
        return false;
    stop_drawing();
    const uint32_t bytes = uint32_t(p.width) * uint32_t(p.height) * 4;
    const SDL_GPUTransferBufferCreateInfo b = {SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, bytes, 0};
    SDL_GPUTransferBuffer* const down = SDL_CreateGPUTransferBuffer(device_, &b);
    if (!down)
        return fail("no room to read a picture");
    SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands_);
    const SDL_GPUTextureRegion from = {p.color, 0, 0, 0, 0, 0, uint32_t(p.width), uint32_t(p.height), 1};
    const SDL_GPUTextureTransferInfo to = {down, 0, uint32_t(p.width), uint32_t(p.height)};
    SDL_DownloadFromGPUTexture(pass, &from, &to);
    SDL_EndGPUCopyPass(pass);
    const void* const at = finish() ? SDL_MapGPUTransferBuffer(device_, down, false) : nullptr;
    if (at) {
        out->width = p.width;
        out->height = p.height;
        out->rgba.assign(static_cast<const uint8_t*>(at), static_cast<const uint8_t*>(at) + bytes);
        SDL_UnmapGPUTransferBuffer(device_, down);
    } else {
        fail("a picture could not be read");
    }
    SDL_ReleaseGPUTransferBuffer(device_, down);
    return at != nullptr;
}

bool GraphicsCard::show_in(SDL_Window* window, bool vsync) {
    if (!SDL_ClaimWindowForGPUDevice(device_, window))
        return fail("the window can't show the graphics card's pictures");
    window_ = window;
    if (vsync)
        return true;   // SDL starts with it
    const SDL_GPUPresentMode at_once = SDL_WindowSupportsGPUPresentMode(device_, window, SDL_GPU_PRESENTMODE_MAILBOX)     ? SDL_GPU_PRESENTMODE_MAILBOX
                                       : SDL_WindowSupportsGPUPresentMode(device_, window, SDL_GPU_PRESENTMODE_IMMEDIATE) ? SDL_GPU_PRESENTMODE_IMMEDIATE
                                                                                                                          : SDL_GPU_PRESENTMODE_VSYNC;
    return SDL_SetGPUSwapchainParameters(device_, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, at_once) || fail("the window's refresh could not be set");
}

bool GraphicsCard::show(Picture picture) {
    if (!window_ || !commands())
        return false;
    stop_drawing();
    SDL_GPUTexture* shown = nullptr;
    uint32_t width = 0, height = 0;
    rest_until_window_is_free();
    const bool there = SDL_WaitAndAcquireGPUSwapchainTexture(commands_, window_, &shown, &width, &height);
    if (!there)
        fail("the window has no picture");
    if (shown) {
        const PictureParts& p = pictures_.at(size_t(picture));
        const Rect to = fitted(p.width, p.height, int(width), int(height));
        SDL_GPUBlitInfo blit = {};
        blit.source = {p.color, 0, 0, 0, 0, uint32_t(p.width), uint32_t(p.height)};
        blit.destination = {shown, 0, 0, uint32_t(to.x), uint32_t(to.y), uint32_t(to.width), uint32_t(to.height)};
        blit.load_op = SDL_GPU_LOADOP_CLEAR;
        blit.clear_color = {0, 0, 0, 1};
        blit.filter = SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(commands_, &blit);
    }
    const bool given = submit(shown != nullptr);
    begun_ = 0;
    return given && shown != nullptr;
}

}  // namespace msr::gfx

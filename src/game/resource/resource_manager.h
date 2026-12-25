// What the game loads, loaded once and shared: textures, models, sounds and the rest, by name. docs/resources.md.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <thread>
#include <unordered_map>
#include <vector>

#include "game/base/string_id.h"
#include "game/file/devices.h"

namespace msr::resource {

// The numbers the game gives its kinds. The name's extension decides over what the caller asks for (0x16C508).
enum Kind : uint8_t {
    kPlain = 0x02,        // what a resource is until it is told (0x18FFFC)
    kShader = 0x09,
    kAnimation = 0x0A,    // .bcskla
    kSound = 0x0B,        // .bcwav, .ogg
    kAsAsked = 0x0C,      // the one kind that stays, whatever the extension
    kTexture = 0x14,      // .bctex
    kParticles = 0x1A,    // .bcptl
    kModel = 0x1E,        // .bcmdl
    kModelShader = 0x38,  // a shader that a model's material names
    kLights = 0x3B,       // .bclgt, as 0x001B749C asks for it
    kLookupTexture = 0x43,   // _lookup.bctex
};
uint8_t kind_of(const StringId& name, uint8_t asked);        // the start of 0x16C508

// Who makes the object: the renderer sets a maker for its own, sounds have none and get the plain one.
enum class Group : uint32_t { Plain = 0, Graphics = 1 };

class ResourceManager;

// A loaded file and how many use it. Vtable 0x6E68C8.
class Resource {
 public:
    Resource(file::FilePtr file, const StringId& name) : name_(name.hash()), file_(std::move(file)) {}   // 0x18FFE0
    virtual ~Resource() = default;                                             // 0x51C4B4: what it holds isn't given back
    Resource(const Resource&) = delete;
    Resource& operator=(const Resource&) = delete;

    // On every load, the first included. The answer is ignored.
    virtual bool prepare(const StringId& name);                                // +0x18, 0x51C3D4: one use more
    void add_use() { ++uses_; }                                                // +0x08, 0x538410: without a load
    void drop_use() { --uses_; }                                               // +0x0C, 0x538400: and nothing more, also at 0
    // When someone gives it back.
    virtual bool release();                                                    // +0x1C, 0x51C2F8: one use less; at 0, gives back what it holds

    // Loads one that this one holds until nobody uses this one any more.
    Resource* hold(const StringId& name, Group group, uint8_t kind);           // 0x51C1CC

    ResourceManager& manager() const { return *manager_; }
    uint32_t name() const { return name_; }   // only the hash is kept
    int uses() const { return uses_; }
    uint8_t kind() const { return kind_; }
    file::Bytes bytes() const { return file_->bytes(); }
    struct Held {
        Resource* resource;
        int uses;
    };
    const std::vector<Held>& held() const { return held_; }

 private:
    friend class ResourceManager;
    ResourceManager* manager_ = nullptr;      // the original asks for the one manager
    int uses_ = 0;                            // +0x04
    uint32_t name_;                           // +0x08
    file::FilePtr file_;                      // +0x0C
    uint8_t kind_ = kPlain;                   // +0x10
    // +0x14 not kept, 4 bytes: how many times it was told to hold one
    std::vector<Held> held_;                  // +0x18, a chain in the order they were first held
};

// The one at 0x76F2D8. Counts are the game's own: whoever loads gives back once for each load. It takes no lock, as in the
// original; debug builds check that one thread uses it.
class ResourceManager {
 public:
    // Makes the object around an open file, or answers null. It owns the file either way.
    using Maker = Resource* (*)(file::FilePtr file, const StringId& name, uint8_t kind);

    explicit ResourceManager(const file::Registry* devices) : devices_(devices) {}   // 0x18FDA0

    // The resource of that name, or null. A texture that isn't found is tried again in each folder, the last pushed first;
    // `folders` are pushed for this one load.
    Resource* load(const StringId& name, Group group, uint8_t kind, std::span<const StringId> folders = {});   // 0x1B17B8
    // One use less of the one with that name; at 0 it is destroyed. Answers the uses left. Null is let pass.
    int give_back(Resource* resource);                                         // 0x18FA6C

    void push_folder(const StringId& folder) { folders_.push_back(folder); }   // 0x16C8BC
    void pop_folder() { if (!folders_.empty()) folders_.pop_back(); }          // 0x16C864
    void set_maker(Group group, Maker maker) { makers_[size_t(group)] = maker; }   // +0x74; 0x13E978 for graphics
    // Forgets every name and folder. Nothing is destroyed: boot does this once, before anything is loaded.
    void forget();                                                             // 0x112ED4

    const Resource* find(uint32_t name) const;
    size_t count() const { return table_.size(); }
    const std::vector<StringId>& folders() const { return folders_; }
    int refused() const { return refused_; }   // FIX (A): loads turned down for want of the renderer's maker

 private:
    Resource* load_exactly(const StringId& name, Group group, uint8_t kind);   // 0x16C508
    void check_thread();

    const file::Registry* devices_;
    std::unordered_map<uint32_t, Resource*> table_;   // +0x04, by the name's hash alone
    std::vector<StringId> folders_;                   // +0x34, the last pushed at the end
    std::array<Maker, 2> makers_{};                   // +0x74
    int refused_ = 0;
    std::thread::id thread_;
};

// As boot leaves it (0x10977C): with the folder "maps/textures/".
std::unique_ptr<ResourceManager> start_resources(const file::Registry* devices);

}  // namespace msr::resource

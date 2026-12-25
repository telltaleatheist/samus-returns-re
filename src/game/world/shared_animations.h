// Animations of one actor that another's file brings: how Samus moves in a Metroid's grip is loaded with that Metroid.
// docs/actor-files.md, "Animations".
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/pair_list.h"
#include "game/base/string_id.h"

namespace msr::resource { class ResourceManager; }

namespace msr::game {

struct KeptAnimation;

// The one at *0x0076F288. The resources are what the original asks for at *0x0076F2D8.
class SharedAnimations {
 public:
    static constexpr uint32_t k3dsSize = 0x34;

    // An action's animation: whose, of which set, and for when.
    struct Key {
        static constexpr uint32_t k3dsSize = 0x18;
        StringId action;                       // +0x00
        StringId group{"Default"};             // +0x04, always that (the name at 0x00708168)
        StringId set;                          // +0x08
        StringId actor;                        // +0x0C
        // +0x10 not kept, 4 bytes: in an entry the file, which isn't compared
        StringId when;                         // +0x14
        friend bool operator==(const Key&, const Key&) = default;
    };
    struct Entry {
        static constexpr uint32_t k3dsSize = 0x1C;
        Key key;                               // +0x00
        StringId file;                         // +0x10
        KeptAnimation* animation = nullptr;    // +0x18, null until the file is loaded
    };

    explicit SharedAnimations(resource::ResourceManager& resources);   // @ 0x00216B6C
    ~SharedAnimations();
    SharedAnimations(const SharedAnimations&) = delete;
    SharedAnimations& operator=(const SharedAnimations&) = delete;

    // Remembers which file an action has there. One that is there already stays as it is. @ 0x0020F20C
    void want(const Key& key, const StringId& file);
    // The animation, loaded now if it wasn't. @ 0x0021AEE4
    KeptAnimation* find(const Key& key);
    void forget(const Key& key);               // @ 0x0034EC50
    // One use more of a file, loaded if it isn't there. @ 0x0021DB78
    void load(const StringId& file);
    // One use less. When none but its own is left it goes. @ 0x0034EF24
    void give_back(const StringId& file);

    resource::ResourceManager& resources() const { return *resources_; }
    const std::vector<Entry>& entries() const { return entries_; }
    const PairList<StringId, KeptAnimation*>& loaded() const { return loaded_; }

 private:
    std::vector<Entry>::iterator at(const Key& key);

    std::vector<Entry> entries_;                      // +0x00
    PairList<StringId, KeptAnimation*> loaded_;       // +0x18, by their files
    resource::ResourceManager* resources_;            // ours alone: the original asks for them where they are used
};

// Null before it is made; then the actions only name their animations.
extern SharedAnimations* g_shared_animations;         // @ 0x0076F288

}  // namespace msr::game

#include "game/world/shared_animations.h"

#include <algorithm>

#include "game/graphics/animation.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

SharedAnimations* g_shared_animations = nullptr;

SharedAnimations::SharedAnimations(resource::ResourceManager& resources) : resources_(&resources) { g_shared_animations = this; }

SharedAnimations::~SharedAnimations() {
    for (uint32_t i = 0; i < loaded_.size(); ++i) delete loaded_.value(i);
    g_shared_animations = nullptr;
}

std::vector<SharedAnimations::Entry>::iterator SharedAnimations::at(const Key& key) {
    return std::find_if(entries_.begin(), entries_.end(), [&key](const Entry& entry) { return entry.key == key; });
}

// The original then looks whether the file is loaded, and does nothing with the answer: an entry made after its file gets no animation.
void SharedAnimations::want(const Key& key, const StringId& file) {
    if (at(key) == entries_.end()) entries_.push_back({key, file});
}

KeptAnimation* SharedAnimations::find(const Key& key) {
    const auto entry = at(key);
    if (entry == entries_.end()) return nullptr;
    if (!entry->animation) load(StringId(entry->file));
    return entry->animation;
}

void SharedAnimations::forget(const Key& key) {
    const auto entry = at(key);
    if (entry != entries_.end()) entries_.erase(entry);
}

// FIX (A): of a file without a name nothing is counted, here and below. The original goes on with a resource at null.
void SharedAnimations::load(const StringId& file) {
    uint32_t index = loaded_.find(file);
    if (index == loaded_.size()) {
        auto made = KeptAnimation::load(*resources_, file);
        if (!made) return;
        KeptAnimation* const kept = loaded_.append(file, made.release());
        for (Entry& entry : entries_)
            if (entry.file == file) entry.animation = kept;
    }
    if (resource::Resource* const resource = loaded_.value(index)->m_resource) resource->add_use();
}

void SharedAnimations::give_back(const StringId& file) {
    const uint32_t index = loaded_.find(file);
    if (index == loaded_.size()) return;
    KeptAnimation* const kept = loaded_.value(index);
    if (!kept->m_resource) return;
    kept->m_resource->drop_use();
    if (kept->m_resource->uses() >= 3) return;   // two are the animation's own
    for (Entry& entry : entries_)
        if (entry.file == file) entry.animation = nullptr;
    loaded_.remove_at(index);
    delete kept;
}

}  // namespace msr::game

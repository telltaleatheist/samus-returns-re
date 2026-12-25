#include "game/world/actor_classes.h"

#include <memory>

#include "game/lua/script_garbage.h"
#include "game/world/collision_component.h"

namespace msr::game {

ActorClasses* g_actor_classes = nullptr;

ActorClasses::ActorClasses(const file::Registry& devices) : devices_(devices) {
    CCollisionComponent::s_files = &devices;
    g_actor_classes = this;
}

ActorClasses::~ActorClasses() {
    CCollisionComponent::s_files = nullptr;
    g_actor_classes = nullptr;
    for (auto* node = classes_.first(); node; node = node->next) delete node->value;
}

CCharClass* ActorClasses::find(const StringId& name) const {
    const auto* const node = classes_.find(name);
    return node ? node->value : nullptr;
}

CCharClass* ActorClasses::use(const StringId& name, const char* path) {
    CCharClass* found = find(name);
    if (!found) found = load(name, path);
    if (found) ++found->users;
    return found;
}

void ActorClasses::let_go(CCharClass& of) {
    if (--of.users > 0) return;
    classes_.remove(of.name);
    for (const StringId& needed : of.needs) let_go(needed);   // of its end, 0x0024932C
    delete &of;
}

void ActorClasses::let_go(const StringId& name) {
    if (CCharClass* const of = find(name)) let_go(*of);
}

CCharClass* ActorClasses::load(const StringId& name, const char* path) {
    file::FilePtr file;
    if (!devices_.open_file(path && *path ? path : path_of(name.c_str()), &file)) return nullptr;
    auto made = std::make_unique<CCharClass>();
    made->set_defaults();
    if (!made->read(file->bytes())) return nullptr;
    made->name = name;
    for (const StringId& needed : made->needs) use(needed);
    if (lua::g_state) collect_script_garbage();
    CCharClass* const kept = made.release();
    classes_.add(name, kept);
    return kept;
}

std::string ActorClasses::path_of(const char* name) const {
    const auto in = [name](const char* folder) { return std::string("actors/") + folder + "/" + name + "/charclasses/" + name + ".bmsad"; };
    for (const char* folder : {"weapons", "characters", "props", "logic", "items", "spawnpoints", "events"}) {
        file::Info info;
        if (devices_.info(in(folder), &info) && info.exists) return in(folder);
    }
    return in("swarms");
}

}  // namespace msr::game

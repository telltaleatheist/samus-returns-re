#include "game/tunables/tunable.h"

#include <string>

namespace msr::game {

constinit CClass CTunable::s_class = an_abstract_class<CTunable, CTypedObject>("CTunable");

namespace {
std::vector<Tunable>& list() {
    static std::vector<Tunable>* const list = new std::vector<Tunable>;
    return *list;
}
}  // namespace

const std::vector<Tunable>& tunables() { return list(); }

// The end of every tunable's field function, 0x00396458 for one.
void add_tunable(const char* group, CTunable& object) {
    const char* const name = object.get_class()->name;
    object.group.set(group);
    object.name.set(name);
    const std::string path = group[0] ? std::string(group) + "|" + name : name;
    list().push_back({String(path.c_str()), &object});
}

}  // namespace msr::game

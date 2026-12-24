// Tunables: numbers of the game kept together in one object a class, which the balance file sets at start-up.
#pragma once
#include "game/base/string.h"
#include "game/reflection/declare.h"

namespace msr::game {

// vtable 0x006E09D0
class CTunable : public CTypedObject {
 public:
    static CClass s_class;   // @ 0x00799490
    static void declare(Declare<CTunable>&) {}
    const CClass* get_class() const override { return &s_class; }

    bool ready = false;      // +0x08, set once it has its defaults (0x00133CF0)
    String group;            // +0x0C, what its path has before the "|"
    String name;             // +0x20, its class's
    int32_t loaded = 0;      // +0x34, how many of its values the balance file gave
};

// Every tunable's one object, with its path, "GROUP|Name" or "Name". Filled by build_classes(). @ 0x0076F244
struct Tunable {
    String path;
    CTunable* object;
};
const std::vector<Tunable>& tunables();
void add_tunable(const char* group, CTunable& object);

template <class C> inline constexpr ClassCode kTunableCode{
    []() -> CTypedObject* { return nullptr; },
    [](CClass& table) {
        registration::declare<C>(table);
        add_tunable(C::kGroup, C::s_tunable);
    },
    registration::construct<C>, sizeof(C)};

// The record of a tunable, which has a `static constexpr char kGroup[]` ("" for none) and a `static C s_tunable`.
template <class C> constexpr CClass a_tunable(const char* name) {
    registration::check<C, CTunable>();
    return {name, &CTunable::s_class, &kTunableCode<C>};
}

}  // namespace msr::game

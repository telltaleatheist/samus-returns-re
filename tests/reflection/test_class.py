"""What an object says of its class."""
from harness.differential import Case, Global, Object, differential

SOURCES = ["src/game/reflection/class.cpp", "src/game/base/string.cpp", "src/game/base/string_id.cpp"]

# Stand-ins with the vtables of real classes: CAIBaseState, whose class derives from CTypedObject's, and CAIInitialState,
# whose class derives from that one. The last has no class: its "vtable" is a place in the read-only data whose third word
# leads to a function that returns 0.
CLASSES = """
#include "game/reflection/class.h"
namespace msr::test {
CClass s_base_state;      // @ 0x00779C10
CClass s_initial_state;   // @ 0x00779C90
// vtable 0x006CC0D8
struct BaseState : CTypedObject {
    const CClass* get_class() const override { return &s_base_state; }
};
// vtable 0x006CDEC4
struct InitialState : BaseState {
    const CClass* get_class() const override { return &s_initial_state; }
};
// vtable 0x006C6B90
struct Classless : CTypedObject {
    const CClass* get_class() const override { return nullptr; }
};
}
"""


def lineage():
    top = Global("CTypedObject::s_class", parent=None)
    base = Global("s_base_state", parent=top)
    return top, base, Global("s_initial_state", parent=base)


# 1,767 callers, every one a bl. r1 is the static record of the class asked for.
@differential(0x001EB828, takes=["pointer", "pointer"], returns="bool", sources=SOURCES, glue=CLASSES + """
extern "C" bool ours(const msr::CTypedObject* object, const msr::CClass* type) { return msr::is_a(*object, type); }
""")
def is_a_001EB828(rng):
    for type in ("CTypedObject", "BaseState", "InitialState", "Classless"):
        for asked in range(4):
            classes = lineage()
            yield Case(Object(type), [*classes, None][asked], uses=classes)


# 88 callers, 87 bl and one b.
@differential(0x001D28A0, takes=["pointer", "pointer"], returns="bool", sources=SOURCES, glue="""
#include "game/reflection/class.h"
extern "C" bool ours(const msr::CClass* type, const msr::CClass* other) { return type->derives_from(other); }
""")
def derives_from_001D28A0(rng):
    for depth in range(1, 9):       # the deepest class has 8 levels above it (docs/reflection.md)
        chain = [None]
        for _ in range(depth):
            chain.append(Object("CClass", parent=chain[-1]))
        for asked in (*chain, Object("CClass", parent=None)):
            yield Case(chain[-1], asked)


# A virtual function: the third slot of the vtable 0x006CC7A8.
@differential(0x005A4E58, takes=["pointer"], returns="pointer", sources=SOURCES, glue="""
#include "game/reflection/class.h"
extern "C" const msr::CClass* ours(const msr::CTypedObject* object) { return object->CTypedObject::get_class(); }
""")
def get_class_005A4E58(rng):
    yield Case(Object("CTypedObject"), uses=[Global("CTypedObject::s_class")])

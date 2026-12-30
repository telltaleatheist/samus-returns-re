// What an object says of its own class: its name, its parent, how to make one, and its fields and functions by name.
// docs/reflection.md has the original's records and how a class is written; declare.h is what a class is written with.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>
#include <vector>

#include "game/base/string_id.h"
#include "game/math/vector3.h"

struct lua_State;

namespace msr {
struct CClass;
class CTypedObject;
class MemoryStream;
struct Link;
template <class C> class Declare;

// What a field holds, or a function is given. A text belongs to whoever gave it, and may be null.
using Value = std::variant<float, int32_t, bool, const char*, Vector3>;
constexpr char letter_of(const Value& value) { return "fibsv"[value.index()]; }

// 0x24 bytes in the original, which keeps an offset or two functions; ours has two functions for every kind.
struct Field {
    enum Kind : uint8_t { kMember = 1, kProperty, kPropertyRef, kReadOnly, kStringId };
    Kind kind;
    StringId name;                                    // without "m_"
    Value initial;                                    // the default; of a read-only field, only its type counts
    Value (*get)(const CTypedObject& object);         // a text stays good until the field changes
    void (*set)(CTypedObject& object, const Value&);  // null in a read-only field. The value is of `initial`'s type
    ptrdiff_t (*offset)();                            // for the tests: where the member is here. Null when none is named
};

// 0x10 bytes in the original.
struct Function {
    StringId name;
    const char* letters;                              // the type of each argument
    std::optional<Value> (*call)(CTypedObject& object, const Value* arguments);   // its result, if it has one. @ 0x001C6020
    // The same, given what an actor file has for it, which isn't always what `letters` says (docs/entities.md). It reads that by
    // itself. Null when no file calls it.
    void (*told)(CTypedObject& object, MemoryStream& arguments) = nullptr;
    void (*with_object)(CTypedObject& object, CTypedObject* given) = nullptr;   // one that a script gives an object, null when that is gone. Null for all others
    // One that gives a script an object, or nothing; `letters` may end with an object too, which can be missing. Null for all others
    CTypedObject* (*makes)(CTypedObject& object, const Value* arguments, CTypedObject* given) = nullptr;
};

// The two of a class's functions that its record has.
struct ClassCode {
    CTypedObject* (*create)();       // a new object with its defaults; a tunable's returns null; null in an abstract class
    void (*declare)(CClass& table);  // adds the class's own fields and functions to a table
    CTypedObject* (*construct)(void* room);           // for the tests: the constructor alone. Null in an abstract class
    size_t size;
};

// The record of a class, one for each, filled at start-up by 0x005497AC.
struct CClass {
    static constexpr uint32_t k3dsSize = 0x20;
    const char* name;                          // +0x00
    const CClass* parent;                      // +0x04
    const ClassCode* code;                     // +0x08, and +0x0C: the original has the two functions here
    std::vector<Field>* fields = nullptr;      // +0x10, its own first, then each ancestor's
    std::vector<Function>* functions = nullptr;  // +0x14, the same

    void build();                                   // fills both tables, once. @ 0x0013CACC
    const Field* field(const StringId& name) const;        // the first of that name, or null. @ 0x005A4AD8
    const Function* function(const StringId& name) const;  // @ 0x00276660
    bool derives_from(const CClass* other) const;   // itself included. @ 0x001D28A0
};

// The first of the reflected classes. Its virtual functions here are those ported code calls.
// vtable 0x006CC7A8
class CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 8;
    static CClass s_class;   // @ 0x007994B0
    static void declare(Declare<CTypedObject>&);

    CTypedObject() = default;
    CTypedObject(const CTypedObject&) {}                              // a copy is an object of its own
    CTypedObject& operator=(const CTypedObject&) { return *this; }
    virtual ~CTypedObject();                                          // @ 0x00133848
    virtual const CClass* get_class() const;   // vtable +0x08. @ 0x005A4E58
    virtual void set_defaults();               // vtable +0x0C: writes every field's default. @ 0x001337E8
    // vtable +0x10: pushes a field that only scripts know and answers true; no class has one but CEntity (0x00592F00).
    // @ 0x002767BC
    virtual bool push_script_field(lua_State*, const StringId& /*name*/) { return false; }
    void print_type_lists();                   // reads every field and does nothing with it. @ 0x002766FC

 private:
    friend class ObjectRef;
    Link* link_ = nullptr;              // +0x04, shared with every ObjectRef to this object; made with the first one
};

// What an object and the pointers to it share, until the last of them lets go.
struct Link {
    static constexpr uint32_t k3dsSize = 0xC;
    // +0x00 not kept, 4 bytes: its vtable, 0x006E6DC4
    int32_t users;          // +0x04
    CTypedObject* object;   // +0x08, null once it is gone
};

// A pointer to an object that may go away in the meantime: then it is null.
class ObjectRef {
 public:
    static constexpr uint32_t k3dsSize = 4;
    ObjectRef() = default;
    explicit ObjectRef(CTypedObject* object);           // 0x0017CD88 makes the link, 0x0015B324
    ObjectRef(const ObjectRef& other);                  // inline at 0x00141300
    ObjectRef& operator=(const ObjectRef& other);       // @ 0x0017DD58
    ~ObjectRef() { clear(); }
    void clear();
    CTypedObject* get() const { return link_ ? link_->object : nullptr; }

 private:
    Link* link_ = nullptr;   // +0x00
};

// Whether an object is of a class or of one derived from it. @ 0x001EB828
bool is_a(const CTypedObject& object, const CClass* type);
// Sets the field of that name, if the object has one, it can be set and it holds just this type. False when nothing was set.
// The original has a function for each type: @ 0x00159434, 0x00159554, 0x001594C4, 0x001592F4
bool set_by_name(CTypedObject& object, const StringId& name, const Value& value);

// Every ported class, in the order of the original's source files (classes.cpp).
std::span<CClass* const> all_classes();
// Fills the tables of all of them, at start-up. @ 0x0011E3E0
void build_classes();

}  // namespace msr

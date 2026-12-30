// What a class is registered with. docs/reflection.md, "Registering a class", has an example.
#pragma once
#include <concepts>
#include <cstring>
#include <new>
#include <optional>
#include <type_traits>
#include <utility>

#include "game/base/string.h"
#include "game/reflection/class.h"

namespace msr {

// The names an enum is read and written by. A name that isn't here stores `unknown`; without one, the old value stays.
template <class E> struct Choices {
    struct Choice { const char* name; E value; };
    std::span<const Choice> choices;
    std::optional<E> unknown;
    bool null_is_unknown = false;     // else null leaves the old value
};

namespace registration {

template <class> struct Member;
template <class T, class C> struct Member<T C::*> { using Type = T; };
template <auto M> using TypeOf = typename Member<decltype(M)>::Type;

// A member's type as a Value has it.
template <class T> struct Held { using Type = T; };
template <> struct Held<String> { using Type = const char*; };
template <> struct Held<StringId> { using Type = const char*; };
template <class T> using HeldOf = typename Held<std::remove_cvref_t<T>>::Type;

inline Value read(const String& member) { return member.c_str(); }
inline Value read(const StringId& member) { return member.c_str(); }
template <class T> Value read(const T& member) { return member; }

inline void write(String& member, const Value& value) { member.set(std::get<const char*>(value)); }
inline void write(StringId& member, const Value& value) { member = StringId(std::get<const char*>(value)); }
template <class T> void write(T& member, const Value& value) { member = std::get<T>(value); }

// A default of exactly the member's type: 0.5f is no bool, 0.2 no float and 0 no text.
template <class T> struct Default {
    T value;
    template <std::same_as<T> U> Default(U v) : value(v) {}
};
template <> struct Default<const char*> {
    const char* value;
    template <size_t N> Default(const char (&text)[N]) : value(text) {}
};
template <> struct Default<Vector3> {
    Vector3 value;
    Default(float x, float y, float z) : value{x, y, z} {}
};

template <class> struct Method;
template <class C, class R, class... A> struct Method<R (C::*)(A...)> {
    static constexpr char kLetters[] = {letter_of(Value(std::remove_cvref_t<A>{}))..., '\0'};
    template <auto F, class Object, size_t... I>
    static std::optional<Value> call(Object& object, [[maybe_unused]] const Value* given, std::index_sequence<I...>) {
        if constexpr (std::is_void_v<R>) {
            (object.*F)(std::get<std::remove_cvref_t<A>>(given[I])...);
            return std::nullopt;
        } else {
            return read((object.*F)(std::get<std::remove_cvref_t<A>>(given[I])...));
        }
    }
    using Arguments = std::index_sequence_for<A...>;
};

// Of one that makes an object: its arguments are values, and the last may be an object.
template <class> struct Maker;
template <class C, class... A> struct Maker<CTypedObject* (C::*)(A...)> {
    template <class T> static constexpr char letter() {
        if constexpr (std::is_same_v<T, CTypedObject*>) return 'o';
        else return letter_of(Value(T{}));
    }
    static constexpr char kLetters[] = {letter<A>()..., '\0'};
    template <class T> static T one(const Value& value, CTypedObject* object) {
        if constexpr (std::is_same_v<T, CTypedObject*>) return object;
        else return std::get<T>(value);
    }
    template <auto F, size_t... I>
    static CTypedObject* call(C& object, const Value* given, CTypedObject* last, std::index_sequence<I...>) {
        return (object.*F)(one<A>(given[letter<A>() == 'o' ? 0 : I], last)...);
    }
    using Arguments = std::index_sequence_for<A...>;
};

}  // namespace registration

// Adds the fields and functions of a class C to a table: C's own, or that of a class derived from it. Names are given
// as the original gives them.
template <class C> class Declare {
 public:
    explicit Declare(CClass& table) : table_(table) {}

    // A member, read and written in place: d.field<&C::speed>("m_fSpeed", 1.0f).
    template <auto M>
    void field(const char* name, const registration::Default<registration::HeldOf<registration::TypeOf<M>>>& initial) {
        constexpr bool id = std::is_same_v<registration::TypeOf<M>, StringId>;
        add({id ? Field::kStringId : Field::kMember, id_of(name), initial.value, get_member<M>, set_member<M>, offset<M>});
    }

    // A member the original reaches through a getter and a setter that do nothing else.
    template <auto M> requires std::is_member_object_pointer_v<decltype(M)>
    void property(const char* name, const registration::Default<registration::HeldOf<registration::TypeOf<M>>>& initial) {
        add({Field::kProperty, id_of(name), initial.value, get_member<M>, set_member<M>, offset<M>});
    }

    // Through functions of the class. A getter that returns a Vector3 itself, no reference, makes the original's kind 3.
    template <auto Get, auto Set> requires std::is_member_function_pointer_v<decltype(Get)>
    void property(const char* name,
                  const registration::Default<registration::HeldOf<std::invoke_result_t<decltype(Get), const C&>>>& initial) {
        using Given = std::invoke_result_t<decltype(Get), const C&>;
        add({std::is_same_v<Given, Vector3> ? Field::kPropertyRef : Field::kProperty, id_of(name), initial.value, get_by<Get>,
             [](CTypedObject& object, const Value& value) {
                 (static_cast<C&>(object).*Set)(std::get<registration::HeldOf<Given>>(value));
             },
             nullptr});
    }

    // Through a getter alone.
    template <auto Get> void read_only(const char* name) {
        using Held = registration::HeldOf<std::invoke_result_t<decltype(Get), const C&>>;
        add({Field::kReadOnly, id_of(name), Held{}, get_by<Get>, nullptr, nullptr});
    }

    // An enum member, read and written by name: d.choice<&C::axis, kAxis>("m_eAxis", "BOTH").
    template <auto M, const auto& kNames> void choice(const char* name, const char* initial) {
        add({Field::kProperty, id_of(name), initial,
             [](const CTypedObject& object) -> Value {
                 for (const auto& choice : kNames.choices)
                     if (choice.value == static_cast<const C&>(object).*M) return choice.name;
                 return "";
             },
             [](CTypedObject& object, const Value& value) {
                 const char* text = std::get<const char*>(value);
                 if (!text) {         // FIX (A): 21 of the original's 39 such setters read through null
                     if (kNames.null_is_unknown) static_cast<C&>(object).*M = *kNames.unknown;
                     return;
                 }
                 for (const auto& choice : kNames.choices)
                     if (std::strcmp(text, choice.name) == 0) {
                         static_cast<C&>(object).*M = choice.value;
                         return;
                     }
                 if (kNames.unknown) static_cast<C&>(object).*M = *kNames.unknown;
             },
             offset<M>});
    }

    // A function called by name. The first of a name stays: a class's own is added before its ancestors'. @ 0x00548D90
    template <auto F> void function(const char* name) {
        using Method = registration::Method<decltype(F)>;
        const StringId id(name);
        if (table_.function(id)) return;
        table_.functions->push_back({id, Method::kLetters, [](CTypedObject& object, const Value* given) {
            return Method::template call<F>(static_cast<C&>(object), given, typename Method::Arguments{});
        }});
    }

    // One that reads what an actor file or a script has for it by itself (Function::told).
    template <auto F> void told(const char* name, const char* letters) {
        const StringId id(name);
        if (table_.function(id)) return;
        table_.functions->push_back({id, letters, [](CTypedObject&, const Value*) { return std::optional<Value>(); },
                                     [](CTypedObject& object, MemoryStream& given) { (static_cast<C&>(object).*F)(given); }});
    }

    // One that a script gives an object, and nothing else.
    template <auto F> void with_object(const char* name) {
        const StringId id(name);
        if (table_.function(id)) return;
        table_.functions->push_back({id, "o", [](CTypedObject&, const Value*) { return std::optional<Value>(); }, nullptr,
                                     [](CTypedObject& object, CTypedObject* given) { (static_cast<C&>(object).*F)(given); }});
    }

    // One that gives a script an object it made.
    template <auto F> void makes(const char* name) {
        using Maker = registration::Maker<decltype(F)>;
        const StringId id(name);
        if (table_.function(id)) return;
        table_.functions->push_back({id, Maker::kLetters, [](CTypedObject&, const Value*) { return std::optional<Value>(); }, nullptr, nullptr,
                                     [](CTypedObject& object, const Value* given, CTypedObject* last) {
                                         return Maker::template call<F>(static_cast<C&>(object), given, last, typename Maker::Arguments{});
                                     }});
    }

 private:
    // @ 0x005490A8
    static StringId id_of(const char* name) { return StringId(name[0] == 'm' && name[1] == '_' ? name + 2 : name); }
    void add(Field field) { table_.fields->push_back(std::move(field)); }   // @ 0x005494C4: always at the end

    template <auto M> static Value get_member(const CTypedObject& object) {
        return registration::read(static_cast<const C&>(object).*M);
    }
    template <auto M> static void set_member(CTypedObject& object, const Value& value) {
        registration::write(static_cast<C&>(object).*M, value);
    }
    template <auto Get> static Value get_by(const CTypedObject& object) {
        using Given = std::invoke_result_t<decltype(Get), const C&>;
        static_assert(!std::is_same_v<Given, String> && !std::is_same_v<Given, StringId>,
                      "return a reference: the text would be gone");
        return registration::read((static_cast<const C&>(object).*Get)());
    }
    template <auto M> static ptrdiff_t offset() {
        const C* const at = reinterpret_cast<const C*>(uintptr_t{0x10000});
        return reinterpret_cast<const char*>(&(at->*M)) - reinterpret_cast<const char*>(static_cast<const CTypedObject*>(at));
    }

    CClass& table_;
};

namespace registration {
template <class C> void declare(CClass& table) {
    Declare<C> d(table);
    C::declare(d);
}
template <class C> CTypedObject* construct(void* room) { return new (room) C; }
template <class C> CTypedObject* create() {
    CTypedObject* const object = new C;
    object->set_defaults();
    return object;
}
template <class C, class Parent> constexpr void check() {
    static_assert(std::is_base_of_v<Parent, C> && !std::is_same_v<Parent, C>, "the parent named isn't a base of the class");
    static_assert(std::is_same_v<decltype(&C::get_class), const CClass* (C::*)() const>,
                  "the class has no get_class of its own");
}
}  // namespace registration

template <class C> inline constexpr ClassCode kClassCode{
    registration::create<C>, registration::declare<C>, registration::construct<C>, sizeof(C)};
template <class C> inline constexpr ClassCode kAbstractCode{nullptr, registration::declare<C>, nullptr, sizeof(C)};

// The record of a class: constinit CClass CThing::s_class = a_class<CThing, CParent>("CThing");
template <class C, class Parent> constexpr CClass a_class(const char* name) {
    registration::check<C, Parent>();
    return {name, &Parent::s_class, &kClassCode<C>};
}
// The same for a class the original gives no create function.
template <class C, class Parent> constexpr CClass an_abstract_class(const char* name) {
    registration::check<C, Parent>();
    return {name, &Parent::s_class, &kAbstractCode<C>};
}

}  // namespace msr

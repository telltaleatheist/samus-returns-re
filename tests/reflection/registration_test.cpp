// The registration system on made-up classes: what the ported ones don't show yet.
#include <cstdio>
#include <cstring>

#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"

using namespace msr;

namespace {
int failed = 0;
void check(bool good, const char* what) {
    if (!good) std::printf("FAIL: %s\n", what), ++failed;
}
const char* text(const Value& v) { return std::get<const char*>(v); }

enum class Color : int32_t { kNone, kRed, kBlue };
constexpr Choices<Color>::Choice kColorNames[] = {{"RED", Color::kRed}, {"BLUE", Color::kBlue}};
constexpr Choices<Color> kStoresNone{kColorNames, Color::kNone};
constexpr Choices<Color> kKeeps{kColorNames, {}};

class Base : public CTypedObject {
 public:
    static CClass s_class;
    static void declare(Declare<Base>& d) {
        d.field<&Base::shared>("m_iShared", 7);
        d.function<&Base::which>("Which");
        d.function<&Base::add>("Add");
        d.function<&Base::rename>("Rename");
    }
    const CClass* get_class() const override { return &s_class; }
    const char* which() { return "base"; }
    float add(float a, int32_t b, bool twice) { return (a + static_cast<float>(b)) * (twice ? 2.0f : 1.0f); }
    void rename(const char* to) { id = StringId(to); }
    int32_t shared = 0;
    StringId id;
};
class Derived : public Base {
 public:
    static CClass s_class;
    static void declare(Declare<Derived>& d) {
        using C = Derived;
        d.field<&C::own>("iShared", 9);
        d.choice<&C::stores, kStoresNone>("m_eStores", "RED");
        d.choice<&C::keeps, kKeeps>("m_eKeeps", "BLUE");
        d.property<&C::speed, &C::set_speed>("fSpeed", 2.0f);
        d.property<&C::plain>("bPlain", true);
        d.property<&C::place, &C::set_place>("vPlace", {1.0f, 2.0f, 3.0f});
        d.property<&C::place_ref, &C::set_place>("vPlaceRef", {4.0f, 5.0f, 6.0f});
        d.read_only<&C::speed>("fReadOnly");
        d.field<&C::label>("m_sLabel", "label");
        d.field<&C::id>("sId", "id");
        d.function<&C::which>("Which");
    }
    const CClass* get_class() const override { return &s_class; }
    const char* which() { return "derived"; }
    float speed() const { return speed_; }
    void set_speed(float v) { speed_ = v * 2; }
    Vector3 place() const { return place_; }
    const Vector3& place_ref() const { return place_; }
    void set_place(const Vector3& v) { place_ = v; }
    int32_t own = 0;
    Color stores = Color::kNone, keeps = Color::kNone;
    bool plain = false;
    String label;
 private:
    float speed_ = 0;
    Vector3 place_{0, 0, 0};
};
constinit CClass Base::s_class = an_abstract_class<Base, CTypedObject>("Base");
constinit CClass Derived::s_class = a_class<Derived, Base>("Derived");
}  // namespace

int main() {
    CClass& c = Derived::s_class;
    c.build();
    c.build();
    check(c.fields->size() == 11, "a second build adds nothing");
    check(Base::s_class.code->create == nullptr, "an abstract class makes nothing");
    auto* d = static_cast<Derived*>(c.code->create());

    // A name twice: the search takes the class's own, but both defaults are written.
    const Field* shared = c.field(StringId("iShared"));
    shared->set(*d, 1);
    check(d->own == 1 && d->shared == 7, "a repeated field is the class's own");
    check(c.field(StringId("m_iShared")) == nullptr, "the prefix isn't part of a name");
    const Function* which = c.function(StringId("Which"));
    check(c.functions->size() == 4, "a repeated function is added once");
    check(std::strcmp(text(*which->call(*d, nullptr)), "derived") == 0, "a repeated function is the class's own");

    const Value given[] = {1.5f, 2, true};
    const Function* add = c.function(StringId("Add"));
    check(std::strcmp(add->letters, "fib") == 0, "letters follow the arguments");
    check(std::get<float>(*add->call(*d, given)) == 7.0f, "arguments and a result");
    const Value name[] = {"renamed"};
    check(!c.function(StringId("Rename"))->call(*d, name) && std::strcmp(d->id.c_str(), "renamed") == 0,
          "a function without a result");

    const Field* stores = c.field(StringId("eStores"));
    const Field* keeps = c.field(StringId("eKeeps"));
    check(d->stores == Color::kRed && d->keeps == Color::kBlue && std::strcmp(text(keeps->get(*d)), "BLUE") == 0,
          "names of an enum");
    stores->set(*d, static_cast<const char*>(nullptr));
    keeps->set(*d, static_cast<const char*>(nullptr));
    check(d->stores == Color::kRed && d->keeps == Color::kBlue, "null leaves an enum alone");
    stores->set(*d, "red");
    keeps->set(*d, "red");
    check(d->stores == Color::kNone && d->keeps == Color::kBlue, "an unknown name");
    check(text(stores->get(*d))[0] == '\0', "a number without a name reads as no text");

    const auto kind = [&](const char* n) { return c.field(StringId(n))->kind; };
    check(kind("iShared") == Field::kMember && kind("sId") == Field::kStringId && kind("sLabel") == Field::kMember &&
              kind("bPlain") == Field::kProperty && kind("vPlace") == Field::kPropertyRef &&
              kind("vPlaceRef") == Field::kProperty && kind("fReadOnly") == Field::kReadOnly, "kinds");
    check(d->speed() == 4.0f && d->plain, "a default goes through the setter");
    const Field* read_only = c.field(StringId("fReadOnly"));
    check(!read_only->set && std::get<float>(read_only->get(*d)) == 4.0f, "a read-only field");
    check(d->place().x == 4.0f, "defaults are written in order");
    const Field* label = c.field(StringId("sLabel"));
    const ptrdiff_t place = reinterpret_cast<char*>(&d->label) - reinterpret_cast<char*>(static_cast<CTypedObject*>(d));
    check(d->label == "label" && label->offset() == place, "a member's place");
    label->set(*d, static_cast<const char*>(nullptr));
    check(text(label->get(*d))[0] == '\0', "null clears a string");
    d->print_type_lists();
    delete d;

    check(!class_table().find(StringId("CTunable")), "no class is known before the start");
    build_classes();
    bool found = true;
    for (const CClass* one : all_classes()) found &= class_table().find(StringId(one->name)) == one;
    check(found, "every class is found by its name");
    std::printf("%s\n", failed ? "failed" : "all good");
    return failed != 0;
}

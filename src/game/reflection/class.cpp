#include "game/reflection/class.h"

#include "game/reflection/declare.h"

namespace msr {

constinit CClass CTypedObject::s_class{"CTypedObject", nullptr, &kClassCode<CTypedObject>};

// @ 0x00276728
void CTypedObject::declare(Declare<CTypedObject>& d) {
    d.function<&CTypedObject::print_type_lists>("PrintTypeLists");
}

namespace {

void let_go(Link*& link) {
    if (link && --link->users == 0)
        delete link;
    link = nullptr;
}

}  // namespace

CTypedObject::~CTypedObject() {
    if (link_)
        link_->object = nullptr;
    let_go(link_);
}

ObjectRef::ObjectRef(CTypedObject* object) {
    if (!object) return;
    if (!object->link_)
        object->link_ = new Link{1, object};
    link_ = object->link_;
    ++link_->users;
}

ObjectRef::ObjectRef(const ObjectRef& other) : link_(other.link_) {
    if (link_) ++link_->users;
}

ObjectRef& ObjectRef::operator=(const ObjectRef& other) {
    if (link_ == other.link_) return *this;
    if (other.link_) ++other.link_->users;
    let_go(link_);
    link_ = other.link_;
    return *this;
}

void ObjectRef::clear() { let_go(link_); }

const CClass* CTypedObject::get_class() const { return &s_class; }

// @ 0x001337E8
void CTypedObject::set_defaults() {
    const CClass* own = get_class();
    if (!own || !own->fields) return;
    for (const Field& field : *own->fields)
        if (field.set) field.set(*this, field.initial);
}

// 0x005DED68: whatever printed is not in the game.
void CTypedObject::print_type_lists() {
    const CClass* own = get_class();
    if (!own || !own->fields) return;
    for (const Field& field : *own->fields) field.get(*this);
}

// @ 0x0013CACC
void CClass::build() {
    if (fields || functions) return;
    fields = new std::vector<Field>;
    functions = new std::vector<Function>;
    for (const CClass* c = this; c; c = c->parent)
        c->code->declare(*this);
}

// @ 0x005A4AD8
const Field* CClass::field(const StringId& name) const {
    if (fields)
        for (const Field& f : *fields)
            if (f.name == name) return &f;
    return nullptr;
}

// @ 0x00276660
const Function* CClass::function(const StringId& name) const {
    if (functions)
        for (const Function& f : *functions)
            if (f.name == name) return &f;
    return nullptr;
}

// @ 0x001D28A0
bool CClass::derives_from(const CClass* other) const {
    for (const CClass* c = this; c; c = c->parent)
        if (c == other)
            return true;
    return false;
}

// @ 0x001EB828
bool is_a(const CTypedObject& object, const CClass* type) {
    const CClass* own = object.get_class();
    return own && own->derives_from(type);
}

bool set_by_name(CTypedObject& object, const StringId& name, const Value& value) {
    const CClass* own = object.get_class();
    const Field* field = own ? own->field(name) : nullptr;
    if (!field || !field->set || letter_of(field->initial) != letter_of(value))
        return false;
    field->set(object, value);
    return true;
}

}  // namespace msr

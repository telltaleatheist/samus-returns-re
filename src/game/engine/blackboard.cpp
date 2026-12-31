#include "game/engine/blackboard.h"

#include <bit>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

#include "game/base/small_letters.h"
#include "game/data/file_reader.h"

namespace msr::game {
namespace {

// Whether a value is as good as the one that is there. For floats that is a difference of at most 2^-23, whatever their
// size (0x22AEB0), so a small one may never be written.
bool same(bool a, bool b) { return a == b; }
bool same(int32_t a, int32_t b) { return a == b; }
bool same(float a, float b) { return std::bit_cast<int32_t>(std::fabs(a - b)) <= 0x34000000; }
// Within a thousandth, from *0x006C85A0; so is a NaN.
bool same(const Vector3& a, const Vector3& b) {
    const auto near = [](float value, float was) { return !(was - 0.001f > value) && !(was + 0.001f < value); };
    return near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z);
}

uint32_t hash_of(uint32_t name) { return name; }
uint32_t hash_of(const StringId& name) { return name.hash(); }

}  // namespace

StringId Section::s_id_name{"ID"};

Section::Section(const Section& other) : changed(other.changed) { values.copy_values(other.values); }

void Section::set_changed() {
    changed = true;
    if (package) package->changed = true;
}

void Section::set_text(const StringId& name, const String& text) {
    String was;
    if (values.get(name.hash(), &was) && was == text.c_str()) return;   // FIX (A): no text equals ""
    values.set(name, text.c_str());
    set_changed();
}

Blackboard::~Blackboard() {
    clear();
    for (auto* node = packages_.first(); node; node = node->next) delete node->value;
}

Section& Blackboard::section(uint32_t id) {
    const uint32_t index = sections_.find(id);
    if (index < sections_.size()) return *sections_.value(index);
    Section* const made = new Section;
    made->values.set_hash(Section::s_id_name.hash(), id);
    made->set_changed();
    add(id, made);
    return *made;
}

bool Blackboard::has_section(uint32_t id) const { return sections_.find(id) < sections_.size(); }

bool Blackboard::has_value(uint32_t id, const StringId& name) { return section(id).values.find(name.hash()) != nullptr; }

char Blackboard::kind_of(uint32_t id, const StringId& name) {
    const NamedValues::Entry* const entry = section(id).values.find(name.hash());
    return entry ? entry->kind : 'n';
}

template <class Name, class V>
void Blackboard::set_number(uint32_t id, const Name& name, V value) {
    Section& to = section(id);
    if (locked_) return;
    V was{};
    if (to.values.get(hash_of(name), &was) && same(value, was)) return;
    to.values.set(name, value);
    to.set_changed();
}

void Blackboard::set(uint32_t id, const StringId& name, bool value) { set_number(id, name, value); }
void Blackboard::set(uint32_t id, const StringId& name, int32_t value) { set_number(id, name, value); }
void Blackboard::set(uint32_t id, uint32_t name, int32_t value) { set_number(id, name, value); }
void Blackboard::set(uint32_t id, uint32_t name, float value) { set_number(id, name, value); }
void Blackboard::set(uint32_t id, const StringId& name, float value) { set_number(id, name, value); }

void Blackboard::set(uint32_t id, const StringId& name, const Vector3& value) { set_number(id, name, value); }

void Blackboard::set_bits(uint32_t id, const StringId& name, uint32_t value) {
    Section& to = section(id);
    if (locked_) return;
    uint32_t was = 0;
    if (to.values.get_hash(name.hash(), &was) && was == value) return;
    to.values.set_hash(name, value);
    to.set_changed();
}

void Blackboard::set(uint32_t id, const StringId& name, const String& text) {
    Section& to = section(id);
    if (!locked_) to.set_text(name, text);
}

void Blackboard::set(uint32_t id, const StringId& name, std::span<const uint8_t> bytes) {
    Section& to = section(id);
    if (locked_) return;
    to.values.set(name, bytes.data(), static_cast<uint32_t>(bytes.size()));
    to.set_changed();
}

bool Blackboard::get(uint32_t id, const StringId& name, bool* value) { return section(id).values.get(name.hash(), value); }
bool Blackboard::get(uint32_t id, const StringId& name, int32_t* value) { return section(id).values.get(name.hash(), value); }
bool Blackboard::get(uint32_t id, const StringId& name, float* value) { return section(id).values.get(name.hash(), value); }
bool Blackboard::get(uint32_t id, const StringId& name, Vector3* value) { return section(id).values.get(name.hash(), value); }
bool Blackboard::get(uint32_t id, const StringId& name, String* value) { return section(id).values.get(name.hash(), value); }
bool Blackboard::get(uint32_t id, const StringId& name, std::vector<uint8_t>* value) { return section(id).values.get(name.hash(), value); }
bool Blackboard::get_bits(uint32_t id, const StringId& name, uint32_t* value) { return section(id).values.get_hash(name.hash(), value); }

// The first package that names the section takes it, else the default one, which then names it too.
void Blackboard::add(uint32_t id, Section* section) {
    sections_.append(id, section);
    SectionPackage* package = nullptr;
    for (auto* node = packages_.first(); node && !package; node = node->next)
        if (node->value->ids.find(id)) package = node->value;
    if (!package) package = default_package_;
    if (!package) return;
    if (!package->ids.find(id)) package->ids.add(id, id);
    section->package = package;
    package->sections.append(id, section);
}

void Blackboard::remove(uint32_t id) { remove_at(sections_.find(id)); }

// Its package isn't marked as changed.
void Blackboard::remove_at(uint32_t index) {
    if (index >= sections_.size()) return;
    Section* const section = sections_.value(index);
    if (SectionPackage* const package = section->package) package->sections.remove_at(package->sections.find(sections_.key(index)));
    sections_.remove_at(index);
    delete section;
}

void Blackboard::remove_all_but(std::span<const uint32_t> ids) {
    std::vector<uint32_t> gone;
    for (uint32_t i = 0; i < sections_.size(); ++i) {
        bool kept = false;
        for (const uint32_t id : ids) kept |= id == sections_.key(i);
        if (!kept) gone.push_back(sections_.key(i));
    }
    for (const uint32_t id : gone) remove(id);
}

void Blackboard::clear() {
    for (uint32_t i = 0; i < sections_.size(); ++i) {
        delete sections_.value(i);
        sections_.value(i) = nullptr;
    }
    sections_.clear();
    for (auto* node = packages_.first(); node; node = node->next) node->value->sections.clear();
}

void Blackboard::copy_from(const Blackboard* other) {
    clear();
    if (!other) return;
    for (uint32_t i = 0; i < other->sections_.size(); ++i)
        if (const Section* const section = other->sections_.value(i)) add(other->sections_.key(i), new Section(*section));
}

void Blackboard::take_from(const Blackboard* other, Take what) {
    if (!other) return;
    for (uint32_t i = 0; i < other->sections_.size(); ++i) {
        const Section& theirs = *other->sections_.value(i);
        const uint32_t id = other->sections_.key(i);
        if (!theirs.changed && (what == Take::kChanged || (what == Take::kChangedAndMissing && has_section(id)))) continue;
        remove(id);
        Section* const copy = new Section(theirs);
        add(id, copy);
        copy->set_changed();
    }
}

void Blackboard::set_unchanged() {
    for (uint32_t i = 0; i < sections_.size(); ++i) sections_.value(i)->changed = false;
    for (auto* node = packages_.first(); node; node = node->next) node->value->changed = false;
}

void Blackboard::set_changed() {
    for (uint32_t i = 0; i < sections_.size(); ++i) sections_.value(i)->set_changed();
}

std::string Blackboard::file_of(const char* name) const { return in_small_letters(std::string(name) + ending_.c_str()); }

std::vector<std::pair<std::string, SectionPackage*>> Blackboard::files() const {
    std::vector<std::pair<std::string, SectionPackage*>> all;
    for (const auto* node = packages_.first(); node; node = node->next) all.emplace_back(file_of(node->value->name.c_str()), node->value);   // 0x0059FDD4
    if (all.empty()) all.emplace_back(file_of(file_.c_str()), nullptr);                                                                      // 0x0059FD80
    return all;
}

void Section::write(MemoryStream& to) {
    values.write(to);
    changed = false;
}

void Blackboard::write(SectionPackage* package, MemoryStream& to) {
    PairList<uint32_t, Section*>& sections = package ? package->sections : sections_;
    to.move_to(0);
    const uint32_t count = sections.size();
    to.write(&count, 4);
    for (uint32_t i = 0; i < count; ++i) sections.value(i)->write(to);
    if (package) package->changed = false;
}

// What a section is known by is among its values: a number, or its name. FIX (A): the original doesn't notice a file that is cut off or
// damaged, and adds what it makes of it.
bool Blackboard::read(data::FileReader& from) {
    std::vector<std::pair<uint32_t, std::unique_ptr<Section>>> made;
    const auto count = from.take<uint32_t>();
    for (uint32_t i = 0; i < count && from.good(); ++i) {
        auto section = std::make_unique<Section>();
        if (!section->values.read(from, true)) return false;
        const uint32_t name = Section::s_id_name.hash();
        uint32_t id = StringId().hash();
        String text;
        if (section->values.get(name, &text)) id = text.hash();
        section->values.get_hash(name, &id);
        if (id != StringId().hash()) made.emplace_back(id, std::move(section));
    }
    if (!from.good()) return false;
    for (auto& [id, section] : made) add(id, section.release());
    return true;
}

bool Blackboard::load(const std::function<bool(const std::string& file, std::string* data)>& read_file) {
    clear();
    std::string data;
    const auto read_all = [&] {
        data::FileReader from({reinterpret_cast<const uint8_t*>(data.data()), data.size()});
        return read(from);
    };
    bool any = false, good = true;
    for (const auto* node = packages_.first(); node && good; node = node->next)
        if (read_file(file_of(node->value->name.c_str()), &data)) any = true, good = read_all();
    return any ? good : read_file(file_of(file_.c_str()), &data) && read_all();
}

SectionPackage& Blackboard::make_package(const StringId& name) {
    SectionPackage* const package = new SectionPackage(this, name);
    packages_.add(name, package);
    return *package;
}

SectionPackage& Blackboard::add_package(const StringId& name, std::span<const uint32_t> ids) {
    SectionPackage& package = make_package(name);
    for (const uint32_t id : ids) package.ids.add(id, id);
    return package;
}

void Blackboard::set_default_package(const StringId& name) {
    const auto* const node = packages_.find(name);
    default_package_ = node ? node->value : nullptr;
    if (!default_package_) default_package_ = &make_package(name);
}

}  // namespace msr::game

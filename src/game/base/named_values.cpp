#include "game/base/named_values.h"

#include <algorithm>
#include <cstring>

#include "game/data/file_reader.h"

namespace msr {

const NamedValues::Entry* NamedValues::find(uint32_t id) const {
    for (const Entry& entry : entries_)
        if (entry.id == id)
            return &entry;
    return nullptr;
}

// To where the value of that name is, or will be: a new one goes to the end of the values.
void NamedValues::go_to(uint32_t id, char kind) {
    uint32_t place = values_.size();
    if (const Entry* const entry = find(id))
        place = entry->place;
    else
        entries_.append({id, place, kind});
    values_.move_to(place);
}

bool NamedValues::go_to_value(uint32_t id, char kind) {
    const Entry* const entry = find(id);
    if (!entry || entry->kind != kind)
        return false;
    values_.move_to(entry->place);
    return true;
}

void NamedValues::keep(const StringId& name) {
    if (names_.find(name) == names_.end())
        names_.append(name);
}

void NamedValues::set(uint32_t id, bool value) {
    go_to(id, 'b');
    values_.write(&value, 1);
}

void NamedValues::set(uint32_t id, int32_t value) {
    go_to(id, 'i');
    values_.write(&value, 4);
}

void NamedValues::set(uint32_t id, float value) {
    go_to(id, 'f');
    values_.write(&value, 4);
}

void NamedValues::set(uint32_t id, const char* text) {
    go_to(id, 's');
    const size_t length = std::strlen(text) + 1;
    const uint32_t count = length < MemoryStream::kText ? static_cast<uint32_t>(length) : MemoryStream::kText;
    values_.write(text, count);
    if (count < MemoryStream::kText)
        values_.fill(0, MemoryStream::kText - count);
}

void NamedValues::set(uint32_t id, const Vector3& value) {
    go_to(id, 'v');
    values_.write(&value, 12);
}

void NamedValues::set(const StringId& name, bool value) {
    set(name.hash(), value);
    keep(name);
}

void NamedValues::set(const StringId& name, int32_t value) {
    set(name.hash(), value);
    keep(name);
}

void NamedValues::set(const StringId& name, float value) {
    set(name.hash(), value);
    keep(name);
}

void NamedValues::set(const StringId& name, const char* text) {
    set(name.hash(), text);
    keep(name);
}

void NamedValues::set(const StringId& name, const Vector3& value) {
    set(name.hash(), value);
    keep(name);
}

void NamedValues::set(const StringId& name, const uint8_t* bytes, uint32_t count) {
    go_to(name.hash(), 'c');
    values_.write(&count, 4);
    values_.write(bytes, count);
    keep(name);
}

void NamedValues::set_hash(uint32_t id, uint32_t value) {
    go_to(id, 'u');
    values_.write(&value, 4);
}

void NamedValues::set_hash(const StringId& name, uint32_t value) {
    set_hash(name.hash(), value);
    keep(name);
}

void NamedValues::copy_values(const NamedValues& other) {
    entries_ = other.entries_;
    values_.write(other.values_);
}

bool NamedValues::get(uint32_t id, bool* value) {
    if (!go_to_value(id, 'b'))
        return false;
    uint8_t byte = *value;
    values_.read(&byte, 1);
    *value = byte != 0;
    return true;
}

bool NamedValues::get(uint32_t id, int32_t* value) {
    return go_to_value(id, 'i') && (values_.read(value, 4), true);
}

bool NamedValues::get_hash(uint32_t id, uint32_t* value) {
    return go_to_value(id, 'u') && (values_.read(value, 4), true);
}

bool NamedValues::get(uint32_t id, float* value) {
    return go_to_value(id, 'f') && (values_.read(value, 4), true);
}

bool NamedValues::get(uint32_t id, Vector3* value) {
    return go_to_value(id, 'v') && (values_.read(value, 12), true);
}

bool NamedValues::get(uint32_t id, String* value) {
    if (!go_to_value(id, 's'))
        return false;
    char text[MemoryStream::kText + 1];
    values_.read_text(text);
    value->set(text);
    return true;
}

// FIX (A): the original gives as many as are said to be there, also past the end.
bool NamedValues::get(uint32_t id, std::vector<uint8_t>* value) {
    if (!go_to_value(id, 'c')) return false;
    uint32_t size = 0;
    values_.read(&size, 4);
    value->resize(std::min(size, values_.left()));
    values_.read(value->data(), static_cast<uint32_t>(value->size()));
    return true;
}

bool NamedValues::get_number(const StringId& name, float* value) {
    if (get(name.hash(), value))
        return true;
    int32_t number = 0;
    if (!get(name.hash(), &number))
        return false;
    *value = static_cast<float>(number);
    return true;
}

bool NamedValues::read(data::FileReader& from, bool replace) {
    const auto count = from.take<int32_t>();
    if (count > 0 && static_cast<size_t>(count) <= from.left()) entries_.reserve(static_cast<uint32_t>(count));
    for (int32_t i = 0; i < count; ++i) {
        const auto id = from.take<uint32_t>();
        const auto kind = from.take<char>();
        data::Bytes value;
        switch (kind) {
            case 'b': value = from.bytes(1); break;
            case 'f': case 'i': case 'u': value = from.bytes(4); break;
            case 'v': value = from.bytes(12); break;
            case 's': {
                const char* const text = from.text();
                value = data::Bytes(reinterpret_cast<const uint8_t*>(text), std::strlen(text) + 1);
                break;
            }
            case 'c': value = from.bytes(from.take<uint32_t>()); break;
            default: return false;
        }
        if (!from.good()) return false;
        const auto size = static_cast<uint32_t>(value.size());
        if (replace)
            go_to(id, kind);
        else if (find(id))
            continue;
        else
            entries_.append({id, values_.size(), kind});
        if (kind == 'c') values_.write(&size, 4);
        values_.write(value.data(), size);
        if (kind == 's' && replace && size < MemoryStream::kText) values_.fill(0, MemoryStream::kText - size);   // else as long as it is
    }
    return true;
}

// As for asking by name: the first of that name, and nothing but zeros if it has another kind.
void NamedValues::write_value(const Entry& entry, uint32_t size, MemoryStream& to) {
    uint8_t bytes[12] = {};
    if (go_to_value(entry.id, entry.kind)) values_.read(bytes, size);
    to.write(bytes, size);
}

void NamedValues::write(MemoryStream& to) {
    const uint32_t count = entries_.size();
    to.write(&count, 4);
    for (const Entry& entry : entries_) {
        to.write(&entry.id, 4);
        to.write(&entry.kind, 1);
        switch (entry.kind) {
            case 'b': write_value(entry, 1, to); break;
            case 'f': case 'i': case 'u': write_value(entry, 4, to); break;
            case 'v': write_value(entry, 12, to); break;
            case 's': {
                char text[MemoryStream::kText + 1] = "";
                if (go_to_value(entry.id, 's')) values_.read_text(text);
                text[data::FileReader::kLongestText] = 0;   // FIX (A): as much as can be read again; docs/fixes.md
                to.write(text, static_cast<uint32_t>(std::strlen(text)) + 1);
                break;
            }
            case 'c': {
                uint32_t size = 0;
                if (go_to_value(entry.id, 'c')) values_.read(&size, 4);
                size = std::min(size, values_.left());      // FIX (A): the original writes what lies behind the values
                to.write(&size, 4);
                to.write(values_.data() + values_.place(), size);
                values_.move_to(values_.place() + size);
                break;
            }
        }
    }
}

}  // namespace msr

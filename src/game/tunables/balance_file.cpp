#include "game/tunables/balance_file.h"

#include <cstring>

#include "game/reflection/read_value.h"
#include "game/tunables/tunable.h"

namespace msr::game {
namespace {

constexpr size_t kHeader = 8;          // "MTUN" and the version, which the original doesn't look at

// Calls `found` with each value of the file. False as soon as something is wrong with it.
template <class Found> bool read(data::Bytes file, Found found) {
    data::FileReader reader(file);
    reader.skip(kHeader);
    const auto classes = reader.take<int32_t>();
    for (int32_t c = 0; c < classes && reader.good(); ++c) {
        const char* const path = reader.text();
        const auto values = reader.take<int32_t>();
        for (int32_t v = 0; v < values && reader.good(); ++v) {
            const char* const field = reader.text();
            const Value value = read_value(reader, reader.take<char>());
            if (reader.good()) found(path, field, value);
        }
    }
    return reader.good();
}

CTunable* find_tunable(const char* path) {   // 0x00148994
    for (const Tunable& tunable : tunables())
        if (std::strcmp(tunable.path.c_str(), path) == 0) return tunable.object;
    return nullptr;
}

void set(const char* path, const char* name, const Value& value) {
    CTunable* const tunable = find_tunable(path);
    if (!tunable) return;
    const Field* const field = tunable->get_class()->field(StringId(name));
    if (!field) return;   // FIX (A): the original takes the entry after its table's last for the field
    if (letter_of(field->initial) != letter_of(value)) return;
    if (field->set) field->set(*tunable, value);
    ++tunable->loaded;
}

}  // namespace

bool apply_balance(data::Bytes file) {
    // FIX (A): a damaged file is refused whole. The original reads on, out of step.
    if (!read(file, [](const char*, const char*, const Value&) {})) return false;
    return read(file, set);
}

bool load_tunables(const file::Registry& devices) {
    for (const Tunable& tunable : tunables()) {
        tunable.object->loaded = 0;
        tunable.object->set_defaults();
        tunable.object->ready = true;
    }
    StringId name;
    file::Device* const device = devices.split("system/tunables/tunables.bmtun", &name);
    file::FilePtr file;
    return device && device->open_file(name, &file) == file::Status::Ok && apply_balance(file->bytes());
}

}  // namespace msr::game

#include "game/tunables/balance_file.h"

#include <cstring>

#include "game/tunables/tunable.h"

namespace msr::game {
namespace {

constexpr size_t kHeader = 8;          // "MTUN" and the version, which the original doesn't look at
constexpr size_t kLongestText = 255;   // 0x001D1054 stops after 256 bytes, the closing zero among them

class Reader {
 public:
    explicit Reader(data::Bytes bytes) : bytes_(bytes) {}
    bool good() const { return good_; }

    template <class T> T take() {
        T value{};
        if (const uint8_t* from = next(sizeof value)) std::memcpy(&value, from, sizeof value);
        return value;
    }
    void skip(size_t size) { next(size); }
    const char* text() {
        const data::Bytes rest = bytes_.subspan(at_);
        const void* const end = rest.empty() ? nullptr : std::memchr(rest.data(), 0, rest.size());
        const size_t length = end ? static_cast<const uint8_t*>(end) - rest.data() : kLongestText + 1;
        if (length > kLongestText) good_ = false;
        const uint8_t* const from = next(length + 1);
        return from ? reinterpret_cast<const char*>(from) : "";
    }
    Value value(char letter) {
        switch (letter) {
            case 'f': return take<float>();
            case 'i': return take<int32_t>();
            case 'b': return take<uint8_t>() != 0;
            case 's': return text();
            case 'v': return take<Vector3>();
            default: good_ = false; return 0;
        }
    }

 private:
    const uint8_t* next(size_t size) {
        if (!good_ || size > bytes_.size() - at_) {
            good_ = false;
            return nullptr;
        }
        at_ += size;
        return bytes_.data() + at_ - size;
    }

    data::Bytes bytes_;
    size_t at_ = 0;
    bool good_ = true;
};

// Calls `found` with each value of the file. False as soon as something is wrong with it.
template <class Found> bool read(data::Bytes file, Found found) {
    Reader reader(file);
    reader.skip(kHeader);
    const auto classes = reader.take<int32_t>();
    for (int32_t c = 0; c < classes && reader.good(); ++c) {
        const char* const path = reader.text();
        const auto values = reader.take<int32_t>();
        for (int32_t v = 0; v < values && reader.good(); ++v) {
            const char* const field = reader.text();
            const Value value = reader.value(reader.take<char>());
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

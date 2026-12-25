#include "game/graphics/animation_tree_file.h"

#include <cstring>

#include "game/data/file_reader.h"
#include "game/file/devices.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/class_table.h"

namespace msr::game {

AnimationTreeFiles* g_animation_tree_files = nullptr;

namespace {

template <class List, class Read>
void read_list(data::FileReader& from, List& list, Read read) {
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) read(list.emplace_back());
}

}  // namespace

// FIX (A): a kind there isn't spoils the reader. The original goes on, out of step.
void TreeArguments::read(data::FileReader& from) {
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) {
        const StringId name(from.text());
        const char kind = from.take<char>();
        const uint32_t place = values.size();
        data::Bytes value;
        switch (kind) {
            case 'f': case 'i': value = from.bytes(4); break;
            case 'b': value = from.bytes(1); break;
            case 's': {
                const char* const text = from.text();
                value = data::Bytes(reinterpret_cast<const uint8_t*>(text), std::strlen(text) + 1);
                break;
            }
            case 'c': {
                const auto size = from.take<uint32_t>();
                value = from.bytes(size);
                values.write(&size, 4);
                break;
            }
            default: from.spoil();
        }
        if (!from.good()) return;
        values.write(value.data(), static_cast<uint32_t>(value.size()));
        entries.push_back({place, kind, name});
    }
}

void AnimationTreeFile::Part::read(data::FileReader& from) {
    name = StringId(from.text());
    type = StringId(from.text());
    arguments.read(from);
}

bool AnimationTreeFile::read(data::Bytes file) {
    if (file.size() < 8) return false;
    data::FileReader from(file, 8);
    read_list(from, nodes, [&](Part& node) {
        node.read(from);
        if (const CClass* const type = class_table().find(node.type)) animated += type->derives_from(&CAnimatedNode::s_class);
    });
    read_list(from, controls, [&](Part& control) { control.read(from); });
    read_list(from, hangs, [&](Hanging& hanging) {
        hanging.node = StringId(from.text());
        hanging.from = StringId(from.text());
    });
    root = StringId(from.text());
    return from.good();
}

AnimationTreeFiles::~AnimationTreeFiles() {
    for (auto* node = files_.first(); node; node = node->next) delete node->value;
}

std::string AnimationTreeFiles::name_in(const std::string& path) {
    const size_t slash = path.rfind('/'), start = slash == std::string::npos ? 0 : slash + 1, dot = path.rfind('.');
    return path.substr(start, dot == std::string::npos || dot < start ? std::string::npos : dot - start);
}

AnimationTreeFile* AnimationTreeFiles::use(const StringId& path) {
    const StringId name(name_in(path.c_str()).c_str());
    AnimationTreeFile* found = nullptr;
    if (const auto* const node = files_.find(name)) {
        found = node->value;
    } else {
        file::FilePtr file;
        if (!devices_->open_file(path.c_str(), &file)) return nullptr;
        auto made = std::make_unique<AnimationTreeFile>(name);
        if (!made->read(file->bytes())) return nullptr;
        found = made.release();
        files_.add(name, found);
    }
    ++found->uses;
    return found;
}

std::unique_ptr<AnimationTree> AnimationTreeFiles::make(const StringId& path) {
    const AnimationTreeFile* const file = use(path);
    return file ? std::make_unique<AnimationTree>(*file) : nullptr;
}

}  // namespace msr::game

// A tree's file (.bmsat, MSAT): which nodes there are, what bends joints on top, and what hangs on what. docs/animation-trees.md.
#pragma once
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "game/base/memory_stream.h"
#include "game/base/ordered_table.h"
#include "game/base/string_id.h"
#include "game/data/pack_files.h"

namespace msr::data { class FileReader; }
namespace msr::file { class Registry; }

namespace msr::game {

class AnimationTree;

// What a node is told, in the file's order. A name can be there more than once: a node has many joints.
struct TreeArguments {
    static constexpr uint32_t k3dsSize = 0x3C;
    struct Entry {
        static constexpr uint32_t k3dsSize = 0x0C;
        uint32_t place = 0;            // +0x00, among the values
        char kind = 0;                 // +0x04, 'f', 's', 'i', 'b' or 'c'
        StringId name;                 // +0x08
    };
    void read(data::FileReader& from);   // @ 0x002030F0

    std::vector<Entry> entries;        // +0x00
    MemoryStream values;               // +0x18
};

struct AnimationTreeFile {
    static constexpr uint32_t k3dsSize = 0x68;

    // A node or a control, and the class to make it of. Vtable 0x6E0BBC.
    struct Part {
        static constexpr uint32_t k3dsSize = 0x10;
        void read(data::FileReader& from);   // inline at 0x001F15C0
        StringId name;                       // +0x04
        StringId type;                       // +0x08
        TreeArguments arguments;             // +0x0C, a pointer in the original
    };
    struct Hanging {
        static constexpr uint32_t k3dsSize = 0x08;
        StringId node;                       // +0x00
        StringId from;                       // +0x04, the node it is a part of
    };

    explicit AnimationTreeFile(const StringId& name) : name(name) {}   // @ 0x001F1DF0
    AnimationTreeFile(const AnimationTreeFile&) = delete;
    // FIX (A): false for a damaged file. @ 0x001F15C0
    bool read(data::Bytes file);

    int32_t uses = 0;                  // +0x04; nothing ported takes one away
    StringId name;                     // +0x08, without folder and extension
    StringId root;                     // +0x0C, the node that all others hang on
    std::deque<Part> nodes;            // +0x10
    // +0x28 not kept, 4 bytes: how far someone has gone through the list
    std::deque<Part> controls;         // +0x2C, as `nodes` a list in the original
    // +0x44 not kept, 4 bytes: the same
    std::vector<Hanging> hangs;        // +0x48
    // +0x60 not kept, 4 bytes: the same
    uint32_t animated = 0;             // +0x64, how many of the nodes have an animation
};

// The one at *0x0076F24C, made at its first use.
class AnimationTreeFiles {
 public:
    static constexpr uint32_t k3dsSize = 0x30;

    explicit AnimationTreeFiles(const file::Registry& devices) : devices_(&devices) {}   // @ 0x001C69DC
    ~AnimationTreeFiles();
    AnimationTreeFiles(const AnimationTreeFiles&) = delete;
    AnimationTreeFiles& operator=(const AnimationTreeFiles&) = delete;

    // The file, read at its first use and kept, null when it can't be. Two of one name in two folders are the same. @ 0x001E1B40
    AnimationTreeFile* use(const StringId& path);
    // A tree of its own for one thing. The files must stay as long as it. @ 0x001C69A4
    std::unique_ptr<AnimationTree> make(const StringId& path);

    // A path's last part, up to its last dot. The middle one of three that 0x00190428 gives
    static std::string name_in(const std::string& path);

 private:
    const file::Registry* devices_;            // ours alone: where the files are
    OrderedTable<StringId, AnimationTreeFile*> files_{11};   // +0x00
};
extern AnimationTreeFiles* g_animation_tree_files;           // @ 0x0076F24C

}  // namespace msr::game

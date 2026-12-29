// A shader file of the game's, read for what it says of itself: names, ids and pixel settings. Its programs are left alone:
// ours are written by hand. docs/graphics.md, "The shader files".
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "game/graphics/pixel_settings.h"
#include "game/graphics/vertex_numbers.h"

namespace msr::game {

class ShaderFile {
 public:
    // `name`: the file's, without folder and ending. Null when it can't be read.
    static std::unique_ptr<ShaderFile> read(const std::string& name, std::vector<uint8_t> bytes);   // @ 0x0054FBB4
    ~ShaderFile();

    // The one of `program` (negative: the file's first choice) that `id` stands for, null when it has none.
    const ProgramNumber* number(uint32_t id, int program) const;   // @ 0x001D94CC, for the ids of a vertex program's numbers
    // The same by its name in the program itself, whether or not the file lists it.
    const ProgramNumber* number(const char* name, int program);    // @ 0x001E560C
    VertexProgram* program(int which);                             // in 0x001BDC8C
    uint32_t program_for(uint32_t wants) const;                    // @ 0x005DEEE8
    const std::string& name() const { return name_; }

 private:
    static constexpr uint32_t kIds = 333;
    struct Program {
        VertexProgram made;
        VertexShader shader;
        PixelSettings pixels;
        uint32_t names;                       // where in the file the vertex program says what is where
        std::map<std::string, ProgramNumber> by_name;   // those asked for
        std::vector<ProgramNumber> numbers;   // in the file's order; no name: the program doesn't have it
    };
    struct Choice {
        uint32_t mask, value, program;
    };
    ShaderFile() = default;
    bool read();

    std::string name_;
    std::vector<uint8_t> bytes_;
    std::vector<std::unique_ptr<Program>> programs_;   // the original's at 0xFF4
    std::vector<Choice> choices_;                      // the original's at 0xFF8
    uint32_t first_choice_ = 0;                        // the original's at 0xFF0
    uint32_t count_ = 0;                               // the original's at 0xFE4
    int32_t indices_[kIds];                            // the original's at 0x544
};

}  // namespace msr::game

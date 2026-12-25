// Our reader of a level's surroundings on what tests/graphics/surroundings_files.py sends: whether the list is a new one, a
// length and as many bytes. The answer is the same, with a text in it that says what the list has then, or "damaged".
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "game/graphics/surroundings_file.h"

using namespace msr;
using namespace msr::game;

namespace {

std::string said;

void say_words(const void* from, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t*>(from) + 4 * i, 4);
        char text[16];
        said.append(text, std::snprintf(text, sizeof text, " %x", word));
    }
}

void say_rows(const List<SurroundingsPreset::From>& rows) {
    for (const auto& row : rows) {
        said += std::string("\nfrom ") + row.m_name.c_str();
        say_words(&row.m_speed, 1);
    }
}
void say_rows(const List<SurroundingsPreset::FromBoth>& rows) {
    for (const auto& row : rows) {
        said += std::string("\nfrom ") + row.m_name.c_str();
        say_words(&row.m_speed, 1);
        say_words(&row.m_second_speed, 1);
    }
}

// Each block's words, by where its first member is, and its rows.
void say_preset(const SurroundingsPreset& p) {
    said += std::string("preset ") + p.m_name.c_str();
    const auto block = [](const float& first, size_t words, const auto& rows) {
        said += "\n";
        say_words(&first, words);
        say_rows(rows);
    };
    block(p.m_fog_speed, 7, p.m_fog_from);
    block(p.m_overall_speed, 5, p.m_overall_from);
    block(p.m_depth_speed, 5, p.m_depth_from);
    block(p.m_picture_speed, 7, p.m_picture_from);
    block(p.m_player_speed, 16, p.m_player_from);
    block(p.m_sky_speed, 8, p.m_corner_from);
    block(p.m_bloom_speed, 4, p.m_bloom_from);
    said += "\n";
}

}  // namespace

int main() {
    auto presets = std::make_unique<List<SurroundingsPreset>>();
    uint32_t head[2];
    while (std::fread(head, 4, 2, stdin) == 2) {
        if (head[0]) presets = std::make_unique<List<SurroundingsPreset>>();
        std::vector<uint8_t> data(head[1]);   // exactly as long, so that a sanitizer sees a read past the end
        if (std::fread(data.data(), 1, data.size(), stdin) != data.size()) return 1;
        said.clear();
        if (read_surroundings(data.data(), data.size(), presets.get()))
            for (const SurroundingsPreset& p : *presets) say_preset(p);
        else
            said = presets->size() ? "damaged, but not emptied\n" : "damaged\n";
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
}

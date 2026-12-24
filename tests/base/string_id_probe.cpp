// Runs the operations test_string_ids.py sends on eight ids and answers with the state of all of them. Built with the
// address and undefined-behavior sanitizers.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "game/base/string_id.h"

namespace {

bool read_all(void* out, size_t n) { return n == 0 || std::fread(out, 1, n, stdin) == n; }

uint32_t read_word() {
    uint32_t w = 0;
    if (!read_all(&w, 4)) std::exit(3);
    return w;
}

void write_word(uint32_t w) { std::fwrite(&w, 4, 1, stdout); }

}  // namespace

int main() {
    using msr::StringId;
    std::array<StringId, 8> ids;
    char kind = 0;
    while (read_all(&kind, 1)) {
        StringId& id = ids.at(read_word());
        const uint32_t other = read_word();
        std::string text(read_word(), '\0');
        if (!read_all(text.data(), text.size())) return 3;
        if (kind == 'm') id = StringId(text.c_str());
        if (kind == 'n') id = StringId(static_cast<const char*>(nullptr));
        if (kind == 'h') id = StringId(text, other);
        if (kind == 'a') id = ids.at(other);
        if (kind == 'c') {
            const StringId copy(ids.at(other));
            id = copy;
        }
        if (kind == 'e') id = StringId();
        if (kind == 'r') id.release();
        write_word(uint32_t(StringId::names()));
        for (const StringId& each : ids) {
            uint32_t same = 0;
            while (!(ids.at(same) == each)) ++same;
            const std::string now = each.c_str();
            write_word(each.released());
            write_word(each.empty());
            write_word(same);
            write_word(each.hash());
            write_word(uint32_t(each.uses()));
            write_word(uint32_t(now.size()));
            std::fwrite(now.data(), 1, now.size(), stdout);
        }
        std::fflush(stdout);
    }
    return 0;
}

// Runs the file container readers on what test_packs.py sends: a kind, the file and what to look up; answers in the same
// order. Built with the address and undefined-behavior sanitizers.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "game/base/string_id.h"
#include "game/data/pack_files.h"

namespace {

bool read_all(void* out, size_t n) { return std::fread(out, 1, n, stdin) == n; }

uint32_t read_word() {
    uint32_t w = 0;
    if (!read_all(&w, 4)) std::exit(3);
    return w;
}

std::vector<uint8_t> read_block() {
    std::vector<uint8_t> block(read_word());
    if (!block.empty() && !read_all(block.data(), block.size())) std::exit(3);
    return block;
}

void write_word(uint32_t w) { std::fwrite(&w, 4, 1, stdout); }

}  // namespace

int main() {
    char kind = 0;
    while (read_all(&kind, 1)) {
        const std::vector<uint8_t> file = read_block();
        const uint32_t count = read_word();
        msr::data::PackFile pack;
        msr::data::FileTable toc;
        msr::data::PackSets sets;
        const bool ok = kind == 'p' ? pack.open(file) : kind == 't' ? toc.open(file) : kind == 's' ? sets.open(file) : true;
        write_word(ok);
        write_word(uint32_t(kind == 'p' ? pack.size() : kind == 't' ? toc.size() : sets.size()));
        for (uint32_t i = 0; i < count; ++i) {
            if (kind == 'p') {
                const auto found = pack.find(read_word());
                write_word(found.has_value());
                write_word(found ? uint32_t(found->data() - file.data()) : 0);
                write_word(found ? uint32_t(found->size()) : 0);
            } else if (kind == 't') {
                const auto found = toc.size_of(read_word());
                write_word(found.has_value());
                write_word(found.value_or(0));
            } else {
                const std::vector<uint8_t> text = read_block();
                const std::string name(text.begin(), text.end());
                if (kind == 'h') {
                    write_word(msr::name_hash(name));
                    continue;
                }
                const std::vector<std::string>* packs = sets.find(name);
                write_word(packs ? 1 : 0);
                write_word(packs ? uint32_t(packs->size()) : 0);
                if (!packs) continue;
                for (const std::string& p : *packs) {
                    write_word(uint32_t(p.size()));
                    std::fwrite(p.data(), 1, p.size(), stdout);
                }
            }
        }
        std::fflush(stdout);
    }
    return 0;
}

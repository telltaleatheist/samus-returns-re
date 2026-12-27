// Blackboards written as the bytes of a file and read again, by ours alone: large ones, long texts, and files that are cut off or damaged, which
// must be refused without harm. test_saved_boards.py compares the undamaged with the original.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "game/data/file_reader.h"
#include "game/engine/blackboard.h"

using namespace msr;
using namespace msr::game;
using File = std::vector<uint8_t>;

namespace {
int failed = 0;
void check(bool good, const char* what) {
    if (!good) std::printf("FAIL: %s\n", what), ++failed;
}

std::mt19937 rng(209);
uint32_t drawn(uint32_t below) { return rng() % below; }

StringId name(const char* of, uint32_t number) { return StringId((of + std::to_string(number)).c_str()); }

void fill(Blackboard& board, uint32_t sections, uint32_t values) {
    for (uint32_t s = 0; s < sections; ++s) {
        const uint32_t id = name("section", s).hash();
        board.section(id);
        for (uint32_t v = 0; v < values; ++v) {
            const StringId called = name("value", v);
            switch (drawn(6)) {
                case 0: board.set(id, called, drawn(2) != 0); break;
                case 1: board.set(id, called, int32_t(rng())); break;
                case 2: board.set(id, called, float(rng()) / 7); break;
                case 3: board.set(id, called, String(std::string(drawn(256), 'a').c_str())); break;
                case 4: board.set(id, called, Vector3{1, float(v), -2}); break;
                default: board.set(id, called, std::span<const uint8_t>(File(drawn(400), uint8_t(v)))); break;
            }
        }
    }
}

File written(Blackboard& board, SectionPackage* package = nullptr) {
    MemoryStream to;
    board.write(package, to);
    return File(to.data(), to.data() + to.place());
}

bool reads(Blackboard& board, const File& file) {
    data::FileReader from(file);
    return board.read(from);
}

void whole() {
    for (const auto& [sections, values] : {std::pair{0u, 0u}, {1u, 0u}, {3u, 5u}, {40u, 60u}}) {
        Blackboard board, again;
        fill(board, sections, values);
        const File file = written(board);
        check(reads(again, file), "a file is read again");
        check(written(again) == file, "and is the same when it is written again");
    }
}

void packages() {
    Blackboard board, again;
    const uint32_t first = name("section", 0).hash();
    SectionPackage& one = board.add_package(StringId("one"), {&first, 1});
    SectionPackage& other = board.add_package(StringId("other"), {});
    board.set_default_package(StringId("other"));
    fill(board, 4, 3);
    const File file = written(board, &one);
    check(!one.changed && other.changed, "only the package that was written is unchanged");
    check(reads(again, file) && again.has_section(first) && !again.has_section(name("section", 1).hash()), "a package's file has its sections alone");
}

void long_texts() {
    Blackboard board, again;
    const uint32_t id = name("section", 0).hash();
    const StringId called("text"), behind("behind");
    board.set(id, called, String(std::string(300, 'x').c_str()));
    board.set(id, behind, int32_t(7));
    int32_t number = 0;
    String text;
    check(reads(again, written(board)) && again.get(id, behind, &number) && number == 7, "what follows a text that is too long is read");
    check(again.get(id, called, &text) && std::strlen(text.c_str()) == 255, "the text has what a file can hold");
}

// The original's way with a value whose kind was another: it writes over the ones behind it, here over a count.
void wrong_count() {
    Blackboard board, again;
    const uint32_t id = name("section", 0).hash();
    const StringId bytes("bytes");
    board.set(id, bytes, std::span<const uint8_t>(File(9, 1)));
    board.section(id).values.set(bytes, int32_t(0x7FFFFFFF));
    check(reads(again, written(board)), "bytes whose count is too large are written as far as they go");
}

void damaged() {
    Blackboard board;
    fill(board, 6, 9);
    const File file = written(board);
    for (size_t size = 0; size < file.size(); ++size) {
        Blackboard into;
        fill(into, 1, 2);
        const File before = written(into);
        // A copy of its own, so that a read past its end can be noticed.
        if (reads(into, File(file.begin(), file.begin() + long(size)))) check(false, "a file that is cut off is refused");
        if (written(into) != before) check(false, "and changes nothing");
    }
    uint32_t taken = 0;
    for (int i = 0; i < 20000; ++i) {
        File bad = file;
        for (uint32_t n = 0; n <= drawn(4); ++n) bad[drawn(2) ? drawn(uint32_t(bad.size())) : drawn(64)] = drawn(2) ? 0xFF : uint8_t(rng());
        Blackboard into;
        if (!reads(into, bad)) continue;
        ++taken;
        Blackboard again;
        check(reads(again, written(into)), "a damaged file that can be read can be written and read again");
    }
    check(taken && taken < 20000, "of the damaged files some are refused and some can be read");
    for (const uint32_t count : {1u, 0x7FFFFFFFu, 0xFFFFFFFFu}) {
        File huge(4);
        std::memcpy(huge.data(), &count, 4);
        Blackboard into;
        check(!reads(into, huge), "more sections than there are bytes are refused");
    }
}
}  // namespace

int main() {
    whole();
    packages();
    long_texts();
    wrong_count();
    damaged();
    if (!failed) std::puts("blackboards are written and read again, and damaged files are refused");
    return failed != 0;
}

// What our text table does where the original would read or write past its own (docs/texts.md).
#include <cstdio>
#include <string>
#include <vector>

#include "../file/printing_cartridge.h"
#include "game/file/pack_manager.h"
#include "game/text/texts.h"

using namespace msr;

namespace {
int checks = 0, failed = 0;
void check(bool good, const char* what) {
    ++checks;
    if (!good) std::printf("FAIL: %s\n", what), ++failed;
}

std::vector<uint8_t> file_of(const std::vector<std::pair<std::string, std::string>>& pairs) {
    std::vector<uint8_t> data(8);
    for (const auto& [key, text] : pairs) {
        data.insert(data.end(), key.c_str(), key.c_str() + key.size() + 1);
        for (size_t i = 0; i <= text.size(); ++i) {
            data.push_back(static_cast<uint8_t>(text.c_str()[i]));
            data.push_back(0);
        }
    }
    return data;
}
}  // namespace

int main() {
    Cartridge rom("rom:/"), save("data:/");
    const auto files = file::start_files(&rom, &save);
    text::Texts texts(&files->devices);
    const std::string path = "t.txt";

    // Cut off at every byte of its last pair: the first stays, and the last is there only when it is whole.
    const auto whole = file_of({{"A", "one"}, {"B", "two"}});
    const size_t second = file_of({{"A", "one"}}).size();
    for (size_t size = second; size <= whole.size(); ++size) {
        rom.files[path] = {"whole", {whole.begin(), whole.begin() + static_cast<ptrdiff_t>(size)}};
        texts.load(path.c_str(), false);
        check(texts.count() == (size == whole.size() ? 2u : 1u), "a pair that is cut off isn't there");
    }
    const std::string longest(5000, 'x');
    rom.files[path] = {"whole", file_of({{std::string(300, 'k'), longest}, {"B", "two"}})};
    texts.load(path.c_str(), false);
    check(texts.count() == 2, "long keys and texts are read whole");

    std::vector<std::pair<std::string, std::string>> lines;
    for (int i = 0; i < 1100; ++i)
        lines.push_back({"CREDIT_" + std::to_string(i), "line"});
    rom.files[path] = {"whole", file_of(lines)};
    texts.load(path.c_str(), false);
    check(texts.credits().size() == 1024, "the credits have room for 1024 lines");

    std::printf("texts: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}

// Our side of tests/text/text_requests.py. stdin: a request to a line, texts in hex; stdout: what each answers, then what is loaded.
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "../file/printing_cartridge.h"
#include "game/file/pack_manager.h"
#include "game/text/texts.h"

using namespace msr;

namespace {

bool hidden = false;   // for the player's own files: a text shows as its hash and length

std::string bytes_of(const std::string& hex) {
    std::string bytes;
    for (size_t i = 0; i + 1 < hex.size(); i += 2)
        bytes += static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16));
    return bytes;
}

std::string shown(const std::u16string& text) {
    std::string bytes, out;
    for (const char16_t c : text) {
        bytes += static_cast<char>(c & 0xFF);
        bytes += static_cast<char>(c >> 8);
    }
    char part[24];
    if (hidden) {
        std::snprintf(part, sizeof part, "%08x:%zu", name_hash(bytes), text.size());
        return part;
    }
    for (const char c : bytes) {
        std::snprintf(part, sizeof part, "%02x", static_cast<uint8_t>(c));
        out += part;
    }
    return out;
}

}  // namespace

int main() {
    std::unique_ptr<Cartridge> rom, save;
    std::unique_ptr<file::Files> files;
    std::unique_ptr<text::Texts> texts;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, one, more;
        words >> what >> one;
        if (what == "new") {
            texts.reset();
            files.reset();
            rom = std::make_unique<Cartridge>("rom:/");
            save = std::make_unique<Cartridge>("data:/");
            continue;
        }
        if (what == "file") {
            std::string name, kind;
            words >> name >> kind >> more;
            const std::string data = bytes_of(more);
            rom->files[name] = {kind, {data.begin(), data.end()}};
            continue;
        }
        if (what == "hide") {
            hidden = true;
        } else if (what == "boot") {
            files = file::start_files(rom.get(), save.get());
            std::printf("table %d\n", files->table_read);
            texts.reset();
        } else if (what == "texts") {
            texts = std::make_unique<text::Texts>(&files->devices);
        } else if (what == "start") {
            texts->start(std::stoi(one));
        } else if (what == "use") {
            texts->use(std::stoi(one));
        } else if (what == "load") {
            words >> more;
            texts->load(one.c_str(), more == "1");
        } else if (what == "find") {
            std::printf("text %s\n", shown(texts->find(StringId(bytes_of(one).c_str()))).c_str());
        } else if (what == "with_keys") {
            const std::string bytes = bytes_of(one);
            std::u16string text;
            for (size_t i = 0; i + 1 < bytes.size(); i += 2)
                text += static_cast<char16_t>(static_cast<uint8_t>(bytes[i]) | static_cast<uint8_t>(bytes[i + 1]) << 8);
            std::printf("text %s\n", shown(texts->with_keys(text)).c_str());
        }
        if (!texts)
            continue;
        std::printf("texts %zu language %u end %d\n", texts->count(), static_cast<unsigned>(texts->language()), texts->credits_end());
        for (const auto& credit : texts->credits())
            std::printf("credits %s %d%d%d\n", shown(credit.text).c_str(), credit.after_end, credit.title, credit.subtitle);
    }
    return 0;
}

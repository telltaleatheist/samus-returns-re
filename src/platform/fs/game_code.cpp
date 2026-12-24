#include "platform/fs/game_code.h"

#include <SDL3/SDL_stdinc.h>

#include "platform/fs/sha1.h"
#include "rekit/ds_dump.h"

namespace msr {
namespace {

// The USA release, version 0.
constexpr const char* kProduct = "CTR-P-A9AE";
constexpr uint64_t kTitle = 0x00040000001BB200;
constexpr uint64_t kCodeSize = 6754304;
constexpr const char* kCodeSha1 = "5ec9eb9b2c37b8a0ddfe89d80d0894a5bfdaa890";

std::string title_text(uint64_t title) {
    char text[17];
    SDL_snprintf(text, sizeof text, "%016" SDL_PRIX64, title);
    return text;
}

// The product code is whatever bytes the file holds: only what can be printed safely is shown.
std::string printable(const std::string& bytes) {
    std::string out;
    for (const char c : bytes)
        out += c >= ' ' && c <= '~' ? c : '?';
    return out;
}

}  // namespace

bool read_game_code(const std::string& path, std::vector<uint8_t>* code, Message* why) {
    code->clear();
    rekit::ds::Dump dump;
    std::string error;
    if (!dump.open(path, &error)) {
        *why = dump.encrypted() ? Message{"dump.encrypted", {{"file", path}}}
                                : Message{"dump.unreadable", {{"file", path}, {"detail", error}}};
        return false;
    }
    const rekit::ds::Info& info = dump.info();
    if (info.program_id != kTitle) {
        *why = {"dump.wrong_title",
                {{"file", path}, {"product", printable(info.product)}, {"region", info.region}, {"title", title_text(info.program_id)},
                 {"wanted_product", kProduct}, {"wanted_title", title_text(kTitle)}}};
        return false;
    }
    const rekit::ds::Dump::File* file = dump.find("exefs/code.bin");
    if (!file) {
        *why = {"dump.no_code", {{"file", path}}};
        return false;
    }
    if (file->size != kCodeSize) {
        *why = {"dump.wrong_code", {{"file", path}}};
        return false;
    }
    std::vector<uint8_t> bytes(kCodeSize);
    if (!dump.read(*file, 0, bytes.size(), bytes.data())) {
        *why = {"dump.no_code", {{"file", path}}};
        return false;
    }
    if (sha1_hex(bytes.data(), bytes.size()) != kCodeSha1) {
        *why = {"dump.wrong_code", {{"file", path}}};
        return false;
    }
    *code = std::move(bytes);
    return true;
}

}  // namespace msr

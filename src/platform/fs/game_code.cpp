#include "platform/fs/game_code.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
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

// Why the reader can't open it: no file to be read, none of a 3DS, or one of a 3DS that is damaged.
const char* refused_as(const std::string& path) {
    SDL_PathInfo what;
    SDL_IOStream* const file = SDL_GetPathInfo(path.c_str(), &what) && what.type == SDL_PATHTYPE_FILE ? SDL_IOFromFile(path.c_str(), "rb") : nullptr;
    if (!file) return "dump.no_file";
    uint8_t head[0x104] = {};
    const size_t count = SDL_ReadIO(file, head, sizeof head);
    const bool failed = count < sizeof head && SDL_GetIOStatus(file) == SDL_IO_STATUS_ERROR;
    SDL_CloseIO(file);
    if (failed) return "dump.no_file";
    const bool is_cartridge = SDL_memcmp(head + 0x100, "NCSD", 4) == 0 || SDL_memcmp(head + 0x100, "NCCH", 4) == 0;
    const bool is_download = head[0] == 0x20 && head[1] == 0x20 && head[2] == 0 && head[3] == 0;
    return is_cartridge || is_download ? "dump.unreadable" : "dump.not_3ds";
}

// The product code is the same but for its last letter, the region's, and the one that says how it was sold.
bool is_other_region(const std::string& product) {
    const std::string ours = kProduct;
    return product.size() >= ours.size() && product.compare(6, 3, ours, 6, 3) == 0 && product[9] != ours[9];
}

}  // namespace

bool read_game_code(const std::string& path, std::vector<uint8_t>* code, Message* why) {
    code->clear();
    rekit::ds::Dump dump;
    std::string error;
    if (!dump.open(path, &error)) {
        *why = {dump.encrypted() ? "dump.encrypted" : refused_as(path), {{"file", path}, {"detail", error}}};
        return false;
    }
    const rekit::ds::Info& info = dump.info();
    if (info.program_id != kTitle) {
        *why = {is_other_region(info.product) ? "dump.wrong_region" : "dump.wrong_title",
                {{"file", path}, {"product", printable(info.product)}, {"region", info.region}, {"detail", "title " + title_text(info.program_id) + ", not " + title_text(kTitle)}}};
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

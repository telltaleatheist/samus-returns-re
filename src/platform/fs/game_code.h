// The game's code (its ExeFS's code.bin, unpacked), read into memory from the player's own dump by the setup kit's 3DS
// reader and checked to be the release this program was made from. It is never written to disk. docs/game-code.md.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "platform/text/strings.h"

namespace msr {

// Reads and checks the dump at `path` (UTF-8). False, with the reason in `why` and `code` empty, for anything but a
// decrypted dump of the USA release, version 0.
bool read_game_code(const std::string& path, std::vector<uint8_t>* code, Message* why);

}  // namespace msr

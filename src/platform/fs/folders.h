// Where the program keeps what belongs to the player. docs/config.md, "The folder".
#pragma once
#include <string>

#include "platform/text/strings.h"

namespace msr {

// Finds the folder and makes it when it isn't there: `asked` (the --write-dir argument), else the MSR_WRITE_DIR
// environment variable, else the user's own folder for this program. With MSR_NO_USER_FOLDERS set, the last is refused:
// a test run that names no folder is an error, never a write among the player's files. Paths are UTF-8, and `out` ends
// with a separator. False with the reason in `why`.
bool find_write_folder(const std::string& asked, std::string* out, Message* why);

}  // namespace msr

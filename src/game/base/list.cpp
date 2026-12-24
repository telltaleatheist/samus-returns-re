#include "game/base/list.h"

#include <cstdio>
#include <cstdlib>

namespace msr {

void full_list(uint32_t room, const std::source_location& where) {
    std::fprintf(stderr, "A list with room for %u is full and may not grow: %s, line %u.\n", unsigned(room), where.function_name(), unsigned(where.line()));
    std::abort();
}

}  // namespace msr

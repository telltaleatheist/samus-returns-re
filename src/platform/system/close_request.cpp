#include "platform/system/close_request.h"

#include <atomic>

namespace msr {
namespace {

std::atomic<bool> g_requested = false;

}  // namespace

void request_close() {
    g_requested = true;
}

bool close_requested() {
    return g_requested;
}

}  // namespace msr

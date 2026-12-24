// Whether the program has been asked to close: by the player, the system, or the run's own end.
#pragma once

namespace msr {

void request_close();
bool close_requested();

}  // namespace msr

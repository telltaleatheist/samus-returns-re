// Files read and written whole.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace msr {

// On Windows a file or folder can't be moved, deleted or read while another program has it open, as a virus scanner has each new one for a moment.
// So there what fails is tried again, for a third of a second in all. Elsewhere it is tried once.
bool try_for_a_moment(const std::function<bool()>& it);

bool read_whole_file(const std::string& path, std::vector<uint8_t>* out);

// Written beside the file, flushed, and moved over it: a full disk or a crash leaves the old one whole.
bool write_whole_file(const std::string& path, const void* data, size_t size);

}  // namespace msr

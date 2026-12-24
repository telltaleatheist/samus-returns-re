// Files read and written whole.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace msr {

bool read_whole_file(const std::string& path, std::vector<uint8_t>* out);

// Written beside the file, flushed, and moved over it: a full disk or a crash leaves the old one whole.
bool write_whole_file(const std::string& path, const void* data, size_t size);

}  // namespace msr

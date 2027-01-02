// For the probes of what makes actors: a storage whose every file is that of an actor without parts.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "game/base/memory_stream.h"
#include "game/file/devices.h"

namespace {

struct Actors : msr::file::Storage {
    static std::vector<uint8_t> made(const std::string& path) {
        msr::MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const std::string& what) { to.write(what.c_str(), uint32_t(what.size() + 1)); };
        text("MSAD123"), text(path), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{0});
        put(int32_t{0}), put(int32_t{0});
        std::vector<uint8_t> data(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    msr::file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return *out = made(path), msr::file::Status::Ok; }
    msr::file::Status size(const std::string& path, uint64_t* out) override { return *out = made(path).size(), msr::file::Status::Ok; }
    msr::file::Status write(const std::string&, const uint8_t*, size_t) override { return msr::file::Status::NoSize; }
};

}  // namespace

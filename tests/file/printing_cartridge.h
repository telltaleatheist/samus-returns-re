// A made-up cartridge or save folder that says what is opened, for the programs that answer tests/file/device_requests.py and what is
// built on it.
#pragma once
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "game/file/storage.h"

namespace {

using msr::file::Status;
using msr::file::Storage;

struct Cartridge : Storage {
    struct Kept {
        std::string kind;
        std::vector<uint8_t> data;
    };
    explicit Cartridge(const char* prefix) : prefix_(prefix) {}
    std::map<std::string, Kept> files;
    Status read(const std::string& path, std::vector<uint8_t>* out) override {
        const Kept* const file = opened(path);
        if (!file || file->kind == "gone")
            return Status::NotFound;
        if (file->kind == "nosize")
            return Status::NoSize;
        if (file->kind != "whole")
            return Status::Failed;
        *out = file->data;
        return Status::Ok;
    }
    Status size(const std::string& path, uint64_t* out) override {
        const Kept* const file = opened(path);
        if (!file || file->kind == "nosize")
            return file ? Status::NoSize : Status::NotFound;
        *out = file->data.size();
        return Status::Ok;
    }
    Status write(const std::string&, const uint8_t*, size_t) override { return Status::NoSize; }

 private:
    const Kept* opened(const std::string& path) {
        std::printf("opens %s%s\n", prefix_, path.c_str());
        const auto it = files.find(path);
        return it == files.end() ? nullptr : &it->second;
    }
    const char* prefix_;
};

std::string shown(const std::string& name) { return name == "-" ? "" : name; }

}  // namespace

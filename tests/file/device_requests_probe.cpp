// Our file devices and pack manager (src/game/file) on the requests of tests/file/device_requests.py, which has the
// original's side. stdin: a command to a line, "-" for an empty name; stdout: what each answers, then what it leaves.
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "game/file/pack_manager.h"

using namespace msr;
using namespace msr::file;

namespace {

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

int main() {
    std::unique_ptr<Cartridge> rom, save;
    std::unique_ptr<Files> files;
    std::map<int, FilePtr> held;
    std::vector<std::string> names;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        const auto text = [&words] { std::string s; words >> s; return shown(s); };
        const auto number = [&words] { int n = 0; words >> n; return n; };
        if (what == "new") {
            held.clear();
            files.reset();
            names.clear();
            rom = std::make_unique<Cartridge>("rom:/");
            save = std::make_unique<Cartridge>("data:/");
            continue;
        }
        if (what == "file") {
            const std::string where = text(), name = text(), kind = text(), hex = text();
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2)
                data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            (where == "rom" ? rom : save)->files[name] = {kind, std::move(data)};
            continue;
        }
        if (what == "name") {
            names.push_back(text());
            continue;
        }
        if (what == "boot") {
            files = start_files(rom.get(), save.get());
            files->packs->on_forced = [] { std::printf("forced\n"); };
            std::printf("table %d\n", files->table_read);
        } else if (what == "open" || what == "info") {   // by path, through the registry
            const std::string path = text();
            if (what == "open") {
                const int slot = number();
                FilePtr file;
                const bool good = files->devices.open_file(path, &file);
                if (good)
                    held[slot] = std::move(file);
                std::printf("found %d\n", good);
            } else {
                Info info;
                info.exists = number();
                const bool good = files->devices.info(path, &info);
                std::printf("found %d %d %u\n", good, info.exists, info.size);
            }
        } else if (what == "ask" || what == "stat") {   // one device alone
            Device* const device = files->devices.find(StringId(text().c_str()));
            const StringId name(text().c_str());
            if (what == "ask") {
                const int slot = number();
                FilePtr file;
                std::printf("status %u\n", static_cast<uint32_t>(device->open_file(name, &file)));
                if (file)
                    held[slot] = std::move(file);
            } else {
                Info info;
                info.exists = number();
                const uint32_t status = static_cast<uint32_t>(device->info(name, &info));
                std::printf("status %u %d %u\n", status, info.exists, info.size);
            }
        } else if (what == "count" || what == "uncount") {   // opened with no file handed out; one use less, by name
            const std::string path = text();
            const bool good = what == "count" ? files->devices.open_file(path, nullptr) : files->devices.close_file(path, number());
            std::printf("found %d\n", good);
        } else if (what == "drop") {   // by one device alone
            Device* const device = files->devices.find(StringId(text().c_str()));
            const StringId name(text().c_str());
            const std::optional<Status> status = device->close_file(name, number());
            std::printf("status %u\n", status ? static_cast<uint32_t>(*status) : 2);
        } else if (what == "read") {
            std::printf("bytes ");
            for (const uint8_t b : held.at(number())->bytes())
                std::printf("%02x", b);
            std::printf("\n");
        } else if (what == "close") {
            held.erase(number());
        } else if (what == "mount") {
            std::printf("good %d\n", files->manager->mount(StringId(text().c_str())));
        } else if (what == "unmount") {
            const StringId pack(text().c_str());
            std::printf("gone %d\n", files->manager->unmount(pack, number()));
        } else if (what == "sweep") {
            files->manager->sweep();
        } else if (what == "lock") {
            const StringId pack(text().c_str());
            std::printf("there %d\n", files->manager->lock(pack, number()));
        } else if (what == "mounted") {
            std::printf("there %d\n", files->manager->is_mounted(StringId(text().c_str())));
        } else if (what == "request") {
            const StringId pack(text().c_str());
            const int done = number();
            files->manager->request(pack, done ? std::function<void()>([done] { std::printf("done %d\n", done); }) : nullptr);
        } else if (what == "serve") {
            std::printf("good %d\n", files->manager->serve());
        } else if (what == "shut" || what == "start") {
            Device* const device = files->devices.find(StringId(text().c_str()));
            if (what == "shut")
                device->close();
            else
                std::printf("good %d\n", device->open());
            std::printf("open %d\n", device->is_open());
        } else if (what == "set") {
            const std::vector<std::string>* const packs = files->manager->sets().find(text());
            std::printf("set %d", packs != nullptr);
            for (const std::string& pack : packs ? *packs : std::vector<std::string>())
                std::printf(" %s", pack.c_str());
            std::printf("\n");
        }
        for (const auto& pack : files->packs->packs())
            std::printf("pack %s %d %d %d\n", pack->name.c_str(), pack->mounts, pack->open_files, pack->locked);
        const auto* const binaries = static_cast<BinariesDevice*>(files->devices.find(StringId("binaries")));
        for (const std::string& name : names)
            if (const int uses = binaries->uses(StringId(name.c_str())))
                std::printf("uses %s %d\n", name.c_str(), uses);
    }
    return 0;
}

// The file devices, mounting and the save folder on made-up files: what ours does on a PC, and the few rules that are easiest
// to read here. tests/file/device_requests.py runs the same devices beside the original's.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>

#ifndef _WIN32
#include <sys/resource.h>

#include <csignal>
#endif

#include "game/file/pack_manager.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::file;

namespace {

int failed = 0, checks = 0;
#define CHECK(x) (++checks, (x) ? void() : void((++failed, std::printf("FAIL line %d: %s\n", __LINE__, #x))))

using Data = std::vector<uint8_t>;
Data text(const std::string& s) { return Data(s.begin(), s.end()); }
void word(Data* out, uint32_t w) {
    for (int i = 0; i < 4; ++i)
        out->push_back(uint8_t(w >> (8 * i)));
}

Data make_pack(const std::map<std::string, std::string>& files) {
    Data out;
    word(&out, 0), word(&out, 0), word(&out, uint32_t(files.size()));
    uint32_t at = uint32_t(12 + 12 * files.size());
    for (const auto& [name, data] : files)
        word(&out, name_hash(name)), word(&out, at), word(&out, at += uint32_t(data.size()));
    for (const auto& [name, data] : files)
        out.insert(out.end(), data.begin(), data.end());
    return out;
}

struct Memory : Storage {
    std::map<std::string, Data> files;
    std::vector<std::string> asked;
    Status broken = Status::Ok;
    Status read(const std::string& path, Data* out) override {
        asked.push_back(path);
        if (broken != Status::Ok)
            return broken;
        const auto it = files.find(path);
        if (it == files.end())
            return Status::NotFound;
        *out = it->second;
        return Status::Ok;
    }
    Status size(const std::string& path, uint64_t* out) override {
        const auto it = files.find(path);
        if (it == files.end())
            return Status::NotFound;
        *out = it->second.size();
        return Status::Ok;
    }
    Status write(const std::string&, const uint8_t*, size_t) override { return Status::NoSize; }
};

std::string read(Device* device, const char* name) {
    FilePtr f;
    const Status s = device->open_file(StringId(name), &f);
    return s == Status::Ok ? std::string(f->bytes().begin(), f->bytes().end()) : "status " + std::to_string(uint32_t(s));
}

void devices() {
    Memory rom, save;
    rom.files = {{"packs/system/system.pkg", make_pack({{"both", "from system"}, {"s", "S"}, {"unlisted", "x"}})},
                 {"a.pkg", make_pack({{"both", "from a"}, {"a", "A"}})},
                 {"b.pkg", make_pack({{"both", "from b"}, {"a", "A of b"}})},
                 {"bad.pkg", text("cut")},
                 {"both", text("loose")}, {"loose", text("L")}, {"nothing", {}}};
    Data toc;
    word(&toc, 6);
    for (const char* name : {"both", "s", "a", "loose", "gone", "nothing"})
        word(&toc, name_hash(name)), word(&toc, 77);
    rom.files["system/files.toc"] = toc;
    const auto files = start_files(&rom, &save);
    CHECK(files->table_read && files->system_mounted && !files->sets_read);
    CHECK((rom.asked == std::vector<std::string>{"system/files.toc", "packs/system/system.pkg",
                                                  "packs/system/system_discardables.pkg", "system/pkg/pack_sets.bpsi"}));
    Device* const all = files->devices.default_device();
    CHECK(all == files->devices.find(StringId("binaries")));
    CHECK(files->devices.save_device() == files->devices.find(StringId("savedata")));

    CHECK(read(all, "both") == "from system");   // packs before loose files
    CHECK(read(all, "loose") == "L");
    CHECK(read(all, "unlisted") == "status 1");  // files.toc decides, though a pack has it
    CHECK(read(all, "gone") == "status 1");
    Info info;
    CHECK(all->info(StringId("gone"), &info) == Status::Ok && info.exists && info.size == 77);   // the table's word
    CHECK(all->info(StringId("unlisted"), &info) == Status::NotFound);
    Device* const loose = files->devices.find(StringId("rom"));
    CHECK(loose->info(StringId("nothing"), &info) == Status::Ok && !info.exists);
    CHECK(loose->info(StringId("not there"), &info) == Status::Ok && !info.exists);

    StringId name;
    CHECK(files->devices.split("rom:/x:y", &name) == loose && !std::strcmp(name.c_str(), "/x:y"));
    CHECK(files->devices.split("x", &name) == all && !std::strcmp(name.c_str(), "x"));
    CHECK(files->devices.split(":x", &name) == all && !std::strcmp(name.c_str(), "x"));
    CHECK(files->devices.split("nowhere:x", &name) == nullptr);

    rom.broken = Status::Failed;   // an error ends the search and is passed on
    CHECK(read(all, "loose") == "status 2147483647");
    rom.broken = Status::Ok;
}

void mounting() {
    Memory rom, save;
    rom.files = {{"a.pkg", make_pack({{"f", "from a"}, {"only a", "1"}})}, {"b.pkg", make_pack({{"f", "from b"}})},
                 {"bad.pkg", text("cut")}};
    const auto files = start_files(&rom, &save);
    PackDevice& packs = *files->packs;
    PackManager& manager = *files->manager;
    const StringId a("a.pkg"), b("b.pkg"), f("f");
    CHECK(manager.mount(a) && manager.mount(b) && manager.mount(a));
    CHECK(packs.packs().size() == 2 && packs.find_pack(a)->mounts == 2);   // mounted once, counted twice, in its place
    CHECK(read(&packs, "f") == "from a");
    CHECK(manager.lock(a, true) && read(&packs, "f") == "from b");
    CHECK(manager.lock(a, false) && !manager.lock(StringId("c.pkg"), true));
    CHECK(!manager.mount(StringId("c.pkg")) && manager.mount(StringId("bad.pkg")));   // damaged: mounted, empty

    FilePtr held;
    CHECK(packs.open_file(f, &held) == Status::Ok && packs.find_pack(a)->open_files == 1);
    CHECK(!manager.unmount(a, false) && !manager.unmount(a, false));   // counted to 0, kept for its open file
    CHECK(read(&packs, "f") == "from b" && manager.is_mounted(a));
    manager.sweep();
    CHECK(manager.is_mounted(a));
    held.reset();
    CHECK(manager.is_mounted(a) && packs.find_pack(a)->open_files == 0);   // closing doesn't unmount
    manager.sweep();
    CHECK(!manager.is_mounted(a) && manager.is_mounted(b));

    int told = 0;
    packs.on_forced = [&told] { ++told; };
    CHECK(packs.open_file(f, &held) == Status::Ok && manager.unmount(b, true) && told == 1);
    CHECK(held->bytes().size() == 6 && !std::memcmp(held->bytes().data(), "from b", 6));   // its bytes outlive the pack
    held.reset();

    std::vector<int> order;
    manager.request(a, [&] { order.push_back(1); });
    manager.request(StringId("c.pkg"), [&] { order.push_back(2); });
    manager.request(StringId(), [&] { order.push_back(3); });   // no pack: only its callback
    CHECK(!manager.serve() && (order == std::vector<int>{1, 2, 3}) && manager.is_mounted(a));
    CHECK(manager.serve());
    for (int i = 0; i < 130; ++i)
        manager.request(StringId(), [&, i] { order.push_back(i); });
    order.clear();
    manager.serve();
    CHECK(order.size() == 130 && order[0] == 128 && order[1] == 129 && order[2] == 2 && order[128] == 128);
    packs.close();
    CHECK(packs.packs().empty() && !packs.is_open());
}

void sharing() {
    Memory rom, save;
    rom.files = {{"x", text("X")}};
    const auto files = start_files(&rom, &save);   // no files.toc: every name is asked for
    auto* const all = static_cast<BinariesDevice*>(files->devices.default_device());
    const StringId x("x");
    FilePtr one, two;
    rom.asked.clear();
    CHECK(all->open_file(x, &one) == Status::Ok && all->open_file(x, &two) == Status::Ok);
    CHECK(rom.asked.size() == 1 && all->uses(x) == 2 && one->bytes().data() == two->bytes().data());
    one.reset();
    CHECK(all->uses(x) == 0 && two->bytes().size() == 1);   // closed for both; the other's bytes stay
    CHECK(all->open_file(x, &one) == Status::Ok && rom.asked.size() == 2);
    two.reset();
    CHECK(all->uses(x) == 1);   // and its own close does nothing to the file opened since
    CHECK(all->open_file(x, nullptr) == Status::Ok && all->close_file(x, false) == Status::Ok && all->uses(x) == 1);
    CHECK(all->open_file(x, &two) == Status::Ok);
    all->close();
    CHECK(all->uses(x) == 0 && two->bytes().size() == 1);
    CHECK(all->open_file(x, &one) == Status::Ok);
    two.reset();
    CHECK(all->uses(x) == 1);   // an old hold doesn't count down the new file
}

void saves(const std::filesystem::path& scratch) {
    namespace fs = std::filesystem;
    const std::u8string u = (scratch / u8"player é" / "").u8string();
    const std::string folder(u.begin(), u.end());
    const fs::path at = scratch / u8"player é";
    Memory rom;
    const auto save = open_save_files(folder);
    const auto files = start_files(&rom, save.get());
    Device* const device = files->devices.save_device();
    const auto write = [device](const char* name, const std::string& s) {
        const Data d = text(s);
        return device->write(StringId(name), d);
    };
    CHECK(read(device, "p/one.bin") == "status 1");
    CHECK(write("p/one.bin", "first") == Status::Ok && read(device, "p/one.bin") == "first");
    CHECK(write("p/one.bin", "second") == Status::Ok && read(device, "p/one.bin") == "second");
    CHECK(!fs::exists(at / "p/one.bin.new"));
    for (const char* bad : {"../out", "p/../../out", "/out", "p//x", "c:out", "p\\..\\out", ".", ""}) {
        CHECK(write(bad, "x") != Status::Ok);
        CHECK(read(device, bad) == "status 1");
    }
    CHECK(!fs::exists(scratch / "out"));
    // The new copy can't be written (a folder is in its place): the save stays as it was.
    fs::create_directories(at / "p/one.bin.new/in the way");
    CHECK(write("p/one.bin", "third") == Status::NoSize && read(device, "p/one.bin") == "second");
    fs::remove_all(at / "p/one.bin.new");
#ifndef _WIN32
    // A write that stops part of the way, as on a full disk.
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit before{};
    getrlimit(RLIMIT_FSIZE, &before);
    rlimit small = before;
    small.rlim_cur = 1000;
    setrlimit(RLIMIT_FSIZE, &small);
    const Status stopped = *write("p/one.bin", std::string(100000, 'z'));
    setrlimit(RLIMIT_FSIZE, &before);
    CHECK(stopped == Status::NoSize && read(device, "p/one.bin") == "second" && !fs::exists(at / "p/one.bin.new"));
#endif
    std::ofstream(at / "file") << "x";
    CHECK(write("file/under", "x") == Status::Failed);
    const Data d = text("x");
    CHECK(files->devices.default_device()->write(StringId("x"), d) == Status::NoSize);   // rom can't be written
}

}  // namespace

int main() {
    devices();
    mounting();
    sharing();
    std::random_device seed;
    const std::filesystem::path scratch = std::filesystem::temp_directory_path() / ("msr_files_" + std::to_string(seed()));
    std::filesystem::create_directories(scratch);
    saves(scratch);
    std::filesystem::remove_all(scratch);
    std::printf("%d checks, %d failed\n", checks, failed);
    return failed != 0;
}

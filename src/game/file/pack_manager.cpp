#include "game/file/pack_manager.h"

#include <utility>

namespace msr::file {

bool PackManager::read_sets(Device* from, const StringId& file) {
    FilePtr sets;
    return from->open_file(file, &sets) == Status::Ok && sets_.open(sets->bytes());
}

void PackManager::request(const StringId& pack, std::function<void()> done) {
    Request& slot = ring_[next_];
    next_ = (next_ + 1) % ring_.size();
    ++waiting_;
    slot.pack = pack;
    slot.done = std::move(done);
}

bool PackManager::serve() {
    bool good = true;
    while (waiting_ != 0) {
        const Request now = ring_[first_];   // a copy: `done` may ask for more
        first_ = (first_ + 1) % ring_.size();
        --waiting_;
        if (!now.pack.empty())
            good = packs_->mount(now.pack) && good;
        if (now.done)
            now.done();
    }
    return good;
}

bool PackManager::mount(const StringId& pack) { return packs_->mount(pack); }
bool PackManager::unmount(const StringId& pack, bool force) { return packs_->unmount(pack, force); }

bool PackManager::lock(const StringId& pack, bool locked) {
    Pack* const found = packs_->find_pack(pack);
    if (found)
        found->locked = locked;
    return found != nullptr;
}

bool PackManager::is_mounted(const StringId& pack) const { return packs_->find_pack(pack) != nullptr; }

std::unique_ptr<Files> start_files(Storage* rom_files, Storage* save_files) {
    auto files = std::make_unique<Files>();
    Registry& devices = files->devices;
    Device* const rom = devices.add(std::make_unique<StorageDevice>(StringId("rom"), rom_files));
    devices.add(std::make_unique<StorageDevice>(StringId("savedata"), save_files));
    auto packs = std::make_unique<PackDevice>(StringId("packs"), rom);
    files->packs = packs.get();
    devices.add(std::move(packs));
    auto queue = std::make_unique<QueueDevice>(StringId("binaries_queue"));
    queue->add(files->packs);
    queue->add(rom);
    Device* const below = devices.add(std::move(queue));
    auto made = std::make_unique<BinariesDevice>(StringId("binaries"), below);
    BinariesDevice* const binaries = made.get();
    devices.add(std::move(made));
    devices.set_default(StringId("binaries"));
    devices.set_save(StringId("savedata"));
    devices.open_all();
    files->manager = std::make_unique<PackManager>(files->packs);
    files->table_read = binaries->read_table(StringId("system/files.toc"));
    files->system_mounted = files->packs->mount(StringId("packs/system/system.pkg"));
    files->packs->mount(StringId("packs/system/system_discardables.pkg"));
    files->sets_read = files->manager->read_sets(rom, StringId("system/pkg/pack_sets.bpsi"));
    return files;
}

}  // namespace msr::file

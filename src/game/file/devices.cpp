#include "game/file/devices.h"

#include <algorithm>
#include <utility>

namespace msr::file {
namespace {

class LoadedFile : public File {
 public:
    explicit LoadedFile(std::vector<uint8_t> data) : data_(std::move(data)) {}
    Bytes bytes() const override { return data_; }

 private:
    std::vector<uint8_t> data_;
};

// A file inside a pack (0x51F7A8). Closing it counts down the pack it came from (0x51F7D4, 0x51FACC).
class PackedFile : public File {
 public:
    PackedFile(const std::shared_ptr<Pack>& pack, Bytes bytes) : pack_(pack), memory_(pack->file), bytes_(bytes) {}
    ~PackedFile() override {
        if (const std::shared_ptr<Pack> pack = pack_.lock())
            --pack->open_files;
    }
    Bytes bytes() const override { return bytes_; }

 private:
    // FIX (A): after a forced unmount the original's file points at a pack and bytes that were freed.
    std::weak_ptr<Pack> pack_;
    std::shared_ptr<const FilePtr> memory_;
    Bytes bytes_;
};

}  // namespace

Status StorageDevice::info(const StringId& file, Info* out) {
    out->exists = false;
    uint64_t size = 0;
    if (*file.c_str() && storage_->size(file.c_str(), &size) == Status::Ok && size > 0) {
        out->exists = true;
        out->size = uint32_t(size);
    }
    return Status::Ok;   // also for a file that isn't there
}

Status StorageDevice::open_file(const StringId& file, FilePtr* out) {
    std::vector<uint8_t> data;
    const Status status = storage_->read(file.c_str(), &data);
    if (status == Status::Ok)
        *out = std::make_unique<LoadedFile>(std::move(data));
    return status;
}

std::optional<Status> StorageDevice::write(const StringId& file, Bytes data) {
    return storage_->write(file.c_str(), data.data(), data.size());
}

bool PackDevice::open() {
    open_ = below_->is_open() || below_->open();
    return true;
}

void PackDevice::close() {
    while (!packs_.empty() && unmount(StringId(packs_.back()->name), true)) {}
    open_ = false;
}

std::shared_ptr<Pack> PackDevice::pack_with(uint32_t hash) const {
    for (const auto& pack : packs_) {
        if (!pack->locked && pack->mounts != 0 && pack->table.find(hash))
            return pack;
    }
    return nullptr;
}

Status PackDevice::info(const StringId& file, Info* out) {
    const std::shared_ptr<Pack> pack = pack_with(file.hash());
    if (!pack)
        return Status::NotFound;
    out->exists = true;
    out->size = uint32_t(pack->table.find(file.hash())->size());
    return Status::Ok;
}

Status PackDevice::open_file(const StringId& file, FilePtr* out) {
    const std::shared_ptr<Pack> pack = pack_with(file.hash());
    if (!pack)
        return Status::NotFound;
    *out = std::make_unique<PackedFile>(pack, *pack->table.find(file.hash()));
    ++pack->open_files;
    return Status::Ok;
}

Pack* PackDevice::find_pack(const StringId& name) {
    for (const auto& pack : packs_) {
        if (pack->name == name)
            return pack.get();
    }
    return nullptr;
}

bool PackDevice::mount(const StringId& name) {
    Pack* pack = find_pack(name);
    if (!pack) {
        FilePtr file;
        if (below_->open_file(name, &file) != Status::Ok)
            return false;
        auto fresh = std::make_shared<Pack>();
        fresh->name = name;
        fresh->file = std::make_shared<const FilePtr>(std::move(file));
        fresh->table.open((*fresh->file)->bytes());   // a damaged pack is mounted all the same, with nothing in it
        packs_.push_back(std::move(fresh));
        pack = packs_.back().get();
    }
    ++pack->mounts;
    return true;
}

bool PackDevice::unmount(const StringId& name, bool force) {
    Pack* pack = find_pack(name);
    if (!pack)
        return false;
    if (pack->mounts != 0)
        --pack->mounts;
    if (force && pack->open_files > 0 && on_forced)
        on_forced();
    if (!force && (pack->mounts != 0 || pack->open_files >= 1))
        return false;
    std::erase_if(packs_, [pack](const auto& each) { return each.get() == pack; });
    return true;
}

void PackDevice::sweep() {
    std::erase_if(packs_, [](const auto& pack) { return pack->mounts == 0 && pack->open_files < 1; });
}

bool QueueDevice::open() {
    return std::all_of(devices_.begin(), devices_.end(), [](Device* d) { return d->is_open() || d->open(); });
}

void QueueDevice::close() {
    for (Device* device : devices_)
        device->close();
}

bool QueueDevice::is_open() const {
    return std::all_of(devices_.begin(), devices_.end(), [](const Device* d) { return d->is_open(); });
}

Status QueueDevice::info(const StringId& file, Info* out) {
    Status status = Status::NotFound;
    for (size_t i = 0; i < devices_.size() && status == Status::NotFound; ++i)
        status = devices_[i]->info(file, out);
    return status;
}

Status QueueDevice::open_file(const StringId& file, FilePtr* out) {
    Status status = Status::NotFound;
    for (size_t i = 0; i < devices_.size() && status == Status::NotFound; ++i)
        status = devices_[i]->open_file(file, out);
    return status;
}

std::optional<Status> QueueDevice::write(const StringId& file, Bytes data) {
    std::optional<Status> status;
    for (size_t i = 0; i < devices_.size() && !status; ++i)
        status = devices_[i]->write(file, data);
    return status;
}

// One user's hold on a shared open file (0x51FF44).
class BinariesDevice::Handle : public File {
 public:
    Handle(std::shared_ptr<Open> files, uint32_t hash, std::shared_ptr<Shared> shared)
        : files_(std::move(files)), hash_(hash), shared_(std::move(shared)) {}
    ~Handle() override {   // 0x51F4C8, 0x51E010
        const auto it = files_->find(hash_);
        // FIX (A): after the device was closed the original looks up a file that is gone.
        if (it != files_->end() && it->second == shared_ && --shared_->uses == 0)
            files_->erase(it);
    }
    Bytes bytes() const override { return shared_->file->bytes(); }

 private:
    std::shared_ptr<Open> files_;
    uint32_t hash_;
    std::shared_ptr<Shared> shared_;
};

void BinariesDevice::close() { files_->clear(); }

Status BinariesDevice::info(const StringId& file, Info* out) {
    if (!have_table_)
        return below_->info(file, out);
    const std::optional<uint32_t> size = table_.size_of(file.hash());
    if (!size)
        return Status::NotFound;
    out->exists = true;
    out->size = *size;
    return Status::Ok;
}

Status BinariesDevice::open_file(const StringId& file, FilePtr* out) {
    const auto it = files_->find(file.hash());
    std::shared_ptr<Shared> shared = it == files_->end() ? nullptr : it->second;
    if (!shared) {
        if (have_table_ && !table_.size_of(file.hash()))
            return Status::NotFound;
        shared = std::make_shared<Shared>();
        const Status status = below_->open_file(file, &shared->file);
        if (status != Status::Ok)
            return status;
        files_->emplace(file.hash(), shared);
    }
    ++shared->uses;
    *out = std::make_unique<Handle>(files_, file.hash(), shared);
    return Status::Ok;
}

bool BinariesDevice::read_table(const StringId& file) {
    FilePtr table;
    if (below_->open_file(file, &table) != Status::Ok)
        return false;
    return have_table_ = table_.open(table->bytes());
}

int BinariesDevice::uses(const StringId& file) const {
    const auto it = files_->find(file.hash());
    return it == files_->end() ? 0 : it->second->uses;
}

Device* Registry::add(std::unique_ptr<Device> device) {
    devices_.push_back(std::move(device));
    return devices_.back().get();
}

Device* Registry::find(const StringId& name) const {
    // The newest of two with one name, as at the front of the original's hash chain.
    const auto it = std::find_if(devices_.rbegin(), devices_.rend(), [&](const auto& d) { return d->name() == name; });
    return it == devices_.rend() ? nullptr : it->get();
}

bool Registry::set_default(const StringId& name) {
    Device* const device = find(name);
    if (device)
        default_ = device;
    return device != nullptr;
}

bool Registry::set_save(const StringId& name) {
    Device* const device = find(name);
    if (device)
        save_ = device;
    return device != nullptr;
}

void Registry::open_all() {
    for (const auto& device : devices_) {
        if (!device->is_open())
            device->open();
    }
}

Device* Registry::split(const std::string& path, StringId* file) const {
    const size_t colon = path.find(':');
    const bool named = colon != std::string::npos && colon != 0;
    *file = StringId(path.c_str() + (colon == std::string::npos ? 0 : colon + 1));
    return named ? find(StringId(path.substr(0, colon).c_str())) : default_;
}

}  // namespace msr::file

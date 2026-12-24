// The game's file devices: every file after start-up is opened through them. docs/packs.md, "The devices".
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "game/base/string_id.h"
#include "game/data/pack_files.h"
#include "game/file/storage.h"

namespace msr::file {

using data::Bytes;

// An open file. Destroying it closes it.
class File {
 public:
    virtual ~File() = default;
    virtual Bytes bytes() const = 0;
    virtual void close() {}   // lets go of what it was opened in, once; the bytes stay as long as this object
};
using FilePtr = std::unique_ptr<File>;

struct Info {
    bool exists = false;
    uint32_t size = 0;   // the original can be asked for three more fields and always answers 0 for them
};

class Device {
 public:
    explicit Device(const StringId& name) : name_(name) {}
    virtual ~Device() = default;
    const StringId& name() const { return name_; }
    virtual bool open() = 0;                                              // +0x0C
    virtual void close() = 0;                                             // +0x10
    virtual bool is_open() const = 0;                                     // +0x14
    virtual Status info(const StringId& file, Info* out) = 0;             // +0x18
    virtual Status open_file(const StringId& file, FilePtr* out) = 0;     // +0x1C
    // One use of an open file less, by name; with `force` it is closed for every other user too. None: can't (2).
    virtual std::optional<Status> close_file(const StringId&, bool /*force*/) { return std::nullopt; }   // +0x20
    virtual std::vector<std::string> files(const std::string& /*folder*/) { return {}; }   // +0x30, their names alone
    virtual std::optional<Status> write(const StringId&, Bytes) { return std::nullopt; }   // +0x40; none: can't (2)

 private:
    StringId name_;
};

// rom and savedata (0x1285E4, vtable 0x6E6AEC).
class StorageDevice : public Device {
 public:
    StorageDevice(const StringId& name, Storage* storage) : Device(name), storage_(storage) {}
    bool open() override { return open_ = true; }                         // 0x5209C0
    void close() override { open_ = false; }                              // 0x5209B4
    bool is_open() const override { return open_; }                       // 0x5209D4
    Status info(const StringId& file, Info* out) override;                // 0x52008C
    Status open_file(const StringId& file, FilePtr* out) override;        // 0x5209DC
    std::vector<std::string> files(const std::string& folder) override { return storage_->files(folder); }
    std::optional<Status> write(const StringId& file, Bytes data) override;   // 0x520A68

 private:
    Storage* storage_;
    bool open_ = false;
};

// A mounted pack (0x16D89C).
struct Pack {
    StringId name;
    std::shared_ptr<const FilePtr> file;   // shared with the files open inside it
    data::PackFile table;
    int mounts = 0;       // +0x04
    int open_files = 0;   // +0x7C
    bool locked = false;  // +0x78
};

// packs (0x128500, vtable 0x6E6A44).
class PackDevice : public Device {
 public:
    PackDevice(const StringId& name, Device* below) : Device(name), below_(below) {}
    bool open() override;                                                 // 0x51FCA4
    void close() override;                                                // 0x51FBB4
    bool is_open() const override { return open_; }                       // 0x51FCEC
    Status info(const StringId& file, Info* out) override;                // 0x51F898
    Status open_file(const StringId& file, FilePtr* out) override;        // 0x51FCF4; `out` may be null: only counted
    std::optional<Status> close_file(const StringId& file, bool force) override;   // 0x51F81C

    bool mount(const StringId& name);                                     // 0x16D6E4
    bool unmount(const StringId& name, bool force);                       // 0x16D2B4; true when the pack is gone
    void sweep();                                                         // 0x16D428
    Pack* find_pack(const StringId& name);                                // 0x190390
    const std::vector<std::shared_ptr<Pack>>& packs() const { return packs_; }   // in mount order
    std::function<void()> on_forced;   // +0x34: a pack with open files is being thrown out

 private:
    std::shared_ptr<Pack> pack_with(uint32_t hash, bool any = false) const;   // 0x51F91C; any: locked and unmounted ones too
    Device* below_;
    bool open_ = false;
    std::vector<std::shared_ptr<Pack>> packs_;
};

// binaries_queue (0x127E10, vtable 0x6E6938): asks each device in turn while the answer is "not found".
class QueueDevice : public Device {
 public:
    using Device::Device;
    void add(Device* device) { devices_.push_back(device); }              // 0x127DA0
    bool open() override;                                                 // 0x51E8C0
    void close() override;                                                // 0x51E890
    bool is_open() const override;                                        // 0x51E918
    Status info(const StringId& file, Info* out) override;                // 0x51E780
    Status open_file(const StringId& file, FilePtr* out) override;        // 0x51E954
    std::optional<Status> close_file(const StringId& file, bool force) override;   // 0x51E734
    std::optional<Status> write(const StringId& file, Bytes data) override;   // 0x51E9D0

 private:
    std::vector<Device*> devices_;
};

// binaries (0x128498, vtable 0x6E69C8): the open files, shared by hash, and files.toc. Closing one of the FilePtrs of a
// shared file closes it for all of them: docs/packs.md, "Closing a file".
class BinariesDevice : public Device {
 public:
    BinariesDevice(const StringId& name, Device* below) : Device(name), below_(below) {}
    bool open() override { return true; }                                 // 0x51F5D4
    void close() override;                                                // 0x51E1E8
    bool is_open() const override { return true; }                        // 0x51F5E0
    Status info(const StringId& file, Info* out) override;                // 0x51F4DC
    Status open_file(const StringId& file, FilePtr* out) override;        // 0x51F5E8; `out` may be null: only counted
    std::optional<Status> close_file(const StringId& file, bool force) override { return close_file(file.hash(), force); }   // 0x51F4C8
    std::optional<Status> write(const StringId& file, Bytes data) override { return below_->write(file, data); }   // 0x51F728
    bool read_table(const StringId& file);                                // 0x1283C8
    int uses(const StringId& file) const;

 private:
    struct Shared {
        FilePtr file;
        int uses = 0;
    };
    class Handle;
    Status close_file(uint32_t hash, bool force);                         // 0x51E010
    using Open = std::unordered_map<uint32_t, std::shared_ptr<Shared>>;
    Device* below_;
    bool have_table_ = false;
    data::FileTable table_;
    std::shared_ptr<Open> files_ = std::make_shared<Open>();
};

// The devices by name (0x12D328), in the order they were added.
class Registry {
 public:
    Device* add(std::unique_ptr<Device> device);                          // 0x1282CC
    Device* find(const StringId& name) const;                             // 0x13B984
    bool set_default(const StringId& name);                               // 0x1281BC
    bool set_save(const StringId& name);                                  // 0x1281D4
    void open_all();                                                      // 0x128174
    Device* default_device() const { return default_; }
    Device* save_device() const { return save_; }
    // "device:file", or a file alone for the default device (0x16D928, 0x1B267C). Null for a device there isn't.
    Device* split(const std::string& path, StringId* file) const;
    // By such a path. True when it worked; the original also calls a function for an error, which is empty (0x12E3C0).
    bool open_file(const std::string& path, FilePtr* out) const;          // 0x51F124
    bool info(const std::string& path, Info* out) const;                  // 0x51EB50
    bool close_file(const std::string& path, bool force) const;           // 0x51EAC4
    std::vector<std::string> files(const std::string& folder) const;

 private:
    std::vector<std::unique_ptr<Device>> devices_;
    Device* default_ = nullptr;
    Device* save_ = nullptr;
};

}  // namespace msr::file

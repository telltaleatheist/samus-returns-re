// Mounting packs by request, and the devices as boot makes them. docs/packs.md, "Mounting packs".
#pragma once
#include <array>
#include <functional>

#include "game/file/devices.h"

namespace msr::file {

// The one at 0x12D2F0. Requests are served on the thread that asks; the original also has a loader thread.
class PackManager {
 public:
    explicit PackManager(PackDevice* packs) : packs_(packs) {}            // 0x127D28
    bool read_sets(Device* from, const StringId& file);                   // 0x127BD4
    const data::PackSets& sets() const { return sets_; }

    void request(const StringId& pack, std::function<void()> done = {});  // 0x16CC84
    bool serve();                                                         // 0x151674; false when any mount failed
    bool mount(const StringId& pack);                                     // 0x1B2660
    bool unmount(const StringId& pack, bool force);                       // 0x16D2AC
    void sweep() { packs_->sweep(); }                                     // 0x16D428
    bool lock(const StringId& pack, bool locked);                         // 0x1902C0
    bool is_mounted(const StringId& pack) const;                          // 0x19024C
    // For the loading of a level: sweeps, then mounts the packs of the set, each with its twin for the time of the loading. Nothing for a set
    // that isn't there.
    void mount_set(const StringId& set);                                  // 0x132EF8
    void unmount_twins(const StringId& set);                              // 0x1335C0, without a sweep

 private:
    struct Request {
        StringId pack;
        std::function<void()> done;
    };
    PackDevice* packs_;
    data::PackSets sets_;
    // The original's ring, which has no check for being full: past 128 the oldest are overwritten and the newest served
    // twice.
    std::array<Request, 128> ring_;
    uint32_t waiting_ = 0, first_ = 0, next_ = 0;
};

StringId twin_of(std::string_view pack);                                  // "x.pkg": "x_discardables.pkg". 0x17A7C8
inline StringId twin_of(const StringId& pack) { return twin_of(std::string_view(pack.c_str())); }

// What boot leaves behind (0x11262C).
struct Files {
    Registry devices;
    PackDevice* packs = nullptr;
    std::unique_ptr<PackManager> manager;
    bool table_read = false, system_mounted = false, sets_read = false;   // the original goes on without them
};
std::unique_ptr<Files> start_files(Storage* rom, Storage* save);

}  // namespace msr::file

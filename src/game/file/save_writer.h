// Ours: a thread that writes saves, as the original has one (0x0011FB38), so that the game goes on meanwhile. docs/saves.md, "The thread".
#pragma once
#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "game/file/save_keeper.h"

namespace msr::file {

// One save at a time. All it is given is its own copy, and it touches nothing but that and the storage.
class SaveWriter {
 public:
    struct Job {
        std::string folder;
        SaveKeeper::Files files;                     // each of which the game can read: nobody looks at that here
        bool sets_aside = false;
    };
    enum class Result { kGood, kFailed, kMustBeRead };   // the last: nothing was done, as only the game can tell whether the save that is there is whole

    explicit SaveWriter(Storage& storage) : storage_(storage) {}
    ~SaveWriter();                                   // what is being written is written first
    SaveWriter(const SaveWriter&) = delete;
    SaveWriter& operator=(const SaveWriter&) = delete;

    bool begin(Job job);                             // after the result of the one before. False: there can be no thread
    std::optional<Result> result();                  // once, when it is done; it doesn't wait
    Result wait();                                   // only after begin

 private:
    void run();
    Result write(const Job& job) noexcept;

    Storage& storage_;
    std::mutex mutex_;                               // for the three below it
    std::condition_variable changed_;
    std::optional<Job> job_;
    std::optional<Result> result_;
    bool ends_ = false;
    std::thread thread_;
};

}  // namespace msr::file

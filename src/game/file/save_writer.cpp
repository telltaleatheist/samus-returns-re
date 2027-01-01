#include "game/file/save_writer.h"

#include <system_error>
#include <utility>

namespace msr::file {

SaveWriter::~SaveWriter() {
    if (!thread_.joinable()) return;
    {
        const std::lock_guard lock(mutex_);
        ends_ = true;
    }
    changed_.notify_all();
    thread_.join();
}

bool SaveWriter::begin(Job job) {
    {
        const std::lock_guard lock(mutex_);
        job_ = std::move(job);
        result_.reset();
    }
    if (thread_.joinable()) return changed_.notify_all(), true;
    try {
        thread_ = std::thread([this] { run(); });
    } catch (const std::system_error&) {
        job_.reset();
        return false;
    }
    return true;
}

std::optional<SaveWriter::Result> SaveWriter::result() {
    const std::lock_guard lock(mutex_);
    return std::exchange(result_, std::nullopt);
}

SaveWriter::Result SaveWriter::wait() {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [this] { return result_.has_value(); });
    return *std::exchange(result_, std::nullopt);
}

void SaveWriter::run() {
    std::unique_lock lock(mutex_);
    for (;;) {
        changed_.wait(lock, [this] { return job_ || ends_; });
        if (!job_) return;
        const Job job = *std::exchange(job_, std::nullopt);
        lock.unlock();
        const Result result = write(job);
        lock.lock();
        result_ = result;
        changed_.notify_all();
    }
}

// Whatever is thrown, such as for want of memory, is a save that failed: what is on the disk then is what a write that was cut off leaves.
SaveWriter::Result SaveWriter::write(const Job& job) noexcept {
    try {
        SaveKeeper keeper(storage_, [](const SaveKeeper::Bytes&) { return true; });
        if (keeper.must_be_read(job.folder)) return Result::kMustBeRead;
        return keeper.write(job.folder, job.files, job.sets_aside) ? Result::kGood : Result::kFailed;
    } catch (...) {
        return Result::kFailed;
    }
}

}  // namespace msr::file

// What went wrong with the game's scripts, for the log: each problem is told once, then counted.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>

#include "game/script/report.h"
#include "platform/text/strings.h"

namespace msr {

class ScriptLog {
 public:
    ScriptLog(const Strings& strings, std::function<void(const std::string&)> say) : strings_(strings), say_(std::move(say)) {}

    // A problem that comes back is told again at its 10th time, its 100th and so on, with the count.
    void add(const script::Report& report);

 private:
    const Strings& strings_;
    std::function<void(const std::string&)> say_;
    // By the kind and the function or file. Past the first few texts of one, whose words then hold something that changes,
    // the others are counted together.
    static constexpr size_t kMostTexts = 5;
    std::map<std::pair<script::Report::Kind, std::string>, std::map<std::string, uint64_t>> times_;
};

}  // namespace msr

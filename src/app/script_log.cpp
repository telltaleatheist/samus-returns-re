#include "app/script_log.h"

#include <cstdio>

namespace msr {
namespace {

Message message_of(const script::Report& report) {
    using script::Report;
    char address[16];
    std::snprintf(address, sizeof address, "0x%06X", static_cast<unsigned>(report.address));
    switch (report.kind) {
        case Report::kNotPorted: return {"script.not_ported", {{"name", report.name}, {"address", address}}};
        case Report::kMenuNotPorted: return {"menu.not_ported", {{"address", address}}};
        case Report::kLoadFailed: return {"script.load_failed", {{"file", report.name}, {"detail", report.detail}}};
        case Report::kCallFailed: return {"script.call_failed", {{"name", report.name}, {"detail", report.detail}}};
        case Report::kBadArguments: break;
    }
    return {"script.bad_arguments", {{"name", report.name}}};
}

bool is_power_of_ten(uint64_t number) {
    while (number >= 10 && number % 10 == 0)
        number /= 10;
    return number == 1;
}

}  // namespace

void ScriptLog::add(const script::Report& report) {
    auto& texts = times_[{report.kind, report.name}];
    const bool one_of_many = texts.size() >= kMostTexts && !texts.contains(report.detail);
    const uint64_t times = ++texts[one_of_many ? std::string() : report.detail];
    const std::string text = strings_.text(message_of(report));
    if (times == 1)
        say_(text);
    else if (is_power_of_ten(times))
        say_(strings_.text({"script.again", {{"count", std::to_string(times)}, {"text", text}}}));
}

}  // namespace msr

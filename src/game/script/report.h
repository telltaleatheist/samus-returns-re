// What the script host tells our own log. The original keeps all of it to itself.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace msr::script {

struct Report {
    enum Kind {
        kNotPorted,        // a script called a native function we don't have; told once for each
        kMenuNotPorted,    // the main menu came to a function of its own that we don't have; the name is its address
        kLoadFailed,       // a script can't be read, or its own code stopped with an error
        kCallFailed,       // a function of a script stopped with an error
        kBadArguments,     // a delayed call or an object's function was given values it can't take, and isn't made
    };
    Kind kind;
    std::string name;      // the native function, the script's file or the script's function
    std::string detail;    // Lua's own words, if any
    uint32_t address = 0;  // the native function's, in the original
};

extern std::function<void(const Report&)> on_report;   // may be empty
void report(Report::Kind kind, std::string name, std::string detail = {}, uint32_t address = 0);

}  // namespace msr::script

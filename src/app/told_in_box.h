// What ends a start that was to show a window, before there is one to say it in: in the system's own small message window, for who started the program by a
// double click and sees no stderr.
#pragma once
#include <functional>
#include <string>

namespace msr {

// Opens it, and waits until it is closed: SDL's. A test puts its own here.
std::function<void(const std::string& title, const std::string& text)>& box_opener();

// Nothing where nobody is there to close it: in a test run (MSR_NO_USER_FOLDERS), or with SDL's drivers without a screen.
void tell_in_box(const std::string& title, const std::string& text);

}  // namespace msr

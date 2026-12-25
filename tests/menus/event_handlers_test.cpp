// What the original doesn't survive: a handler taken out by an event that comes during another (docs/fixes.md), and handlers
// that go away with their widget while one of them is called.
#include <cstdio>
#include <functional>
#include <memory>
#include <string>

#include "game/menus/display_object.h"

using namespace msr;
using namespace msr::game;

namespace {
int failed = 0;
std::string called;
void check(const char* expected, const char* what) {
    if (called != expected) std::printf("FAIL: %s: called %s, not %s\n", what, called.c_str(), expected), ++failed;
    called.clear();
}

struct Handler : EventHandler {
    Handler(char name, std::function<void()> then) : name(name), then(std::move(then)) {}
    void handle(WidgetEvent&) override {
        called += name;
        if (then) then();
    }
    char name;
    std::function<void()> then;
};
struct Condition : EventCondition {
    explicit Condition(const bool& holds) : holds(holds) {}
    bool still_holds() override { return holds; }
    const bool& holds;
};
}  // namespace

int main() {
    bool holds = true;
    int depth = 0;
    auto widget = std::make_unique<CDisplayObject>();
    const auto send = [&] {
        WidgetEvent event{ObjectRef(widget.get()), EventKind::kSelected, false, EventPhase::kAtWidget};
        widget->m_handlers.run(event);
    };
    const auto add = [&](char name, std::function<void()> then, const bool* condition = nullptr) {
        widget->add_handler(EventKind::kSelected, std::make_unique<Handler>(name, std::move(then)),
                            condition ? std::make_unique<Condition>(*condition) : nullptr, 7);
    };
    add('c', nullptr);
    add('b', [&] {   // its own condition ends, and the same event comes again
        if (depth++) return;
        holds = false;
        send();
    }, &holds);
    add('a', nullptr);
    send();
    check("abacc", "an event during another");
    send();
    check("ac", "the next event");
    add('d', [&] { widget.reset(); });
    send();
    check("d", "the widget goes");
    if (!failed) std::printf("event handlers: ok\n");
    return failed != 0;
}

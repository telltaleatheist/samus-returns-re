#include "app/setup_menu.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace msr {

std::vector<SetupMenu::Choice> display_choices(const Strings& strings, ViewSettings& view, std::function<void()> keep, std::function<void(int times)> draw_finer) {
    static constexpr int kTimes[] = {0, 1, 2, 4, 9};
    const auto text = [&strings](const char* key) { return strings.text({key, {}}); };
    const std::string as_before = text("setup.as_on_3ds"), later = text("setup.next_start");
    std::vector<SetupMenu::Choice> all;
    SetupMenu::Choice sharpness{text("setup.sharpness"), {text("setup.automatic"), as_before}, {}, {}};
    for (const int times : kTimes)
        if (times > 1) sharpness.names.push_back(strings.text({"setup.times", {{"count", std::to_string(times)}}}));
    sharpness.current = [&view] {
        const auto* const at = std::ranges::find(kTimes, view.sharpness);
        return at == std::end(kTimes) ? -1 : int(at - kTimes);
    };
    sharpness.choose = [&view, keep, draw_finer = std::move(draw_finer)](int which) {
        view.sharpness = kTimes[which];
        draw_finer(view.sharpness);
        keep();
        return std::string();
    };
    all.push_back(std::move(sharpness));
    const auto add = [&](const char* label, const char* ours, bool ViewSettings::* value) {   // the 3DS's way or ours, from the next start
        all.push_back({text(label), {as_before, text(ours)}, [&view, value] { return int(view.*value); }, [&view, value, keep, later](int which) {
            view.*value = which == 1;
            keep();
            return later;
        }});
    };
    add("setup.hud", "setup.new", &ViewSettings::new_hud);
    add("setup.letters", "setup.sharp", &ViewSettings::sharp_letters);
    add("setup.view", "setup.wide", &ViewSettings::wide);
    return all;
}

}  // namespace msr

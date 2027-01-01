#include "app/controls_page.h"

#include <utility>
#include <vector>

#include "platform/settings/settings.h"
#include "platform/system/close_request.h"
#include "rekit/sdl/game_menu.h"

namespace msr {
namespace {

struct Asked {
    Control control;
    bool may_be_skipped = false;   // it can be played without, and a gamepad may have too few buttons
};
// In the order that they are asked in, after the Circle Pad. ZL and ZR aren't: the game has no use for them. The second stick's four keys come last.
constexpr Asked kAsked[] = {{kB}, {kY}, {kX}, {kA}, {kL}, {kR}, {kUp}, {kDown}, {kLeft}, {kRight}, {kStart}, {kMap}, {kBall, true}, {kSuperMissile, true}, {kSwitchBeam, true}, {kGrapple, true}, {kMapToSamus, true}, {kSelect, true}};

rekit::ControlEntry stick(const char* id, Control up, const std::string& label, bool on_pad) {
    rekit::ControlEntry entry;
    entry.id = id;
    entry.label = label;
    entry.kind = rekit::ControlEntry::kStick;
    entry.skippable = true;   // a gamepad may have none
    for (size_t i = 0; i < 4; ++i)
        entry.keys[i] = kControls[size_t(up) + i].name;
    entry.on_pad = on_pad;
    return entry;
}

std::vector<rekit::ControlEntry> entries(const Strings& strings) {
    const auto label = [&](const std::string& name) { return strings.text({"controls." + name, {}}); };
    std::vector<rekit::ControlEntry> all = {stick("circle_pad", kCircleUp, label("circle_pad"), true)};
    for (const Asked& each : kAsked) {
        rekit::ControlEntry entry;
        entry.id = kControls[each.control].name;
        entry.label = label(entry.id);
        entry.skippable = each.may_be_skipped;
        entry.combo = may_be_two(each.control);
        all.push_back(entry);
    }
    all.push_back(stick("second_stick", kSecondUp, label("second_stick"), false));   // on a gamepad it is the stick that is left
    return all;
}

}  // namespace

struct ControlsPage::Kit {
    Kit(rekit::sdl::MenuHooks hooks) : menu(std::move(hooks), {}) {}
    rekit::sdl::GameMenu menu;
};

ControlsPage::ControlsPage(SDL_Window* window, const std::string& folder, const std::string& file, const Strings& strings, PcInput& input)
    : m_file(folder + file), m_input(input) {
    std::vector<Message> told_at_the_start;
    const ControlSettings had = load_settings(m_file, &told_at_the_start).controls;
    m_keyboard_asked = had.keyboard_in_file;
    for (const auto& [guid, own] : had.gamepads)
        m_asked[guid];
    rekit::sdl::MenuHooks hooks;
    hooks.window = window;
    hooks.settings_only = true;
    hooks.title = strings.text({"app.game_name", {}});
    hooks.user_folder = folder;
    hooks.draw = [this](const rekit::sdl::MenuImage& image) { m_picture = {static_cast<const uint8_t*>(image.pixels), image.w, image.h, image.pitch, image.serial}; };
    hooks.deliver = [&input](const SDL_Event& event) { input.handle_event(event); };
    hooks.quit = [] { request_close(); };
    hooks.resume = [this] { closed(); };
    hooks.log = [](const std::string&) {};
    hooks.controls.entries = entries(strings);
    hooks.controls.keyboard_first = true;   // open_by_itself in place of the kit's rule, which has no end
    hooks.controls.file = file;
    hooks.controls.hotkey_default = {"back", "guide"};
    hooks.controls.reload = [this] {
        if (after_writing) after_writing();
        std::vector<Message> told_at_the_start;
        m_input.use(load_settings(m_file, &told_at_the_start).controls);
        m_took_new = true;
    };
    m_kit = std::make_unique<Kit>(std::move(hooks));
}

ControlsPage::~ControlsPage() = default;

void ControlsPage::handle_event(const SDL_Event& event) {
    SDL_Event by_place = event;   // a key is named by its place on a US keyboard in the settings, whatever is printed on it
    if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP)
        by_place.key.key = SDL_GetKeyFromName(SDL_GetScancodeName(event.key.scancode));
    m_kit->menu.event(by_place);
    if (event.type == SDL_EVENT_JOYSTICK_ADDED)
        m_looked = false;
}

namespace {

// The gamepads that SDL has no layout for. `known`: there is one that it has.
std::map<std::string, std::string> unknown_gamepads(bool* known) {
    std::map<std::string, std::string> out;
    int count = 0;
    SDL_JoystickID* const ids = SDL_GetJoysticks(&count);
    for (int i = 0; ids && i < count; ++i) {
        char guid[33];
        SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[i]), guid, sizeof guid);
        const char* const name = SDL_GetJoystickNameForID(ids[i]);
        if (SDL_IsGamepad(ids[i]))
            *known = true;
        else
            out[guid] = name ? name : "";
    }
    SDL_free(ids);
    return out;
}

}  // namespace

void ControlsPage::open_by_itself() {
    bool known = false, fresh = false;
    for (const auto& [guid, name] : unknown_gamepads(&known))
        fresh |= !m_asked.count(guid);
    if (fresh || (!known && !m_keyboard_asked)) {
        m_waits_for_gamepad = !fresh;
        m_kit->menu.show();
    }
}

// The kit writes the file as it had it, so what is written here goes with its next save, and comes back as the page closes again.
void ControlsPage::closed() {
    m_waits_for_gamepad = false;
    bool known = false;
    const auto unknown = unknown_gamepads(&known);
    m_asked.insert(unknown.begin(), unknown.end());
    m_keyboard_asked = true;
    remember_asked(m_file, m_input.in_use().keys, m_asked);
    if (after_writing) after_writing();
}

void ControlsPage::step() {
    if (!m_looked && !m_kit->menu.is_open()) {
        m_looked = true;
        open_by_itself();
    }
    if (m_waits_for_gamepad && SDL_HasGamepad())   // while it asks for keys it hears no gamepad
        m_kit->menu.hide();
    m_picture = {};
    m_kit->menu.frame();
}

bool ControlsPage::holds_game() const { return m_kit->menu.holds_game(); }

void ControlsPage::draw(gfx::GameWindow& window) {
    if (m_picture.pixels)
        window.draw_picture(m_picture);
}

void ControlsPage::open() { m_kit->menu.show(); }

bool ControlsPage::took_new_controls() { return std::exchange(m_took_new, false); }

std::string ControlsPage::keys() { return rekit::sdl::GameMenu::keys_words(); }

}  // namespace msr

#include "app/first_start.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "platform/system/close_request.h"
#include "rekit/sdl/pickers.h"
#include "rekit/sdl/theme.h"
#include "setup_text.h"   // the kit's letters

namespace msr {

struct FirstStart::Drawing {
    Drawing() {
        const auto open = [this](rekit::sdl::detail::Text& text, bool body) {
            const std::vector<unsigned char> font = rekit::sdl::theme_font(theme, body);
            text.open_memory(font.data(), font.size());
        };
        open(bold, false), open(plain, true);
    }
    ~Drawing() { drop(); }
    void drop() {
        bold.forget(), plain.forget();   // while the renderer is there
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(surface);
        renderer = nullptr, surface = nullptr;
    }
    bool fit(int width, int height) {
        if (surface && surface->w == width && surface->h == height) return true;
        drop();
        surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
        renderer = surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
        return renderer;
    }
    // A plate without its lower right corner, as the new HUD's frames (src/upgrades/hud/visor.cpp).
    void plate(const SDL_FRect& at, float cut, SDL_Color color) {
        const SDL_FColor c = {float(color.r) / 255, float(color.g) / 255, float(color.b) / 255, 1};
        const float right = at.x + at.w, bottom = at.y + at.h;
        const SDL_FPoint corners[] = {{at.x, at.y}, {right, at.y}, {right, bottom - cut}, {right - cut, bottom}, {at.x, bottom}};
        SDL_Vertex vertices[5];
        for (int i = 0; i < 5; ++i) vertices[i] = {corners[i], c, {}};
        constexpr int kTriangles[] = {0, 1, 2, 0, 2, 3, 0, 3, 4};
        SDL_RenderGeometry(renderer, nullptr, vertices, 5, kTriangles, 9);
    }
    // The same with a line of that width around it.
    void lined_plate(const SDL_FRect& at, float cut, float line, SDL_Color edge, SDL_Color color) {
        plate(at, cut, edge);
        plate({at.x + line, at.y + line, at.w - 2 * line, at.h - 2 * line}, cut - line * 0.586f, color);   // 2 - sqrt(2): the slanted line is as wide
    }
    const rekit::sdl::Theme theme = rekit::sdl::family_theme();   // shared/setup-theme.json
    rekit::sdl::detail::Text bold, plain;
    SDL_Surface* surface = nullptr;
    SDL_Renderer* renderer = nullptr;
};

struct FirstStart::Answer {
    std::mutex mutex;
    bool is_open = false, failed = false;
    std::string path;                 // empty: none yet
    std::string dumps, all;           // the filters' names, for as long as the file window is there
    SDL_DialogFileFilter filters[2] = {};
};

namespace {

// A long one without its middle.
std::string shortened(const std::string& text, size_t most) {
    std::vector<std::string> letters;
    for (const char* at = text.c_str(); *at;) {
        const char* const from = at;
        SDL_StepUTF8(&at, nullptr);
        letters.emplace_back(from, at);
    }
    if (letters.size() <= most) return text;
    std::string out;
    const size_t end = most / 2, start = most - end - 1;   // the end says more: .3ds
    for (size_t i = 0; i < start; ++i) out += letters[i];
    out += "\u2026";
    for (size_t i = letters.size() - end; i < letters.size(); ++i) out += letters[i];
    return out;
}

}  // namespace

FirstStart::FirstStart(const Strings& strings, int across, int high, SDL_Window* window, Take take, std::function<PadButton()> pad_button)
    : m_strings(strings), m_across(across), m_high(high), m_window(window), m_take(std::move(take)), m_drawing(std::make_unique<Drawing>()), m_answer(std::make_shared<Answer>()), m_pad_button(std::move(pad_button)) {
    m_answer->dumps = strings.text({"first.dumps", {}}), m_answer->all = strings.text({"first.all_files", {}});
    m_answer->filters[0] = {m_answer->dumps.c_str(), "3ds;cci;cxi;cia"};
    m_answer->filters[1] = {m_answer->all.c_str(), "*"};
}

FirstStart::~FirstStart() = default;

void FirstStart::refuse(const Message& why) {
    Message shown = why;
    m_again.clear();
    if (const auto file = shown.args.find("file"); file != shown.args.end()) {
        const bool is_narrow = m_across < m_high;   // both screens, one below the other
        if (why.key == "dump.no_file")   // where it was says which drive is missing
            m_again = file->second, file->second = shortened(file->second, is_narrow ? 36 : 70);
        else
            file->second = shortened(file->second.substr(file->second.find_last_of("/\\") + 1), is_narrow ? 30 : 40);
    }
    m_lit = m_again.empty() ? 0 : 1;
    m_problem = m_strings.text(shown);
    m_changed = true;
}

void FirstStart::press(int button) {
    if (m_done) return;
    if (button == 0) open_file_window();
    if (button == 1 && !m_again.empty()) take(std::string(m_again));
}

void FirstStart::open_file_window() {
    {
        const std::lock_guard lock(m_answer->mutex);
        if (std::exchange(m_answer->is_open, true)) return;
    }
    rekit::sdl::PickerAsk ask;
    ask.user = new std::shared_ptr<Answer>(m_answer);
    ask.parent = m_window;
    ask.filters = m_answer->filters, ask.filter_count = 2;
    ask.done = [](void* user, const char* const* files, int) {
        const std::unique_ptr<std::shared_ptr<Answer>> held(static_cast<std::shared_ptr<Answer>*>(user));
        Answer& answer = **held;
        const std::lock_guard lock(answer.mutex);
        answer.is_open = false;
        answer.failed = !files;
        if (files && files[0]) answer.path = files[0];
    };
    rekit::sdl::open_picker(ask);
}

void FirstStart::take(const std::string& path) {
    if (m_done) return;
    Message why;
    if (m_take(path, &why))
        m_done = true, m_problem.clear(), m_again.clear(), m_changed = true;
    else
        refuse(why);
}

void FirstStart::handle_event(const SDL_Event& event) {
    const auto button_at = [this](float x, float y) {
        const SDL_FPoint at = {x * m_density, y * m_density};
        return SDL_PointInRectFloat(&at, &m_buttons[0]) ? 0 : SDL_PointInRectFloat(&at, &m_buttons[1]) ? 1 : -1;
    };
    const auto light = [this](int button) {
        if (button >= 0 && button != m_lit && (button == 0 || !m_again.empty())) m_lit = button, m_changed = true;
    };
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
            if (event.key.scancode == SDL_SCANCODE_UP) light(0);
            if (event.key.scancode == SDL_SCANCODE_DOWN) light(1);
            if (event.key.scancode == SDL_SCANCODE_TAB) light(1 - m_lit);
            if (!event.key.repeat && (event.key.scancode == SDL_SCANCODE_RETURN || event.key.scancode == SDL_SCANCODE_KP_ENTER || event.key.scancode == SDL_SCANCODE_SPACE)) press(m_lit);
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            if (event.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_UP) light(0);
            if (event.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_DOWN) light(1);
            if (event.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH || event.gbutton.button == SDL_GAMEPAD_BUTTON_EAST || event.gbutton.button == SDL_GAMEPAD_BUTTON_START || event.gbutton.button == m_pad.button)
                press(m_lit);
            break;
        case SDL_EVENT_MOUSE_MOTION: light(button_at(event.motion.x, event.motion.y)); break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            m_held = event.button.button == SDL_BUTTON_LEFT ? button_at(event.button.x, event.button.y) : -1;
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == SDL_BUTTON_LEFT)
                if (const int held = std::exchange(m_held, -1); held >= 0 && held == button_at(event.button.x, event.button.y)) press(held);
            break;
        case SDL_EVENT_DROP_FILE:
            if (event.drop.data) take(event.drop.data);
            break;
        default: break;
    }
}

void FirstStart::step(int width, int height, float density) {
    std::string path;
    bool failed = false;
    {
        const std::lock_guard lock(m_answer->mutex);
        path = std::exchange(m_answer->path, {}), failed = std::exchange(m_answer->failed, false);
    }
    if (!path.empty()) take(path);
    if (failed) refuse({"first.no_file_window", {}});
    if (PadButton now = m_pad_button ? m_pad_button() : PadButton{}; now.name != m_pad.name || now.button != m_pad.button) m_pad = std::move(now), m_changed = true;
    m_density = density;
    if (width != m_width || height != m_height) m_width = width, m_height = height, m_changed = true;
    if (std::exchange(m_changed, false)) draw();
}

FirstStart::Words FirstStart::words() const {
    const auto text = [this](const char* key) { return m_strings.text({key, {}}); };
    Words words;
    if (m_done) {
        words.heading = text("first.found"), words.body = text("first.begins");
        return words;
    }
    words.heading = text("first.heading"), words.problem = m_problem, words.body = text("first.needed");
    words.button = text(m_problem.empty() ? "first.choose" : "first.choose_again");
    if (!m_again.empty()) words.try_again = text("first.try_again");
    words.drop = text("first.drop");
    if (!m_pad.name.empty()) words.pad = m_strings.text({"first.pad", {{"button", m_pad.name}}});
    return words;
}

void FirstStart::draw() {
    const gfx::Rect seen = gfx::fitted(m_across, m_high, m_width, m_height);   // the window's middle, as the game's picture
    m_buttons[0] = m_buttons[1] = {};
    if (seen.width < 1 || seen.height < 1 || !m_drawing->fit(seen.width, seen.height)) {
        m_picture = {};
        m_changed = seen.width >= 1 && seen.height >= 1;
        return;
    }
    SDL_Renderer* const to = m_drawing->renderer;
    const rekit::sdl::Theme& theme = m_drawing->theme;
    using Text = rekit::sdl::detail::Text;
    Text& bold = m_drawing->bold;
    Text& plain = m_drawing->plain;
    const float scale = std::min(float(seen.width) / 400, float(seen.height) / 480);   // the picture is at least 400 by 480 points
    const int across = int(float(seen.width) / scale), high = int(float(seen.height) / scale), column = std::min(across - 32, 620), middle = across / 2;
    bold.set_scale(scale), plain.set_scale(scale);
    SDL_SetRenderScale(to, scale, scale);
    SDL_SetRenderDrawColor(to, theme.bg.r, theme.bg.g, theme.bg.b, 255);
    SDL_RenderClear(to);

    // The frame, in whole pixels. Its upper right corner is thick.
    {
        const float line = std::max(std::round(scale * 1.1f), 1.0f), thick = std::round(scale * 2.9f), inset = std::round(scale * 6);
        const float wide = std::min(std::round(scale * float(column + 72)), float(seen.width) - 2 * inset), left = std::floor((float(seen.width) - wide) / 2);
        const SDL_FRect at = {left, inset, wide, float(seen.height) - 2 * inset};
        SDL_SetRenderScale(to, 1, 1);
        m_drawing->lined_plate(at, std::round(scale * 18), line, theme.rule, theme.bg);
        const float long_part = std::round(scale * 80), down = std::round(scale * 42);
        const SDL_FRect corner[] = {{at.x + at.w - long_part, at.y, long_part, thick}, {at.x + at.w - thick, at.y, thick, down}};
        SDL_SetRenderDrawColor(to, theme.text.r, theme.text.g, theme.text.b, 255);
        SDL_RenderFillRects(to, corner, 2);
        SDL_SetRenderScale(to, scale, scale);
    }

    const Words words = this->words();
    constexpr int kMargin = 14, kGap = 18, kButtonHigh = 48, kButtonSize = 20, kBelow = 17, kLeast = 9;
    const int buttons_at = high * 5 / 8;   // the same with a refusal and without

    // Above the buttons: as large as there is room for.
    struct Part {
        Text& text;
        const std::string& words;
        int size;
        SDL_Color color;
    };
    for (int body = 20; body >= kLeast; --body) {
        const Part parts[] = {{bold, words.heading, body * 17 / 10, theme.text}, {plain, words.problem, body, theme.bad}, {plain, words.body, body, theme.dim}};
        int all = -kGap;
        bool is_too_wide = false;   // a name has no place to break it
        for (const Part& each : parts) {
            if (each.words.empty()) continue;
            const std::vector<std::string> lines = each.text.wrap(each.words, each.size, column);
            for (const std::string& line : lines) is_too_wide |= each.text.width(line, each.size) > column;
            all += int(lines.size()) * each.text.line_skip(each.size) + kGap;
        }
        const int room = buttons_at - 2 * kMargin;
        if ((all > room || is_too_wide) && body > kLeast) continue;
        int y = kMargin + std::max((room - all) / 2, 0);
        for (const Part& each : parts)
            if (!each.words.empty()) y += each.text.draw_wrapped(to, each.words, each.size, each.color, middle, y + each.text.line_skip(each.size) / 2, column) + kGap;
        break;
    }

    int y = buttons_at;
    const std::string* const labels[] = {&words.button, &words.try_again};
    for (int i = 0; i < 2; ++i) {
        if (labels[i]->empty()) continue;
        const bool lit = m_lit == i;
        const float wide = float(bold.width(*labels[i], kButtonSize) + 56);
        const SDL_FRect plate = {float(middle) - wide / 2, float(y), wide, float(kButtonHigh)};
        m_drawing->lined_plate(plate, 12, std::max(std::round(scale * 1.1f), 1.0f) / scale, lit ? theme.accent : theme.plate_edge, lit ? theme.accent : theme.plate_colour);
        bold.draw(to, *labels[i], kButtonSize, lit ? theme.on_accent : theme.plate_text, middle, y + kButtonHigh / 2);
        m_buttons[i] = {float(seen.x) + plate.x * scale, float(seen.y) + plate.y * scale, plate.w * scale, plate.h * scale};
        y += kButtonHigh + 10;
    }
    y += words.try_again.empty() ? 16 : 8;   // the frame is below
    for (const std::string* const each : {&words.drop, &words.pad})
        if (!each->empty()) plain.draw(to, *each, kBelow, theme.dim, middle, y), y += plain.line_skip(kBelow);
    SDL_RenderPresent(to);
    const SDL_Surface* const made = m_drawing->surface;
    m_picture = {static_cast<const uint8_t*>(made->pixels), made->w, made->h, made->pitch, m_picture.serial + 1};
}

bool ask_for_copy(FirstStart& page, gfx::GameWindow& window, PcInput& input) {
    window.draw_over = [&](gfx::Renderer&, const gfx::Rect&, int) {
        if (page.picture().pixels) window.draw_picture(page.picture());
    };
    for (bool shown_done = false; !close_requested() && !shown_done;) {
        shown_done = page.is_done();   // its last words are seen while the game is made ready
        int width = 0, height = 0;
        SDL_GetWindowSizeInPixels(window.window(), &width, &height);
        page.step(width, height, SDL_GetWindowPixelDensity(window.window()));
        window.show();
        if (shown_done) break;
        SDL_Event event;
        for (bool more = SDL_WaitEventTimeout(&event, 30); more; more = SDL_PollEvent(&event)) {
            if (window.handle_event(event)) continue;
            if (event.type == SDL_EVENT_QUIT) request_close();
            input.handle_event(event);   // which opens the gamepads
            page.handle_event(event);
        }
    }
    window.draw_over = nullptr;
    return page.is_done() && !close_requested();
}

}  // namespace msr

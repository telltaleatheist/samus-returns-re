#include "platform/settings/settings.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <charconv>
#include <optional>
#include <set>

#include "platform/fs/whole_file.h"

namespace msr {
namespace {

constexpr const char* kTable = "game";
constexpr const char* kDump = "dump";
constexpr const char* kLanguage = "language";
constexpr const char* kKeyboard = "keyboard";
constexpr const char* kGamepad = "gamepad";
constexpr const char* kCirclePad = "circle_pad";
// What the page for the controls keeps for itself or for one gamepad (docs/config.md, "The page for the controls").
constexpr const char* kOneGamepad = "gamepad_device.";
constexpr const char* kLayouts = "gamepad_mapping";
constexpr const char* kHotkey = "hotkey";
constexpr const char* kGamepadName = "name";
constexpr const char* kVideo = "video";
constexpr const char* kVsync = "vsync";
constexpr const char* kBloom = "bloom";
constexpr const char* kMessages = "messages";
constexpr const char* kSound = "sound";
constexpr const char* kGifts = "gifts";
constexpr const char* kBags = "bags";
constexpr const char* kGameSection =
    "# Settings for the Metroid: Samus Returns rebuild. Delete a line, or this whole file, to go back to the default.\n"
    "\n"
    "[game]\n"
    "# Your own decrypted dump of the game (.3ds, .cci, .cxi or .cia), as a full path in 'single quotes'.\n"
    "# Starting the program with --dump changes it.\n"
    "dump = ''\n"
    "# The language of the game's texts: 'english', 'french', 'german', 'italian', 'spanish', 'dutch' or 'japanese'.\n"
    "# Or the name of a column that you have added to texts.csv in this folder (--write-texts makes that file).\n"
    "language = 'english'\n";
constexpr const char* kVideoSection =
    "\n"
    "[video]\n"
    "# true: each picture waits for the screen's refresh, so none is torn. false: it is shown at once.\n"
    "vsync = true\n"
    "# true: bright things glow, as on the 3DS. false: they don't.\n"
    "bloom = true\n";
constexpr const char* kSoundSection =
    "\n"
    "[sound]\n";
constexpr const char* kMessagesSection =
    "\n"
    "# The window at the bottom of the view with a message that teaches you something.\n"
    "[messages]\n";
constexpr const char* kMapTable = "map";
constexpr const char* kViewTable = "view";
constexpr const char* kSmall = "small";
constexpr const char* kMapSection =
    "\n"
    "# The map over the view: a small one in the upper right corner while you play, and the whole one on the map's button.\n"
    "[map]\n"
    "# true: the small one is there. false: it isn't.\n"
    "small = true\n";
constexpr const char* kViewSection =
    "\n"
    "# The game in one view. What was on the 3DS's lower screen lies over it: what Samus has in the upper left corner, and the menus.\n"
    "[view]\n"
    "# true: the game fills the whole screen. false: it is in a window. Alt + Enter changes it while you play (on a Mac Cmd + Ctrl + F too), and it is kept here.\n"
    "full_screen = false\n"
    "# true: one view. false: the 3DS's two screens, one below the other.\n"
    "one = true\n"
    "# With one view. true: it is as wide as 16 to 9, with a little more of the world at both sides. false: 5 to 3, as on the 3DS.\n"
    "wide = true\n"
    "# true: energy, missiles, Aeion, and the counters of DNA and Metroids are seen while you play. false: they aren't.\n"
    "hud = true\n"
    "# false: these as the 3DS draws them, all in the upper left corner. true: the new ones, drawn by this program; [new_hud] says how they look.\n"
    "new_hud = false\n"
    "# true: drawn sharper than on the 3DS, each kind of surface gets a small program of its own on the graphics card, which is much faster. They are made while you play. false: one program draws them all.\n"
    "own_programs = true\n"
    "# true: letters and the signs of buttons in the game's menus and messages are as sharp as your window, in a font that is much like the 3DS's. false: they are the 3DS's own, made larger.\n"
    "sharp_letters = false\n";
constexpr const char* kNewHudTable = "new_hud";
constexpr const char* kNewHudSection =
    "\n"
    "# The new display of what Samus has, with new_hud = true above: energy, weapons and Aeion in the upper left corner, abilities, Metroids and DNA in the lower left one, and a small map in the upper right one.\n"
    "[new_hud]\n"
    "# false: nothing in it moves. The red of a hit stays.\n"
    "motion = true\n";
constexpr const char* kGiftsSection =
    "\n"
    "# The gifts that the original gives for amiibo figures. They can be won by playing: every half hour of play brings a gift bag, which waits in the pause menu.\n"
    "[gifts]\n"
    "# 'play': won by playing. 'all': all lasting gifts are open at once. 'none': none, as in the original without a figure.\n"
    "bags = 'play'\n";
constexpr const char* kKeyboardSection =
    "\n"
    "# The controls, named as on the console. Each takes a list, and any one in it works: a = ['L', 'Space']\n"
    "# circle_ is the Circle Pad, second_ the right stick (a New 3DS's C-stick).\n"
    "# The game's page for them writes them here too.\n"
    "#\n"
    "# The keys. A line behind a # does nothing, and the game does what stands there by itself: to change one, take the # from it and from [keyboard].\n"
    "# [keyboard]\n"
    "# The names on a US keyboard: 'A', '1', 'Return', 'Left Shift', 'Space', 'Up', 'Keypad 8', and so on.\n";
constexpr const char* kGamepadSection =
    "\n"
    "[gamepad]\n"
    "# 'south', 'east', 'west', 'north' are the four face buttons by their place. Also 'dpup', 'dpdown', 'dpleft', 'dpright',\n"
    "# 'leftshoulder', 'rightshoulder', 'lefttrigger', 'righttrigger', 'leftstick', 'rightstick' (pressed in), 'start', 'back',\n"
    "# 'guide'.\n"
    "# 'rightstick+dpright' is two buttons: hold the first and press the second.\n";
constexpr const char* kStickSection =
    "# The stick that is the Circle Pad, 'left' or 'right'. The other one is the second stick.\n"
    "circle_pad = 'left'\n";

struct Language {
    const char* name;
    int console;   // the 3DS's number for it
};
constexpr std::pair<const char*, GiftSetting> kGiftWays[] = {{"none", GiftSetting::kNone}, {"play", GiftSetting::kPlay}, {"all", GiftSetting::kAll}};
constexpr Language kLanguages[] = {{"japanese", 0}, {"english", 1}, {"french", 2}, {"german", 3}, {"italian", 4}, {"spanish", 5}, {"dutch", 8}};

struct NumberSetting {
    const char* name;
    const char* comment;
    int ControlSettings::* value;
    int least, most;
};
constexpr NumberSetting kNumbers[] = {
    {"dead_zone", "How far a stick must go before it counts, in percent. The game has a dead zone of its own after this one.",
     &ControlSettings::dead_zone, 0, 90},
    {"full_at", "Where a stick counts as pushed all the way, in percent.", &ControlSettings::full_at, 91, 100},
    {"trigger", "How far a trigger must go to count as pressed, in percent.", &ControlSettings::trigger, 1, 100},
};

struct PlaceSetting {
    const char* name;
    const char* comment;
    int MessagePlace::* value;
    int least, most;
};
constexpr PlaceSetting kPlaces[] = {
    {"across", "How far it is moved to the right, in percent of the view's width. Below 0: to the left.", &MessagePlace::across, -100, 100},
    {"down", "How far it is moved down, in percent of the view's height. Below 0: up.", &MessagePlace::down, -100, 100},
    {"size", "How large it is, in percent. It grows and shrinks about the middle of its lower edge.", &MessagePlace::size, 25, 200},
};

struct SoundSetting {
    const char* name;
    const char* comment;
    int SoundSettings::* value;
    int least, most;
};
constexpr SoundSetting kSounds[] = {
    {"ahead", "How much of the sound is ready before it is heard, in milliseconds, 45 to 500. If the sound crackles or stops for moments, try more; with less it comes sooner.", &SoundSettings::ahead, 45, 500},
    {"all", "How loud the game is, in percent: 100 is as the game has it, 0 is silent. The pause menu's options change this and the next two as well.", &SoundSettings::all, 0, 100},
    {"music", "How loud its music is, in percent of that.", &SoundSettings::music, 0, 100},
    {"effects", "The same for all that isn't music.", &SoundSettings::effects, 0, 100},
};

struct MapSetting {
    const char* name;
    const char* comment;
    int MapSettings::* value;
    int least, most;
};
constexpr MapSetting kMapNumbers[] = {
    {"small_width", "How wide the small one is, in percent of the view's width.", &MapSettings::small_width, 5, 100},
    {"small_height", "How high it is, in percent of the view's height.", &MapSettings::small_height, 5, 100},
    {"small_across", "How far it is from the view's right edge, in percent of its width.", &MapSettings::small_across, 0, 95},
    {"small_down", "How far it is from the view's upper edge, in percent of its height.", &MapSettings::small_down, 0, 95},
    {"small_zoom", "How large its squares are, in percent of those on the 3DS.", &MapSettings::small_zoom, 25, 400},
    {"small_ground", "How much its background hides of the game, in percent.", &MapSettings::small_ground, 0, 100},
    {"small_behind", "How much of it is left while a creature that fights you is behind it, in percent. 100: it never gives way.", &MapSettings::small_behind, 0, 100},
    {"whole_width", "The same for the whole one, which is in the middle of the view.", &MapSettings::whole_width, 20, 100},
    {"whole_height", "", &MapSettings::whole_height, 20, 100},
    {"whole_zoom", "How large its squares get at most, to fill it.", &MapSettings::whole_zoom, 25, 400},
    {"whole_ground", "", &MapSettings::whole_ground, 0, 100},
    {"cursor_zoom", "How large the whole one's squares are at least, to point at them, in percent of those on the 3DS. Where the map doesn't fit then, it moves along with the cursor.", &MapSettings::cursor_zoom, 25, 400},
    {"cursor_speed", "How many squares the cursor goes in a second while you hold a direction.", &MapSettings::cursor_speed, 1, 30},
    {"cursor_fast", "The same with the second stick.", &MapSettings::cursor_fast, 1, 30},
    {"zoom_most", "How large the whole one's squares get as you zoom in, in percent of those on the 3DS.", &MapSettings::zoom_most, 25, 400},
    {"list_height", "How high a row of the list of pins is, in percent of the view's height.", &MapSettings::list_height, 3, 12},
};

struct ViewSetting {
    const char* name;
    const char* comment;
    int ViewSettings::* value;
    int least, most;
};
constexpr ViewSetting kViewNumbers[] = {
    {"hud_size", "How large they are, in percent of their size on the 3DS, beside a view as high.", &ViewSettings::hud_size, 25, 200},
    {"hud_across", "How far they are from the view's left edge, in percent of its width.", &ViewSettings::hud_across, 0, 95},
    {"hud_down", "How far they are from the view's upper edge, in percent of its height.", &ViewSettings::hud_down, 0, 95},
    {"menu_size", "How high a menu is, in percent of the view's height.", &ViewSettings::menu_size, 25, 100},
    {"menu_ground", "How much of the view is hidden under a menu, in percent.", &ViewSettings::menu_ground, 0, 100},
    {"title_down", "Where the title's line that says what to press is, from the view's upper edge, in percent of its height.", &ViewSettings::title_down, 5, 95},
    {"skip_down", "Where the line that says that START skips a cutscene is, from the view's upper edge, in percent of its height.", &ViewSettings::skip_down, 5, 95},
    {"image_bar", "How long the bar with the number over an image of the gallery stays after you pressed something, in tenths of a second. 0: it stays there.", &ViewSettings::image_bar, 0, 600},
    {"ride_size", "How high the map of the world in the upper right corner is, as an elevator rides, in percent of the view's height. It is smaller where it would cover the elevator's question.", &ViewSettings::ride_size, 10, 100},
    {"ride_across", "How far that map is from the view's right edge, in percent of its width.", &ViewSettings::ride_across, 0, 95},
    {"ride_down", "How far it is from the view's upper edge, in percent of its height.", &ViewSettings::ride_down, 0, 95},
    {"ride_ground", "How much its background hides of the view, in percent.", &ViewSettings::ride_ground, 0, 100},
    {"sharpness", "How sharp the game is drawn: so many pixels for each of the 3DS's, across and down. 0: as many as your window has room for, up to 9, as far as your graphics card is fast enough. 1: as on the 3DS, and made larger. 9 fills a 4K screen, for a fast graphics card.", &ViewSettings::sharpness, 0, 12},
};

constexpr struct {
    const char* name;
    const char* comment;
    int NewHudSettings::* value;
    int least, most;
} kNewHudNumbers[] = {
    {"size", "How large it is, in percent.", &NewHudSettings::size, 40, 150},
    {"across", "How far it is from the view's left edge, in percent of its width.", &NewHudSettings::across, 0, 50},
    {"down", "How far it is from the view's upper edge, and from its lower one, in percent of its height.", &NewHudSettings::down, 0, 30},
    {"behind", "How much of a corner is left while you are behind it, in percent: the upper left one not as the digits pulse, the lower left one also for a creature that fights you, the small map only for a creature. 100: it never gives way.", &NewHudSettings::behind, 0, 100},
    {"low_energy", "Without a full Energy Tank and with less energy than this, the two digits pulse in red. 0: they never do.", &NewHudSettings::low_energy, 0, 99},
    {"map_width", "The small map beside it, in the upper right corner: these stand in place of [map]'s small_width and the like. How wide it is, in percent of the view's width.", &NewHudSettings::map_width, 5, 100},
    {"map_height", "How high it is, in percent of the view's height.", &NewHudSettings::map_height, 5, 100},
    {"map_zoom", "How large its squares are, in percent of those on the 3DS.", &NewHudSettings::map_zoom, 25, 400},
    {"map_ground", "How much its background hides of the game, in percent.", &NewHudSettings::map_ground, 0, 100},
};
constexpr struct {
    const char* name;
    const char* comment;
    uint32_t NewHudSettings::* value;
} kNewHudColors[] = {
    {"text", "Its colors: red, green and blue as two hexadecimal digits each. This one is for numbers and lines.", &NewHudSettings::text},
    {"ground", "The dark behind it.", &NewHudSettings::ground},
    {"tank", "A full Energy Tank.", &NewHudSettings::tank},
    {"aeion", "The bar of Aeion, at its beginning and at its end.", &NewHudSettings::aeion},
    {"aeion_end", "", &NewHudSettings::aeion_end},
    {"spent", "What was just used up of it.", &NewHudSettings::spent},
    {"full", "The number of missiles or Power Bombs when she has all that she can carry.", &NewHudSettings::full},
    {"chosen", "The ability that the button starts.", &NewHudSettings::chosen},
    {"low", "The two digits with little energy.", &NewHudSettings::low},
    {"missiles", "The signs of what she fires, and of what is counted below.", &NewHudSettings::missiles},
    {"super_missiles", "", &NewHudSettings::super_missiles},
    {"power_bombs", "", &NewHudSettings::power_bombs},
    {"metroids", "The Metroid's sign while none is near.", &NewHudSettings::metroids},
    {"dna", "", &NewHudSettings::dna},
    {"power_beam", "The beams.", &NewHudSettings::power_beam},
    {"ice_beam", "", &NewHudSettings::ice_beam},
    {"wave_beam", "", &NewHudSettings::wave_beam},
    {"spazer_beam", "", &NewHudSettings::spazer_beam},
    {"plasma_beam", "", &NewHudSettings::plasma_beam},
    {"grapple_beam", "", &NewHudSettings::grapple_beam},
};
std::string color_text(uint32_t color) {
    char out[16];
    std::snprintf(out, sizeof out, "'#%06x'", unsigned(color));
    return out;
}

bool read_file(const std::string& path, std::string* text) {
    std::vector<uint8_t> data;
    if (!read_whole_file(path, &data))
        return false;
    text->assign(data.begin(), data.end());
    return true;
}

bool write_file(const std::string& path, const std::string& text) {
    return write_whole_file(path, text.data(), text.size());
}

std::string trim(const std::string& s) {
    const size_t first = s.find_first_not_of(" \t\r");
    return first == std::string::npos ? "" : s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
}

// The quoted text at `at`, and `at` moved past it. A 'literal' text is as written; a "basic" one has TOML's escapes, of
// which \u is not read.
std::optional<std::string> read_quoted(const std::string& line, size_t* at) {
    if (*at >= line.size() || (line[*at] != '\'' && line[*at] != '"'))
        return std::nullopt;
    const char quote = line[*at];
    std::string out;
    for (size_t i = *at + 1; i < line.size(); ++i) {
        if (line[i] == quote) {
            *at = i + 1;
            return out;
        }
        if (quote == '\'' || line[i] != '\\') {
            out += line[i];
            continue;
        }
        const std::string names = "\\\"ntr", means = "\\\"\n\t\r";
        const size_t escape = ++i < line.size() ? names.find(line[i]) : std::string::npos;
        if (escape == std::string::npos)
            return std::nullopt;
        out += means[escape];
    }
    return std::nullopt;
}

std::string quoted(const std::string& text) {
    if (text.find_first_of("'\n\r") == std::string::npos)
        return "'" + text + "'";
    std::string out = "\"";
    for (const char c : text) {
        if (c == '\\' || c == '"')
            out += '\\', out += c;
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else
            out += c;
    }
    return out + '"';
}

std::string control_line(const char* name, const std::vector<std::string>& values) {
    std::string list;
    for (const std::string& value : values)
        list += (list.empty() ? "" : ", ") + quoted(value);
    return std::string(name) + " = [" + list + "]";
}

std::string default_file() {
    const ControlSettings standard;
    std::string text = std::string(kGameSection) + kVideoSection + kSoundSection;
    for (const SoundSetting& s : kSounds)
        text += std::string("# ") + s.comment + "\n" + s.name + " = " + std::to_string(SoundSettings{}.*s.value) + "\n";
    text += kMessagesSection;
    for (const PlaceSetting& p : kPlaces)
        text += std::string("# ") + p.comment + "\n" + p.name + " = " + std::to_string(MessagePlace{}.*p.value) + "\n";
    text += kMapSection;
    for (const MapSetting& m : kMapNumbers)
        text += (*m.comment ? std::string("# ") + m.comment + "\n" : "") + m.name + " = " + std::to_string(MapSettings{}.*m.value) + "\n";
    text += kViewSection;
    for (const ViewSetting& v : kViewNumbers)
        text += std::string("# ") + v.comment + "\n" + v.name + " = " + std::to_string(ViewSettings{}.*v.value) + "\n";
    text += kNewHudSection;
    for (const auto& n : kNewHudNumbers)
        text += std::string("# ") + n.comment + "\n" + n.name + " = " + std::to_string(NewHudSettings{}.*n.value) + "\n";
    for (const auto& c : kNewHudColors)
        text += (*c.comment ? std::string("# ") + c.comment + "\n" : "") + c.name + " = " + color_text(NewHudSettings{}.*c.value) + "\n";
    text += kGiftsSection;
    text += kKeyboardSection;
    for (const ControlDefault& c : kControls)
        text += "# " + control_line(c.name, standard.keys[static_cast<size_t>(&c - kControls.data())]) + "\n";   // the page for the controls takes a keyboard without its table for one that isn't set up
    text += kGamepadSection;
    for (const ControlDefault& c : kControls)
        text += control_line(c.name, standard.buttons[static_cast<size_t>(&c - kControls.data())]) + "\n";
    text += kStickSection;
    for (const NumberSetting& n : kNumbers)
        text += std::string("# ") + n.comment + "\n" + n.name + " = " + std::to_string(standard.*n.value) + "\n";
    return text;
}

struct Line {
    enum Kind { Nothing, Table, Value, Bad } kind = Nothing;
    std::string name;          // the table's, or the key's
    size_t value = 0;          // where the value starts
    size_t after = 0;          // and what follows it, when it is text
    std::optional<std::string> text;
};

bool only_comment(const std::string& line, size_t at) {
    const std::string rest = trim(line.substr(at));
    return rest.empty() || rest[0] == '#';
}

Line read_line(const std::string& line) {
    Line out;
    if (only_comment(line, 0))
        return out;
    const size_t start = line.find_first_not_of(" \t");
    out.kind = Line::Bad;
    if (line[start] == '[') {
        const size_t close = line.find(']', start);
        if (close != std::string::npos && only_comment(line, close + 1)) {
            out.kind = Line::Table;
            out.name = trim(line.substr(start + 1, close - start - 1));
        }
        return out;
    }
    const size_t equals = line.find('=', start);
    if (equals == std::string::npos || equals == start)
        return out;
    out.kind = Line::Value;
    out.name = trim(line.substr(start, equals - start));
    out.value = line.find_first_not_of(" \t", equals + 1);
    if (out.value == std::string::npos)
        out.value = line.size();
    out.after = out.value;
    out.text = read_quoted(line, &out.after);
    if (out.text && !only_comment(line, out.after))
        out.text.reset();
    return out;
}

// A ['list', 'of texts'] on one line, or one text alone.
std::optional<std::vector<std::string>> read_list(const std::string& line, size_t at) {
    const auto skip = [&] { at = std::min(line.find_first_not_of(" \t", at), line.size()); };
    std::vector<std::string> out;
    if (at >= line.size() || line[at] != '[') {
        const auto text = read_quoted(line, &at);
        if (!text || !only_comment(line, at))
            return std::nullopt;
        return std::vector{*text};
    }
    for (++at, skip(); at < line.size() && line[at] != ']'; skip()) {
        const auto text = read_quoted(line, &at);
        if (!text)
            return std::nullopt;
        out.push_back(*text);
        skip();
        if (at < line.size() && line[at] == ',')
            ++at;
        else if (at >= line.size() || line[at] != ']')
            return std::nullopt;
    }
    if (at >= line.size() || !only_comment(line, at + 1))
        return std::nullopt;
    return out;
}

std::optional<int> read_number(const std::string& line, size_t at) {
    int value = 0;
    const char* const end = line.data() + line.size();
    const auto [stopped, error] = std::from_chars(line.data() + at, end, value);
    if (error != std::errc() || !only_comment(line, static_cast<size_t>(stopped - line.data())))
        return std::nullopt;
    return value;
}

// The file's lines, each without its line feed; a byte-order mark is dropped.
std::vector<std::string> split(const std::string& text) {
    std::vector<std::string> lines;
    size_t at = text.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0;
    for (size_t end; (end = text.find('\n', at)) != std::string::npos; at = end + 1)
        lines.push_back(text.substr(at, end - at));
    if (at < text.size())
        lines.push_back(text.substr(at));
    return lines;
}

const ControlDefault* control_named(const std::string& name) {
    const auto at = std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& c) { return name == c.name; });
    return at == kControls.end() ? nullptr : &*at;
}

const NumberSetting* number_named(const std::string& name) {
    const auto at = std::find_if(std::begin(kNumbers), std::end(kNumbers), [&](const NumberSetting& n) { return name == n.name; });
    return at == std::end(kNumbers) ? nullptr : at;
}

const PlaceSetting* place_named(const std::string& table, const std::string& name) {
    const auto at = std::find_if(std::begin(kPlaces), std::end(kPlaces), [&](const PlaceSetting& p) { return name == p.name; });
    return table != kMessages || at == std::end(kPlaces) ? nullptr : at;
}

const SoundSetting* sound_named(const std::string& table, const std::string& name) {
    const auto at = std::find_if(std::begin(kSounds), std::end(kSounds), [&](const SoundSetting& s) { return name == s.name; });
    return table != kSound || at == std::end(kSounds) ? nullptr : at;
}

const MapSetting* map_named(const std::string& table, const std::string& name) {
    const auto at = std::find_if(std::begin(kMapNumbers), std::end(kMapNumbers), [&](const MapSetting& m) { return name == m.name; });
    return table != kMapTable || at == std::end(kMapNumbers) ? nullptr : at;
}

const ViewSetting* view_named(const std::string& table, const std::string& name) {
    const auto at = std::find_if(std::begin(kViewNumbers), std::end(kViewNumbers), [&](const ViewSetting& v) { return name == v.name; });
    return table != kViewTable || at == std::end(kViewNumbers) ? nullptr : at;
}

bool is_one_gamepad(const std::string& table) { return table.starts_with(kOneGamepad); }

bool is_the_pages(const std::string& table, const std::string& name) {
    return table == kLayouts || (table == kGamepad && name == kHotkey) || (is_one_gamepad(table) && (name == kHotkey || name == kGamepadName));
}

bool is_control_setting(const std::string& table, const std::string& name) {
    return (is_one_gamepad(table) && (control_named(name) || name == kCirclePad)) || (table == kKeyboard && control_named(name)) ||
           (table == kGamepad && (control_named(name) || number_named(name) || name == kCirclePad));
}

void read_whole_number(const std::string& line, const Line& read, const std::string& at, const std::string& key, int least, int most, int* out,
                       std::vector<Message>* problems) {
    const auto value = read_number(line, read.value);
    if (value && *value >= least && *value <= most)
        *out = *value;
    else
        problems->push_back({"settings.bad_number", {{"line", at}, {"key", key}, {"least", std::to_string(least)}, {"most", std::to_string(most)}}});
}

// One line of [keyboard], [gamepad] or one gamepad's table. A name in a list that isn't a key or a button is left out of it.
void read_control(const std::string& line, const Line& read, const std::string& table, const std::string& at, ControlSettings* out,
                  std::vector<Message>* problems) {
    const std::string key = table + "." + read.name;
    GamepadControls* const own = is_one_gamepad(table) ? &out->gamepads[table.substr(std::string(kOneGamepad).size())] : nullptr;
    if (const ControlDefault* const control = control_named(read.name)) {
        const auto list = read_list(line, read.value);
        if (!list) {
            problems->push_back({"settings.bad_list", {{"line", at}, {"key", key}}});
            return;
        }
        const bool keyboard = table == kKeyboard;
        const auto number = control - kControls.data();
        std::vector<std::string>& names = own ? own->buttons[int(number)] : (keyboard ? out->keys : out->buttons)[static_cast<size_t>(number)];
        names.clear();
        for (const std::string& name : *list) {
            GamepadInput input;
            if (keyboard ? is_key(name) : read_gamepad_input(name, &input) && (input.held.empty() || may_be_two(static_cast<Control>(number))))
                names.push_back(name);
            else if (!input.held.empty())
                problems->push_back({"settings.not_two_buttons", {{"line", at}, {"key", key}, {"name", name}}});
            else
                problems->push_back({keyboard ? "settings.no_such_key" : "settings.no_such_button", {{"line", at}, {"key", key}, {"name", name}}});
        }
    } else if (const NumberSetting* const number = number_named(read.name)) {
        read_whole_number(line, read, at, key, number->least, number->most, &(out->*number->value), problems);
    } else if (read.text && (*read.text == "left" || *read.text == "right")) {
        (own ? own->circle_pad : out->circle_pad) = *read.text;
    } else {
        problems->push_back({"settings.bad_side", {{"line", at}, {"key", key}}});
    }
}

void read_language(const Line& read, const std::string& at, const std::string& key, const std::vector<std::string>& more, Settings* out, std::vector<Message>* problems) {
    for (const Language& language : kLanguages)
        if (read.text && *read.text == language.name) {
            out->language = language.console;
            return;
        }
    if (read.text && std::ranges::find(more, *read.text) != more.end()) return void(out->added_language = *read.text);
    problems->push_back({"settings.bad_language", {{"line", at}, {"key", key}}});
}

void read_gift_way(const Line& read, const std::string& at, const std::string& key, GiftSetting* out, std::vector<Message>* problems) {
    for (const auto& [name, way] : kGiftWays)
        if (read.text && *read.text == name) return void(*out = way);
    problems->push_back({"settings.bad_gifts", {{"line", at}, {"key", key}}});
}

// '#' and six hexadecimal digits.
void read_color(const Line& read, const std::string& at, const std::string& key, uint32_t* out, std::vector<Message>* problems) {
    const bool is_color = read.text && read.text->size() == 7 && (*read.text)[0] == '#' && read.text->find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos;
    if (is_color)
        *out = static_cast<uint32_t>(std::stoul(read.text->substr(1), nullptr, 16));
    else
        problems->push_back({"settings.bad_color", {{"line", at}, {"key", key}}});
}

void read_switch(const std::string& line, const Line& read, const std::string& at, const std::string& key, bool* out, std::vector<Message>* problems) {
    const std::string value = trim(line.substr(read.value, line.find('#', read.value) - read.value));
    if (value == "true" || value == "false")
        *out = value == "true";
    else
        problems->push_back({"settings.bad_switch", {{"line", at}, {"key", key}}});
}

// The line of that key in that table with this in the place of its value, or a new one below the table's name, or a new table at the end.
void change_value(std::vector<std::string>* lines, const std::string& table, const std::string& key, const std::string& value) {
    std::string in;
    std::optional<size_t> header;
    for (size_t i = 0; i < lines->size(); ++i) {
        std::string& line = (*lines)[i];
        const Line read = read_line(line);
        if (read.kind == Line::Table) {
            in = read.name;
            if (in == table && !header)
                header = i;
        } else if (read.kind == Line::Value && in == table && read.name == key) {
            size_t after = read.after;       // of a text; anything else goes up to its comment, with the blanks before that
            if (!read.text) {
                after = std::min(line.find('#', read.value), line.size());
                while (after > read.value && (line[after - 1] == ' ' || line[after - 1] == '\t' || line[after - 1] == '\r'))
                    --after;
            }
            line = line.substr(0, read.value) + value + line.substr(after);
            return;
        }
    }
    const std::string fresh = key + " = " + value;
    if (header)
        lines->insert(lines->begin() + static_cast<std::ptrdiff_t>(*header) + 1, (*lines)[*header].ends_with('\r') ? fresh + '\r' : fresh);
    else
        lines->insert(lines->end(), {"", "[" + table + "]", fresh});
}

std::string joined(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& line : lines)
        out += line + '\n';
    return out;
}

}  // namespace

Settings load_settings(const std::string& path, std::vector<Message>* problems, const std::vector<std::string>& more_languages) {
    Settings settings;
    if (!SDL_GetPathInfo(path.c_str(), nullptr)) {
        if (!write_file(path, default_file()))
            problems->push_back({"settings.not_written", {{"file", path}}});
        return settings;
    }
    std::string text;
    if (!read_file(path, &text)) {
        problems->push_back({"settings.unreadable", {{"file", path}}});
        return settings;
    }
    std::string table;
    std::set<std::string> seen;
    int number = 0;
    for (const std::string& line : split(text)) {
        const std::string at = std::to_string(++number);
        const Line read = read_line(line);
        if (read.kind == Line::Table) {
            table = read.name;
            settings.controls.keyboard_in_file |= table == kKeyboard;
            if (is_one_gamepad(table))
                settings.controls.gamepads[table.substr(std::string(kOneGamepad).size())];
        } else if (read.kind == Line::Bad) {
            problems->push_back({"settings.bad_line", {{"line", at}}});
        } else if (read.kind == Line::Value) {
            if (is_the_pages(table, read.name))
                continue;
            const std::string key = table.empty() ? read.name : table + "." + read.name;
            const bool dump = table == kTable && read.name == kDump, vsync = table == kVideo && read.name == kVsync, bloom = table == kVideo && read.name == kBloom;
            const bool language = table == kTable && read.name == kLanguage;
            const bool gifts = table == kGifts && read.name == kBags;
            const PlaceSetting* const place = place_named(table, read.name);
            const MapSetting* const map = map_named(table, read.name);
            const bool small = table == kMapTable && read.name == kSmall;
            const SoundSetting* const sound = sound_named(table, read.name);
            const ViewSetting* const view = view_named(table, read.name);
            bool* const view_switch = table != kViewTable ? nullptr : read.name == "full_screen" ? &settings.view.full_screen : read.name == "one" ? &settings.view.one : read.name == "wide" ? &settings.view.wide : read.name == "hud" ? &settings.view.hud : read.name == "new_hud" ? &settings.view.new_hud : read.name == "own_programs" ? &settings.view.own_programs : read.name == "sharp_letters" ? &settings.view.sharp_letters : nullptr;
            bool* const hud_moves = table == kNewHudTable && read.name == "motion" ? &settings.new_hud.motion : nullptr;
            const auto* const hud_number = std::ranges::find_if(kNewHudNumbers, [&](const auto& each) { return table == kNewHudTable && read.name == each.name; });
            const auto* const hud_color = std::ranges::find_if(kNewHudColors, [&](const auto& each) { return table == kNewHudTable && read.name == each.name; });
            const bool is_hud_number = hud_number != std::end(kNewHudNumbers), is_hud_color = hud_color != std::end(kNewHudColors);
            if (!dump && !vsync && !bloom && !language && !gifts && !place && !map && !small && !sound && !view && !view_switch && !hud_moves && !is_hud_number && !is_hud_color && !is_control_setting(table, read.name))
                problems->push_back({"settings.unknown_key", {{"line", at}, {"key", key}}});
            else if (!seen.insert(key).second)
                problems->push_back({"settings.repeated_key", {{"line", at}, {"key", key}}});
            else if (place)
                read_whole_number(line, read, at, key, place->least, place->most, &(settings.messages.*place->value), problems);
            else if (map)
                read_whole_number(line, read, at, key, map->least, map->most, &(settings.map.*map->value), problems);
            else if (view)
                read_whole_number(line, read, at, key, view->least, view->most, &(settings.view.*view->value), problems);
            else if (view_switch)
                read_switch(line, read, at, key, view_switch, problems);
            else if (hud_moves)
                read_switch(line, read, at, key, hud_moves, problems);
            else if (is_hud_number)
                read_whole_number(line, read, at, key, hud_number->least, hud_number->most, &(settings.new_hud.*hud_number->value), problems);
            else if (is_hud_color)
                read_color(read, at, key, &(settings.new_hud.*hud_color->value), problems);
            else if (small)
                read_switch(line, read, at, key, &settings.map.small, problems);
            else if (sound)
                read_whole_number(line, read, at, key, sound->least, sound->most, &(settings.sound.*sound->value), problems);
            else if (vsync)
                read_switch(line, read, at, key, &settings.vsync, problems);
            else if (bloom)
                read_switch(line, read, at, key, &settings.bloom, problems);
            else if (language)
                read_language(read, at, key, more_languages, &settings, problems);
            else if (gifts)
                read_gift_way(read, at, key, &settings.gifts, problems);
            else if (!dump)
                read_control(line, read, table, at, &settings.controls, problems);
            else if (read.text)
                settings.dump = *read.text;
            else
                problems->push_back({"settings.bad_value", {{"line", at}, {"key", key}}});
        }
    }
    return settings;
}

bool remember_asked(const std::string& path, const ControlSettings::Names& keys, const std::map<std::string, std::string>& gamepads) {
    std::string text;
    if (!read_file(path, &text))
        return false;
    std::vector<std::string> lines = split(text);
    std::set<std::string> tables;
    for (const std::string& line : lines)
        if (const Line read = read_line(line); read.kind == Line::Table)
            tables.insert(read.name);
    if (!tables.count(kKeyboard)) {
        const std::string table = std::string("[") + kKeyboard + "]";
        size_t header = 0;   // behind a #, as a new file has it, with the keys below
        while (header < lines.size() && trim(lines[header]) != "# " + table)
            ++header;
        if (header == lines.size())
            lines.insert(lines.end(), {"", ""}), ++header;
        lines[header] = table;
        size_t end = header + 1;
        while (end < lines.size() && read_line(lines[end]).kind != Line::Table)
            ++end;
        std::vector<std::string> missing;
        for (size_t i = 0; i < kControls.size(); ++i) {
            const std::string line = control_line(kControls[i].name, keys[i]), behind = std::string("# ") + kControls[i].name + " =";
            const auto last = lines.begin() + static_cast<std::ptrdiff_t>(end);
            const auto at = std::find_if(lines.begin() + static_cast<std::ptrdiff_t>(header), last, [&](const std::string& l) { return l.starts_with(behind); });
            if (at == last)
                missing.push_back(line);
            else
                *at = line;
        }
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(header) + 1, missing.begin(), missing.end());
    }
    for (const auto& [guid, name] : gamepads)
        if (!tables.count(kOneGamepad + guid))
            lines.insert(lines.end(), {"", std::string("[") + kOneGamepad + guid + "]", std::string(kGamepadName) + " = " + quoted(name)});
    const std::string out = joined(lines);
    return out == text || write_file(path, out);
}

bool remember_loudness(const std::string& path, const SoundSettings& sound) {
    std::string text;
    if (!read_file(path, &text))
        return false;
    std::vector<Message> told_at_the_start;
    const SoundSettings had = load_settings(path, &told_at_the_start).sound;
    std::vector<std::string> lines = split(text);
    bool changes = false;
    for (const SoundSetting& s : kSounds) {
        if (s.value == &SoundSettings::ahead || had.*s.value == sound.*s.value)
            continue;
        change_value(&lines, kSound, s.name, std::to_string(sound.*s.value));
        changes = true;
    }
    return !changes || write_file(path, joined(lines));
}

bool remember_gifts(const std::string& path, GiftSetting gifts) {
    std::string text;
    if (!read_file(path, &text))
        return false;
    std::vector<Message> told_at_the_start;
    if (load_settings(path, &told_at_the_start).gifts == gifts)
        return true;
    std::vector<std::string> lines = split(text);
    for (const auto& [name, way] : kGiftWays)
        if (way == gifts)
            change_value(&lines, kGifts, kBags, quoted(name));
    return write_file(path, joined(lines));
}

bool remember_view(const std::string& path, const ViewSettings& view) {
    std::string text;
    if (!read_file(path, &text))
        return false;
    std::vector<Message> told_at_the_start;
    const ViewSettings had = load_settings(path, &told_at_the_start).view;
    std::vector<std::string> lines = split(text);
    bool changes = had.sharpness != view.sharpness;
    if (changes)
        change_value(&lines, kViewTable, "sharpness", std::to_string(view.sharpness));
    for (const auto& [name, value] : {std::pair{"full_screen", &ViewSettings::full_screen}, {"new_hud", &ViewSettings::new_hud}, {"sharp_letters", &ViewSettings::sharp_letters}, {"wide", &ViewSettings::wide}})
        if (had.*value != view.*value) {
            change_value(&lines, kViewTable, name, view.*value ? "true" : "false");
            changes = true;
        }
    return !changes || write_file(path, joined(lines));
}

bool reset_settings(const std::string& path) {
    std::string text, table;
    if (!read_file(path, &text))
        return false;
    std::vector<std::string> lines = split(default_file());
    for (const std::string& line : split(text)) {
        const Line read = read_line(line);
        if (read.kind == Line::Table)
            table = read.name;
        else if (read.kind == Line::Value && table == kTable && read.text && (read.name == kDump || read.name == kLanguage))
            change_value(&lines, kTable, read.name, quoted(*read.text));
    }
    return write_file(path, joined(lines));
}

bool remember_dump(const std::string& path, const std::string& dump) {
    std::string text;
    if (!read_file(path, &text))
        return false;
    std::vector<std::string> lines = split(text);
    change_value(&lines, kTable, kDump, quoted(dump));
    return write_file(path, joined(lines));
}

}  // namespace msr

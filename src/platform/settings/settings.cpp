#include "platform/settings/settings.h"

#include <SDL3/SDL.h>

#include <optional>

namespace msr {
namespace {

constexpr const char* kTable = "game";
constexpr const char* kDump = "dump";
constexpr const char* kDefaultFile =
    "# Settings for the Metroid: Samus Returns rebuild. Delete a line, or this whole file, to go back to the default.\n"
    "\n"
    "[game]\n"
    "# Your own decrypted dump of the game (.3ds, .cci, .cxi or .cia), as a full path in 'single quotes'.\n"
    "# Starting the program with --dump changes it.\n"
    "dump = ''\n";

bool read_file(const std::string& path, std::string* text) {
    size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    if (!data)
        return false;
    text->assign(static_cast<const char*>(data), size);
    SDL_free(data);
    return true;
}

// Written beside the file and moved over it, so that a full disk leaves the old one whole.
bool write_file(const std::string& path, const std::string& text) {
    const std::string fresh = path + ".new";
    if (SDL_SaveFile(fresh.c_str(), text.data(), text.size()) && SDL_RenamePath(fresh.c_str(), path.c_str()))
        return true;
    SDL_RemovePath(fresh.c_str());
    return false;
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

}  // namespace

Settings load_settings(const std::string& path, std::vector<Message>* problems) {
    Settings settings;
    if (!SDL_GetPathInfo(path.c_str(), nullptr)) {
        if (!write_file(path, kDefaultFile))
            problems->push_back({"settings.not_written", {{"file", path}}});
        return settings;
    }
    std::string text;
    if (!read_file(path, &text)) {
        problems->push_back({"settings.unreadable", {{"file", path}}});
        return settings;
    }
    std::string table;
    bool have_dump = false;
    int number = 0;
    for (const std::string& line : split(text)) {
        const std::string at = std::to_string(++number);
        const Line read = read_line(line);
        if (read.kind == Line::Table) {
            table = read.name;
        } else if (read.kind == Line::Bad) {
            problems->push_back({"settings.bad_line", {{"line", at}}});
        } else if (read.kind == Line::Value) {
            const std::string key = table.empty() ? read.name : table + "." + read.name;
            if (table != kTable || read.name != kDump) {
                problems->push_back({"settings.unknown_key", {{"line", at}, {"key", key}}});
            } else if (have_dump) {
                problems->push_back({"settings.repeated_key", {{"line", at}, {"key", key}}});
            } else {
                have_dump = true;
                if (read.text)
                    settings.dump = *read.text;
                else
                    problems->push_back({"settings.bad_value", {{"line", at}, {"key", key}}});
            }
        }
    }
    return settings;
}

bool remember_dump(const std::string& path, const std::string& dump) {
    std::string text;
    if (!read_file(path, &text))
        return false;
    std::vector<std::string> lines = split(text);
    const std::string fresh = std::string(kDump) + " = " + quoted(dump);
    std::string table;
    std::optional<size_t> header;
    bool done = false;
    for (size_t i = 0; i < lines.size() && !done; ++i) {
        const Line read = read_line(lines[i]);
        if (read.kind == Line::Table) {
            table = read.name;
            if (table == kTable && !header)
                header = i;
        } else if (read.kind == Line::Value && table == kTable && read.name == kDump) {
            const std::string kept = read.text ? lines[i].substr(read.after) : lines[i].ends_with('\r') ? "\r" : "";
            lines[i] = lines[i].substr(0, read.value) + quoted(dump) + kept;
            done = true;
        }
    }
    if (!done && header) {
        const auto after = lines.begin() + static_cast<std::ptrdiff_t>(*header) + 1;
        lines.insert(after, lines[*header].ends_with('\r') ? fresh + '\r' : fresh);
    } else if (!done) {
        lines.insert(lines.end(), {"", std::string("[") + kTable + "]", fresh});
    }
    std::string out;
    for (const std::string& line : lines)
        out += line + '\n';
    return write_file(path, out);
}

}  // namespace msr

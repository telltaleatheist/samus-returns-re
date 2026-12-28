#include "platform/text/strings.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <vector>

namespace msr {
namespace {

using Row = std::vector<std::string>;

// CSV as spreadsheets write it: a quoted cell may hold commas, line breaks and "" for a quote.
std::vector<Row> parse_csv(const std::string& csv) {
    std::vector<Row> rows;
    Row row;
    std::string cell;
    bool quoted = false;
    const auto end_row = [&] {
        row.push_back(std::move(cell));
        cell.clear();
        if (row.size() > 1 || !row[0].empty())
            rows.push_back(std::move(row));
        row.clear();
    };
    size_t i = csv.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0;   // the byte-order mark Excel wants
    for (; i < csv.size(); ++i) {
        const char c = csv[i];
        if (quoted) {
            if (c != '"')
                cell += c;
            else if (i + 1 < csv.size() && csv[i + 1] == '"')
                cell += csv[++i];
            else
                quoted = false;
        } else if (c == '"') {
            quoted = true;
        } else if (c == ',') {
            row.push_back(std::move(cell));
            cell.clear();
        } else if (c == '\n') {
            end_row();
        } else if (c != '\r') {
            cell += c;
        }
    }
    end_row();
    return rows;
}

}  // namespace

bool Strings::load(const std::string& path, const std::string& language) { return load(path, language, true); }
bool Strings::load_only(const std::string& path, const std::string& language) { return load(path, language, false); }

bool Strings::load(const std::string& path, const std::string& language, bool or_english) {
    rows_.clear();
    size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    if (!data)
        return false;
    const std::vector<Row> rows = parse_csv(std::string(static_cast<const char*>(data), size));
    SDL_free(data);
    if (rows.empty())
        return false;

    const Row& header = rows[0];
    const auto column = [&header](const std::string& name) {
        return static_cast<size_t>(std::find(header.begin(), header.end(), name) - header.begin());
    };
    const size_t key = column("key"), english = column("en"), wanted = column(language);
    if (key == header.size() || english == header.size())
        return false;
    const auto cell = [](const Row& row, size_t at) { return at < row.size() ? row[at] : std::string(); };
    for (size_t r = 1; r < rows.size(); ++r) {
        const std::string translated = cell(rows[r], wanted);
        if (!translated.empty() || or_english) rows_[cell(rows[r], key)] = translated.empty() ? cell(rows[r], english) : translated;
    }
    return true;
}

std::string Strings::text(const Message& message) const {
    const auto row = rows_.find(message.key);
    if (row == rows_.end())
        return message.key;
    // One pass, so that a { in a file's name is never taken for a place.
    const std::string& line = row->second;
    std::string out;
    for (size_t i = 0; i < line.size();) {
        const size_t close = line[i] == '{' ? line.find('}', i) : std::string::npos;
        const auto arg = close == std::string::npos ? message.args.end() : message.args.find(line.substr(i + 1, close - i - 1));
        if (arg == message.args.end()) {
            out += line[i++];
        } else {
            out += arg->second;
            i = close + 1;
        }
    }
    return out;
}

}  // namespace msr

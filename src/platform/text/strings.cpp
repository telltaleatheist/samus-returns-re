#include "platform/text/strings.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <vector>

#include "platform/text/csv.h"

namespace msr {
bool Strings::load(const std::string& path, const std::string& language) { return load(path, language, true); }
bool Strings::load_only(const std::string& path, const std::string& language) { return load(path, language, false); }

bool Strings::load(const std::string& path, const std::string& language, bool or_english) {
    rows_.clear();
    size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    if (!data)
        return false;
    const std::vector<CsvRow> rows = parse_csv(std::string(static_cast<const char*>(data), size)).rows;
    SDL_free(data);
    if (rows.empty())
        return false;

    const std::vector<std::string>& header = rows[0].cells;
    const auto column = [&header](const std::string& name) {
        return static_cast<size_t>(std::find(header.begin(), header.end(), name) - header.begin());
    };
    const size_t key = column("key"), english = column("en"), wanted = column(language);
    if (key == header.size() || english == header.size())
        return false;
    const auto cell = [](const CsvRow& row, size_t at) { return at < row.cells.size() ? row.cells[at] : std::string(); };
    for (size_t r = 1; r < rows.size(); ++r) {
        const std::string translated = cell(rows[r], wanted);
        if (!translated.empty() || or_english) rows_[cell(rows[r], key)] = translated.empty() ? cell(rows[r], english) : translated;
    }
    return true;
}

std::vector<std::string> Strings::keys_with(const std::string& start) const {
    std::vector<std::string> keys;
    for (auto row = rows_.lower_bound(start); row != rows_.end() && row->first.rfind(start, 0) == 0; ++row) keys.push_back(row->first);
    return keys;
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

#include "platform/text/csv.h"

#include <cstddef>
#include <utility>

namespace msr {

Csv parse_csv(const std::string& csv, bool any_separator) {
    Csv out;
    CsvRow row{1, {}};
    std::string cell;
    bool quoted = false;
    size_t i = csv.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0;
    char separator = ',';
    if (any_separator)
        if (const size_t first = csv.find_first_of(",;\t\n", i); first != csv.npos && csv[first] != '\n') separator = csv[first];
    const auto end_row = [&] {
        row.cells.push_back(std::move(cell));
        cell.clear();
        const int next = row.number + 1;
        if (row.cells.size() > 1 || !row.cells[0].empty()) out.rows.push_back(std::move(row));
        row = {next, {}};
    };
    for (; i < csv.size(); ++i) {
        const char c = csv[i];
        if (quoted) {
            if (c != '"') cell += c;
            else if (i + 1 < csv.size() && csv[i + 1] == '"') cell += csv[++i];
            else quoted = false;
        } else if (c == '"') {
            quoted = true;
        } else if (c == separator) {
            row.cells.push_back(std::move(cell));
            cell.clear();
        } else if (c == '\n') {
            end_row();
        } else if (c != '\r') {
            cell += c;
        }
    }
    end_row();
    out.is_whole = !quoted;
    return out;
}

std::string csv_cell(const std::string& text) {
    if (text.find_first_of(",;\t\"\r\n") == text.npos && (text.empty() || (text.front() != ' ' && text.back() != ' '))) return text;
    std::string out = "\"";
    for (const char c : text) out += c == '"' ? std::string("\"\"") : std::string(1, c);
    return out + '"';
}

}  // namespace msr

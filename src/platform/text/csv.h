// Tables as spreadsheets write them. docs/translating.md.
#pragma once
#include <string>
#include <vector>

namespace msr {

struct CsvRow {
    int number;                        // as the spreadsheet counts it: from 1, also those that are empty
    std::vector<std::string> cells;
};
struct Csv {
    std::vector<CsvRow> rows;          // without the empty ones
    bool is_whole = true;              // false: the last cell's quotes never end
};

// A quoted cell may hold separators, line breaks and "" for a quote. The mark before UTF-8 is left out. `any_separator`: semicolons or tabs, if the first
// row has one of those before it has a comma, as Excel writes where a comma is in numbers.
Csv parse_csv(const std::string& csv, bool any_separator = false);

// The cell as it stands in a file: in quotes where it must be.
std::string csv_cell(const std::string& text);

}  // namespace msr

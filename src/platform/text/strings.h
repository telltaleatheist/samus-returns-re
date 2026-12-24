// The string table: every line of text the program shows is a row of shared/strings.csv, found by its key.
// docs/config.md, "Text".
#pragma once
#include <map>
#include <string>

namespace msr {

// A line of the table and what goes in its {places}: how code says something without holding the words.
struct Message {
    std::string key;
    std::map<std::string, std::string> args;
};

class Strings {
public:
    // Reads the table's `language` column; a cell left empty takes the English one. False when the file can't be read or
    // has no key or English column. `path` is UTF-8.
    bool load(const std::string& path, const std::string& language = "en");

    // The message's text with its places filled in; the key itself when the table has no such row, and a place nobody
    // filled as it is written, so that a gap shows.
    std::string text(const Message& message) const;

private:
    std::map<std::string, std::string> rows_;
};

}  // namespace msr

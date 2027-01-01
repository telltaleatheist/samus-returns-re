// The game's texts in a table of the player's own, texts.csv in the write folder: written from their copy when they ask, and read in the place of the
// game's. Without that file nothing changes. docs/translating.md.
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "platform/text/strings.h"

namespace msr {

namespace file { class Registry; }

inline constexpr const char* kPlayerTexts = "texts.csv";

class PlayerTexts {
 public:
    // Takes the table's rows. No file is no problem; of one that can't be read as a table nothing is taken, and `problems` says why. `path` is UTF-8.
    void read(const std::string& path, std::vector<Message>* problems);
    // The columns that are no language of the game's.
    const std::vector<std::string>& added_languages() const { return added_; }
    // One of those, for all that is asked from now on. Empty: each language has its own column.
    void use_added(const std::string& name) { in_use_ = name; }
    // What is wrong in the column for that language, each with its row: those texts are left out. `known`: the keys that a row can have.
    std::vector<Message> check(int language, const std::vector<std::string>& known) const;

    // Every character that the texts in the column for that language have, each once.
    std::u16string letters(int language) const;

    // Empty: no such row, an empty cell, or one that is left out.
    std::u16string find(const std::string& key, int language) const;

 private:
    struct Row {
        int number;
        std::map<std::string, std::string> texts;   // by the column
    };
    std::string column_for(int language) const;

    std::map<std::string, Row> rows_;
    std::vector<std::pair<std::string, int>> repeated_;   // keys that were there before, and the rows that don't count
    std::vector<std::string> added_;
    std::string in_use_;
};

// The keys of all texts that the table can have: the game's, and those that are ours alone. `strings`: the program's own table.
std::vector<std::string> keys_of_texts(const file::Registry& devices, const Strings& strings);

// Writes the table from the player's copy, with our words where the program shows those (`own_table`: the path of our table). Never over a file that is
// there. False with the reason in `why`.
bool write_texts(const file::Registry& devices, const Strings& strings, const std::string& own_table, const std::string& path, Message* why);

}  // namespace msr

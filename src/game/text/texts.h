// What the game says: one file of texts per language, looked up by key. docs/texts.md.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "game/base/string_id.h"
#include "game/file/devices.h"

namespace msr::text {

// The game's own numbers for the files. 7 is English again, for a console set to Portuguese.
enum Language : int { kStudioEnglish = 0, kEnglish = 1, kGerman = 2, kItalian = 3, kFrench = 4, kJapanese = 5, kSpanish = 6, kPortuguese = 7, kDutch = 8 };

int language_of_console(int console);      // in 0x11F844, from the 3DS's number: 0 Japanese, 1 English, 2 French ... 9 Portuguese
const char* language_file(int language);   // 0x1406CC
const char* language_name(int language);   // 0x2F3EAC, as scripts know it; empty for none

// A number written with a point, as that language writes it: with a comma, and a space before the percent sign. In the
// original of Texts, for its own language. 0x2F3BC4
std::string number_in(int language, std::string_view number);

// Each key of a language's file with its text, in the file's order, without the credits. Ours alone.
std::vector<std::pair<std::string, std::u16string>> texts_in_file(const file::Registry& devices, int language);

std::u16string widen(std::string_view text);     // 0x19157C, at most 256 characters

// The one at 0x76F250.
class Texts {
 public:
    explicit Texts(const file::Registry* devices) : devices_(devices) {}   // 0x149334

    void start(int console);                             // 0x11F844: once, at boot
    void use(int language);                              // 0x2F3B0C: another language, unless it is the one in use
    // The texts of one file, instead of those before. `credits_only`: the texts stay, and only the credits' lines are replaced.
    void load(const char* path, bool credits_only);      // 0x1345DC

    // The key's text; for a key without one, the key between "[!:" and "]". Nothing before start().
    std::u16string find(const StringId& key) const;      // 0x183F70
    // A label's text with its keys replaced: a key goes from # to the next # or the end.
    std::u16string with_keys(std::u16string_view text) const;   // in 0x503A9C

    struct CreditsLine {
        std::u16string text;     // +0x00
        bool after_end;          // +0x14, this line or one before it is the end
        bool title;              // +0x15
        bool subtitle;           // +0x16
    };
    const std::vector<CreditsLine>& credits() const { return credits_; }
    bool credits_end() const { return credits_end_; }
    int language() const { return language_; }
    size_t count() const { return texts_.size(); }

 private:
    void add_credits_line(const StringId& key, std::u16string text);       // 0x149024

    const file::Registry* devices_;
    std::unordered_map<uint32_t, std::u16string> texts_;   // +0x04, by the key's hash
    // +0x30 not kept, 1 byte: a credits line sets it to 0
    // +0x34 not kept, 4 bytes: loading sets it to 0
    std::vector<CreditsLine> credits_;                     // +0x40, their number at +0x38
    bool credits_end_ = false;                             // +0x3C
    bool started_ = false;                                 // +0x3D
    int language_ = 0x7FFFFFFF;                            // +0x1040, none yet
};

// A text of ours in the place of the game's with that key, in a language of the game's; empty: the game's own. Not set: the game's own in all. docs/texts.md, "Texts of ours".
extern std::function<std::u16string(const char* key, int language)> g_own_text;

extern Texts* g_texts;   // @ 0x0076F250
// The language to start with, by the 3DS's number for it. Ours alone: the original asks the console. The player's setting.
extern int g_console_language;

}  // namespace msr::text

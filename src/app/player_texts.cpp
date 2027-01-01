#include "app/player_texts.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <optional>
#include <set>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>

#include "app/own_texts.h"
#include "game/text/button_signs.h"
#include "game/text/texts.h"
#include "platform/fs/whole_file.h"
#include "platform/text/csv.h"

namespace msr {
namespace {

constexpr int kLanguages[] = {text::kEnglish, text::kFrench, text::kGerman, text::kItalian, text::kSpanish, text::kDutch, text::kJapanese};
constexpr const char* kKey = "key";
constexpr const char* kContext = "context";
constexpr std::string_view kOurs = "game.";
constexpr const char* kPictures[] = {"A_ALT", "START"};                                                   // the two that the game's texts have
constexpr const char* kErrors[] = {"#NAME?", "#REF!", "#VALUE!", "#N/A", "#DIV/0!", "#NUM!", "#NULL!"};   // what a spreadsheet makes of a text that it took for a sum
constexpr struct { char16_t sign; const char* name; } kSigns[] = {
    {0x262F, "texts.sign.a"}, {0x2630, "texts.sign.b"}, {0x2636, "texts.sign.x"}, {0x2635, "texts.sign.y"}, {0x262E, "texts.sign.l"}, {0x26AD, "texts.sign.r"},
    {0x2631, "button.dpup"}, {0x2632, "button.dpdown"}, {0x2634, "button.dpleft"}, {0x2633, "button.dpright"}, {0x2637, "texts.sign.circle_pad"}};

// Nothing: it isn't UTF-8, or a character has no place in the game's 16 bits.
std::optional<std::u16string> widened(const std::string& utf8) {
    std::u16string wide;
    const char* at = utf8.data();
    for (size_t left = utf8.size(); left;) {
        const Uint32 each = SDL_StepUTF8(&at, &left);
        if (each == SDL_INVALID_UNICODE_CODEPOINT || each > 0xFFFF || !each) return std::nullopt;
        wide += char16_t(each);
    }
    return wide;
}

std::string narrow(std::u16string_view wide) {
    std::string utf8;
    for (const char16_t each : wide) {
        char bytes[4];
        utf8.append(bytes, SDL_UCS4ToUTF8(each, bytes));
    }
    return utf8;
}

bool is_utf8(const std::string& text) {
    const char* at = text.data();
    for (size_t left = text.size(); left;)
        if (const Uint32 each = SDL_StepUTF8(&at, &left); each == SDL_INVALID_UNICODE_CODEPOINT || !each) return false;
    return true;
}

std::string trimmed(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r\n"), last = text.find_last_not_of(" \t\r\n");
    return first == text.npos ? std::string() : text.substr(first, last - first + 1);
}

// The text as the game takes it, each {place} as its sign. Nothing, with the reason in `why`, if a code in it is broken.
std::optional<std::u16string> read_codes(const std::string& cell, Message* why) {
    if (std::ranges::find(kErrors, trimmed(cell)) != std::end(kErrors)) return *why = {"texts.wrong.error", {{"what", trimmed(cell)}}}, std::nullopt;
    const auto wide = widened(cell);
    if (!wide) return *why = {"texts.wrong.character", {}}, std::nullopt;
    std::u16string out;
    for (size_t i = 0; i < wide->size(); ++i) {
        const char16_t c = (*wide)[i], next = i + 1 < wide->size() ? (*wide)[i + 1] : u'\0';
        if (c == u'\r') continue;
        if ((c < 0x20 && c != u'\n') || (c >= 0xE000 && c < 0xF900)) return *why = {"texts.wrong.character", {}}, std::nullopt;
        if (c == u'@' && next != u'[') {
            if (next != u'|' && next != u'@') return *why = {"texts.wrong.at", {}}, std::nullopt;
            out += c, out += next, ++i;
        } else if (c == u'@' || c == u'{') {
            const size_t from = c == u'@' ? i + 2 : i + 1, end = wide->find(c == u'@' ? u']' : u'}', from);
            const std::string name = narrow(std::u16string_view(*wide).substr(from, end == wide->npos ? end : end - from));
            const auto place = c == u'{' && end != wide->npos ? sign_of_place(name) : std::nullopt;
            if (c == u'{' && !place) return *why = {"texts.wrong.place", {{"name", "{" + name + "}"}}}, std::nullopt;
            if (c == u'@' && (end == wide->npos || std::ranges::find(kPictures, name) == std::end(kPictures))) return *why = {"texts.wrong.picture", {{"name", name}}}, std::nullopt;
            if (place) out += *place;
            else out.append(*wide, i, end + 1 - i);
            i = end;
        } else {
            out += c;
        }
    }
    return out;
}

// What a translator has to know of a text: how long its lines are in the game's languages, and what the codes in it are.
std::string context_of(const std::vector<std::u16string>& texts, const Strings& strings) {
    size_t longest = 0;
    std::set<char16_t> signs;
    bool has_line = false, has_page = false, has_place = false, has_picture[std::size(kPictures)] = {};
    for (const std::u16string& text : texts) {
        size_t line = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            const char16_t c = text[i];
            const bool is_page = c == u'@' && i + 1 < text.size() && text[i + 1] == u'|';
            line = is_page || c == u'|' ? 0 : line + 1, longest = std::max(longest, line);
            has_page |= is_page, has_line |= c == u'|' && (!i || text[i - 1] != u'@'), has_place |= c == u'{';
            i += is_page;
            if (c >= 0x2600 && c < 0x2700) signs.insert(c);
        }
        for (size_t i = 0; i < std::size(kPictures); ++i) has_picture[i] |= narrow(text).find(std::string("@[") + kPictures[i] + "]") != std::string::npos;
    }
    std::string out = strings.text({"texts.context.longest", {{"count", std::to_string(longest)}}});
    const auto add = [&](const Message& message) { out += " " + strings.text(message); };
    if (has_line) add({"texts.context.line", {}});
    if (has_page) add({"texts.context.page", {}});
    for (const auto& [sign, name] : kSigns)
        if (signs.contains(sign)) add({"texts.context.button", {{"sign", narrow({&sign, 1})}, {"button", strings.text({name, {}})}}});
    for (size_t i = 0; i < std::size(kPictures); ++i)
        if (has_picture[i]) add({"texts.context.button", {{"sign", std::string("@[") + kPictures[i] + "]"}, {"button", strings.text({i ? "texts.sign.start" : "texts.sign.a", {}})}}});
    if (has_place) add({"texts.context.place", {}});
    return out;
}

}  // namespace

void PlayerTexts::read(const std::string& path, std::vector<Message>* problems) {
    rows_.clear(), repeated_.clear(), added_.clear();
    std::error_code error;
    if (!std::filesystem::exists(std::u8string(path.begin(), path.end()), error) && !error) return;
    std::vector<uint8_t> bytes;
    if (!read_whole_file(path, &bytes)) return problems->push_back({"texts.unreadable", {{"file", path}}});
    const std::string all(bytes.begin(), bytes.end());
    if (!is_utf8(all)) return problems->push_back({"texts.not_utf8", {{"file", path}}});
    const Csv table = parse_csv(all, true);
    if (!table.is_whole) return problems->push_back({"texts.open_quotes", {{"file", path}, {"row", std::to_string(table.rows.back().number)}}});
    std::vector<std::string> columns;
    if (!table.rows.empty())
        for (const std::string& each : table.rows[0].cells) columns.push_back(trimmed(each));
    const size_t key = size_t(std::ranges::find(columns, kKey) - columns.begin());
    if (key == columns.size()) return problems->push_back({"texts.no_key", {{"file", path}}});
    for (const std::string& each : columns)
        if (!each.empty() && each != kKey && each != kContext && std::ranges::none_of(kLanguages, [&](int known) { return each == column_of(known); }) && std::ranges::find(added_, each) == added_.end())
            added_.push_back(each);
    for (size_t r = 1; r < table.rows.size(); ++r) {
        const CsvRow& from = table.rows[r];
        const std::string name = key < from.cells.size() ? trimmed(from.cells[key]) : std::string();
        if (name.empty()) continue;
        const auto [row, is_new] = rows_.try_emplace(name, Row{from.number, {}});
        if (!is_new) {
            repeated_.emplace_back(name, from.number);
            continue;
        }
        for (size_t i = 0; i < from.cells.size() && i < columns.size(); ++i)
            if (i != key && !columns[i].empty() && !from.cells[i].empty()) row->second.texts.emplace(columns[i], from.cells[i]);
    }
}

std::string PlayerTexts::column_for(int language) const { return in_use_.empty() ? column_of(language) : in_use_; }

std::vector<Message> PlayerTexts::check(int language, const std::vector<std::string>& known) const {
    std::map<int, Message> by_row;
    const std::set<std::string> keys(known.begin(), known.end());
    const auto add = [&](int row, const Message& message) {
        by_row[row] = message;
        by_row[row].args["row"] = std::to_string(row);
    };
    for (const auto& [key, row] : rows_) {
        Message why;
        if (!keys.contains(key)) {
            add(row.number, {"texts.no_such_key", {{"key", key}}});
        } else if (const auto cell = row.texts.find(column_for(language)); cell != row.texts.end() && !read_codes(cell->second, &why)) {
            why.args["key"] = key, why.args["column"] = cell->first;
            add(row.number, why);
        }
    }
    for (const auto& [key, row] : repeated_) add(row, {"texts.repeated_key", {{"key", key}}});
    std::vector<Message> out;
    for (auto& [row, message] : by_row) out.push_back(std::move(message));
    return out;
}

std::u16string PlayerTexts::letters(int language) const {
    std::set<char16_t> all;
    for (const auto& [key, row] : rows_)
        for (const char16_t each : find(key, language))
            if (each > 0x20 && (each < text::kOwnSigns || each >= text::kOwnSignsEnd)) all.insert(each);
    return {all.begin(), all.end()};
}

std::u16string PlayerTexts::find(const std::string& key, int language) const {
    const auto row = rows_.find(key);
    if (row == rows_.end()) return {};
    const auto cell = row->second.texts.find(column_for(language));
    Message why;
    return cell == row->second.texts.end() ? std::u16string() : read_codes(cell->second, &why).value_or(std::u16string());
}

std::vector<std::string> keys_of_texts(const file::Registry& devices, const Strings& strings) {
    std::vector<std::string> keys;
    std::set<std::string> there;
    for (const int language : kLanguages)
        for (const auto& [key, text] : text::texts_in_file(devices, language))
            if (there.insert(key).second) keys.push_back(key);
    for (const std::string& each : strings.keys_with(std::string(kOurs)))
        if (const std::string key = each.substr(kOurs.size()); there.insert(key).second) keys.push_back(key);
    return keys;
}

bool write_texts(const file::Registry& devices, const Strings& strings, const std::string& own_table, const std::string& path, Message* why) {
    std::error_code error;
    if (std::filesystem::exists(std::u8string(path.begin(), path.end()), error) || error) return *why = {"texts.there_already", {{"file", path}}}, false;
    std::vector<std::unordered_map<std::string, std::u16string>> texts;
    std::string out = "\xEF\xBB\xBF" + std::string(kKey) + "," + kContext;
    for (const int language : kLanguages) {
        out += std::string(",") + column_of(language);
        const auto all = text::texts_in_file(devices, language);
        texts.emplace_back(all.begin(), all.end());
        Strings ours;
        ours.load_only(own_table, column_of(language));
        for (const std::string& key : ours.keys_with(std::string(kOurs)))
            if (const auto text = widened(ours.text({key, {}}))) texts.back()[key.substr(kOurs.size())] = *text;
    }
    out += "\r\n";
    for (const std::string& key : keys_of_texts(devices, strings)) {
        std::vector<std::u16string> row;
        std::string cells;
        for (const auto& language : texts) {
            const auto text = language.find(key);
            row.push_back(text == language.end() ? std::u16string() : text->second);
            cells += "," + csv_cell(narrow(row.back()));
        }
        row.pop_back();   // Japanese has other lengths
        out += csv_cell(key) + "," + csv_cell(context_of(row, strings)) + cells + "\r\n";
    }
    if (!write_whole_file(path, out.data(), out.size())) return *why = {"texts.not_written", {{"file", path}}}, false;
    return true;
}

}  // namespace msr

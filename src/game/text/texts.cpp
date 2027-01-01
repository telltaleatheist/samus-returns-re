#include "game/text/texts.h"

#include <algorithm>
#include <cstring>
#include <optional>
#include <unordered_set>

namespace msr::text {

Texts* g_texts = nullptr;
int g_console_language = 1;
std::function<std::u16string(const char* key, int language)> g_own_text;

namespace {

// 0x1D1054 for "s" and "w": characters up to a zero. FIX (A): nothing when the file ends first.
template <typename Char>
std::optional<std::basic_string<Char>> read_text(file::Bytes from, size_t* at) {
    std::basic_string<Char> text;
    for (; *at + sizeof(Char) <= from.size();) {
        Char c;
        std::memcpy(&c, from.data() + *at, sizeof c);
        *at += sizeof c;
        if (c == 0)
            return text;
        text += c;
    }
    return std::nullopt;
}

}  // namespace

int language_of_console(int console) {
    static constexpr int kOfConsole[] = {kJapanese, kEnglish, kFrench, kGerman, kItalian, kSpanish, kEnglish, kEnglish, kDutch, kPortuguese};
    return console >= 0 && console < 10 ? kOfConsole[console] : kEnglish;
}

const char* language_file(int language) {
    static constexpr const char* kFiles[] = {"system/localization/mse_english.txt", "system/localization/us_english.txt", "system/localization/eu_german.txt",
                                             "system/localization/eu_italian.txt",  "system/localization/us_french.txt",  "system/localization/japanese.txt",
                                             "system/localization/us_spanish.txt",  "system/localization/us_english.txt", "system/localization/eu_dutch.txt"};
    return language >= 0 && language < 9 ? kFiles[language] : "us_english";   // no such file
}

const char* language_name(int language) {
    static constexpr const char* kNames[] = {"MSE_ENGLISH", "ENGLISH", "GERMAN", "ITALIAN", "FRENCH", "JAPANESE", "SPANISH", "PORTUGUESE", "DUTCH"};
    return language >= 0 && language < 9 ? kNames[language] : "";
}

std::string number_in(int language, std::string_view number) {
    // The names it asks for include Europe's French and Spanish, but this version's are America's and keep the point.
    const bool has_comma = language == kGerman || language == kItalian || language == kDutch;
    std::string written;
    bool in_number = false;
    for (const char c : number) {
        const bool is_digit = c >= '0' && c <= '9';
        in_number |= is_digit;
        if (in_number && c == '%') written += language == kGerman ? " %" : "%";
        else if (in_number && (c == '.' || c == ',')) written += has_comma ? ',' : '.';
        else written += c;
    }
    return written;
}

std::vector<std::pair<std::string, std::u16string>> texts_in_file(const file::Registry& devices, int language) {
    std::vector<std::pair<std::string, std::u16string>> all;
    std::unordered_set<uint32_t> known;
    file::FilePtr file;
    devices.open_file(language_file(language), &file);
    if (!file) return all;
    const file::Bytes bytes = file->bytes();
    for (size_t at = 8; at < bytes.size();) {
        auto name = read_text<char>(bytes, &at);
        auto text = name ? read_text<char16_t>(bytes, &at) : std::nullopt;
        if (!text) break;
        if (!name->empty() && !text->empty() && !std::strstr(name->c_str(), "CREDIT_") && known.insert(StringId(name->c_str()).hash()).second) all.emplace_back(std::move(*name), std::move(*text));
    }
    return all;
}

std::u16string widen(std::string_view text) {
    std::u16string wide;
    const size_t end = std::min<size_t>(text.size(), 256);
    for (size_t i = 0; i < end; ++i) {
        const auto c = static_cast<uint8_t>(text[i]);
        if (c != 1)
            wide += static_cast<char16_t>(c);
        else if (++i < text.size())   // two bytes for one kana
            wide += static_cast<char16_t>(0x3000 + static_cast<uint8_t>(text[i] - 1));
    }
    return wide;
}

void Texts::start(int console) {
    if (started_)
        return;
    use(language_of_console(console));
    started_ = true;
}

void Texts::use(int language) {
    if (language_ == language)
        return;
    language_ = language;
    load(language_file(language), false);
}

void Texts::load(const char* path, bool credits_only) {
    credits_.clear();
    if (!credits_only)
        texts_.clear();
    credits_end_ = false;
    file::FilePtr file;
    devices_->open_file(path, &file);
    if (!file)
        return;
    const file::Bytes bytes = file->bytes();
    for (size_t at = 8; at < bytes.size();) {
        const auto name = read_text<char>(bytes, &at);
        auto text = name ? read_text<char16_t>(bytes, &at) : std::nullopt;
        if (!text)
            return;
        const StringId key(name->c_str());
        if (name->empty() || text->empty() || texts_.contains(key.hash()))
            continue;
        if (std::strstr(key.c_str(), "CREDIT_"))
            add_credits_line(key, std::move(*text));
        else if (!credits_only)
            texts_.emplace(key.hash(), std::move(*text));
    }
}

void Texts::add_credits_line(const StringId& key, std::u16string text) {
    if (credits_.size() == 1024)   // FIX (A): the original has room for no more and writes on
        return;
    const bool title = std::strstr(key.c_str(), "CREDIT_TITLE"), subtitle = !title && std::strstr(key.c_str(), "CREDIT_SUBTITLE");
    if (title || subtitle ? text == u"_END_" : key == StringId("CREDIT_END"))
        credits_end_ = true;
    credits_.push_back({std::move(text), credits_end_, title, subtitle});
}

std::u16string Texts::find(const StringId& key) const {
    if (!started_)
        return {};
    if (g_own_text)   // FIX (A): some of the game's texts are about the touch screen
        if (std::u16string own = g_own_text(key.c_str(), language_); !own.empty()) return own;
    if (const auto text = texts_.find(key.hash()); text != texts_.end())
        return text->second;
    return u"[!:" + widen(key.c_str()) + u"]";
}

std::u16string Texts::with_keys(std::u16string_view text) const {
    std::u16string out;
    std::string key;
    bool in_key = false;
    const auto replace = [&] { out += find(StringId(key.c_str())); };
    for (const char16_t c : text) {
        if (c != u'#') {
            if (in_key)
                key += static_cast<char>(c);   // the low byte, as in the original (0x13C738)
            else
                out += c;
            continue;
        }
        if (in_key)
            replace();
        key.clear();
        in_key = !in_key;
    }
    if (in_key)
        replace();
    return out;
}

}  // namespace msr::text

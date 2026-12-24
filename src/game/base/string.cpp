#include "game/base/string.h"

#include <cstring>

#include "game/base/string_id.h"

namespace msr {

String::String(const String& other) { assign(other.text_, other.length_, other.hash_); }

String& String::operator=(const String& other) {
    assign(other.text_, other.length_, other.hash_);
    return *this;
}

// @ 0x0016E660
void String::set(const char* text) {
    if (text)
        assign(text, int32_t(std::strlen(text)), name_hash(text));
    else
        clear();
}

// @ 0x001D019C
void String::clear() {
    delete[] text_;
    text_ = nullptr;
    length_ = 0;
    hash_ = 0xFFFFFFFFu;
}

// @ 0x0016E6A4. The original points at text for which 0x1510B4 says yes (docs/string-ids.md). Ours always copies.
void String::assign(const char* text, int32_t length, uint32_t hash) {
    if (text_ && text == text_) return;
    char* copy = nullptr;
    int32_t copied = 0;
    if (text || length) {
        copy = new char[size_t(length) + 1];
        while (text && copied < length && text[copied]) copy[copied] = text[copied], ++copied;
        copy[copied] = '\0';
    }
    clear();   // FIX (A): after the copy, as the text may be a part of this string's own; the original frees it first
    if (!copy) return;
    text_ = copy;
    length_ = copied;
    hash_ = hash;
}

// @ 0x0016EDA8. FIX (A): a string without text equals "" and null. The original compares its text through null.
bool String::equals(const char* text) const {
    if (!text) text = "";
    return int32_t(std::strlen(text)) == length_ && std::strcmp(c_str(), text) == 0;
}

}  // namespace msr

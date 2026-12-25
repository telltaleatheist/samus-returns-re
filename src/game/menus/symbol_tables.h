// The menus' tables of symbols for their texts, by number. Nothing on the cartridge uses them. docs/menus.md, "Symbols".
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <utility>

#include "game/base/list.h"
#include "game/base/string.h"

namespace msr::game {

struct SymbolTable {
    String m_name;                    // +0x00
    // +0x14 not kept, 36 bytes: the file, with its buffer
    std::string m_file;               // ours alone: the same
    const char* m_glyphs = nullptr;   // +0x38, the whole file: what follows its first two numbers isn't known
    uint16_t m_first = 0;             // +0x3C, the first character
    uint16_t m_count = 0;             // +0x3E
};

// The part of the menus' manager that holds them.
class SymbolTables {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    using ReadFile = std::function<bool(const std::string& path, std::string* data)>;

    explicit SymbolTables(ReadFile read = {}) : read_(std::move(read)) {}
    SymbolTables(const SymbolTables&) = delete;
    SymbolTables& operator=(const SymbolTables&) = delete;
    ~SymbolTables();

    // Reads gui/symbols/<name>.uct as the table of that number, instead of the one there. It is there without its file too.
    void set(int32_t number, const String& name);                // @ 0x0044A0FC, 0x004A342C
    // Makes room up to that number, and does no more in the original either.
    void make_room(int32_t number);                              // inline in 0x00233660

    const List<SymbolTable*>& tables() const { return tables_; }

 private:
    bool load(SymbolTable& table, const std::string& path);      // @ 0x004A33A0

    List<SymbolTable*> tables_;       // +0x00
    ReadFile read_;                   // ours alone: the original asks its file system
};

}  // namespace msr::game

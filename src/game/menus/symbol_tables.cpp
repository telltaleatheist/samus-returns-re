#include "game/menus/symbol_tables.h"

#include <cstring>

namespace msr::game {

namespace {

constexpr int32_t kMost = 0x10000;   // FIX (A): the original asks for room for any number, and for a negative one as a huge one

}  // namespace

SymbolTables* g_symbol_tables = nullptr;

SymbolTables::~SymbolTables() {
    for (const SymbolTable* const table : tables_) delete table;
}

void SymbolTables::set(int32_t number, const String& name) {
    if (number < 0 || number >= kMost) return;
    SymbolTable*& place = tables_[uint32_t(number)];
    delete place;
    place = new SymbolTable{.m_name = name};
    load(*place, std::string("gui/symbols/") + name.c_str() + ".uct");
}

void SymbolTables::make_room(int32_t number) {
    if (number >= 0 && number < kMost) (void)tables_[uint32_t(number)];
}

bool SymbolTables::load(SymbolTable& table, const std::string& path) {
    uint16_t ends[2];   // the first character and the last
    if (!read_(path, &table.m_file) || table.m_file.size() < sizeof ends) return false;   // FIX (A): the original reads past a shorter file
    std::memcpy(ends, table.m_file.data(), sizeof ends);
    table.m_glyphs = table.m_file.data();
    table.m_first = ends[0];
    table.m_count = uint16_t(ends[1] - ends[0] + 1);
    return true;
}

}  // namespace msr::game

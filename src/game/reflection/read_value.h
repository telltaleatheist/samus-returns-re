// A field's value as a file has it.
#pragma once
#include "game/data/file_reader.h"
#include "game/reflection/class.h"

namespace msr {

// A text lies in the file. Spoils the reader at a letter no field has.
inline Value read_value(data::FileReader& from, char letter) {
    switch (letter) {
        case 'f': return from.take<float>();
        case 'i': return from.take<int32_t>();
        case 'b': return from.flag();
        case 's': return from.text();
        case 'v': return from.take<Vector3>();
        default: from.spoil(); return 0;
    }
}

}  // namespace msr

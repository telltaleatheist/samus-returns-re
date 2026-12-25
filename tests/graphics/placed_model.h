// A model's object as far as a thing in a pass looks into it, as the 3DS has it, for test_model_in_pass.py. model_in_pass_stand_ins.cpp makes ours.
#pragma once
#include "game/graphics/model_in_pass.h"

namespace msr {

struct PlacedModel {
    static constexpr uint32_t k3dsSize = 0x90;
    Matrix m_place;                  // +0x40
};

// While it is there, the item has one of ours in place of the test's.
struct OursInstead {
    explicit OursInstead(game::DrawnModel& item);
    ~OursInstead();
    game::DrawnModel& item;
    PlacedModel* given;
};

}  // namespace msr

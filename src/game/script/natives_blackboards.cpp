// What scripts know as Blackboard, ProfileBlackboard and VolatileBlackboard: the original's tables, in their order. A
// function without one of ours isn't ported yet: calling it is reported and does nothing (natives.h).
#include "game/script/native_functions.h"

namespace msr::script {

// 0x6C6B3C
const std::vector<Native> kBlackboardNatives = {
    {"AddPackage", 0x22EB64, add_blackboard_package},
    {"SetDefaultPackage", 0x23D844, set_default_blackboard_package},
    {"Load", 0x225E60},
    {"CopyCurrentToCheckPointAndSaveData", 0x245840},
    {"ExistsProps", 0x230A80},
    {"ExistsProp", 0x22EC4C},
    {"GetProp", 0x22A8AC},
    {"SetProp", 0x22ACE4},
    {"DeleteSection", 0x2351C8},
    {"Reset", 0x22786C},
    {"ResetWithExceptionList", 0x24260C},
    {"Log", 0x224A7C, does_nothing},
};

// 0x6C80A8
const std::vector<Native> kProfileBlackboardNatives = {
    {"Load", 0x2335C4},
    {"ExistsProps", 0x23F14C},
    {"ExistsProp", 0x23DE3C},
    {"GetProp", 0x2381AC},
    {"SetProp", 0x2385E4},
    {"Reset", 0x234B58},
    {"ResetWithExceptionList", 0x245218},
    {"Log", 0x230A78, does_nothing},
};

// 0x6C80F0
const std::vector<Native> kVolatileBlackboardNatives = {
    {"ExistsProps", 0x23F8AC},
    {"ExistsProp", 0x23F1E0},
    {"GetProp", 0x23B168},
    {"SetProp", 0x23B674},
    {"Reset", 0x236B38},
    {"Log", 0x2335F8, does_nothing},
};

}  // namespace msr::script

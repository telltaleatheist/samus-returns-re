// What scripts know as Blackboard, ProfileBlackboard and VolatileBlackboard: the original's tables, in their order. A
// function without one of ours isn't ported yet: calling it is reported and does nothing (natives.h).
#include "game/script/blackboard_functions.h"
#include "game/script/native_functions.h"

namespace msr::script {

using namespace blackboards;
using game::GameObject;

// 0x6C6B3C
const std::vector<Native> kBlackboardNatives = {
    {"AddPackage", 0x22EB64, add_blackboard_package},
    {"SetDefaultPackage", 0x23D844, set_default_blackboard_package},
    {"Load", 0x225E60, with_board<load, &GameObject::m_saved_board>},
    {"CopyCurrentToCheckPointAndSaveData", 0x245840, copy_board_to_checkpoint_and_save},
    {"ExistsProps", 0x230A80, with_board<exists_props, &GameObject::m_board>},
    {"ExistsProp", 0x22EC4C, with_board<exists_prop, &GameObject::m_board>},
    {"GetProp", 0x22A8AC, with_board<get_prop, &GameObject::m_board>},
    {"SetProp", 0x22ACE4, with_board<set_prop, &GameObject::m_board>},
    {"DeleteSection", 0x2351C8, delete_blackboard_section},
    {"Reset", 0x22786C, with_board<reset, &GameObject::m_board>},
    {"ResetWithExceptionList", 0x24260C, with_board<reset_with_exception_list, &GameObject::m_board>},
    {"Log", 0x224A7C, does_nothing},
};

// 0x6C80A8
const std::vector<Native> kProfileBlackboardNatives = {
    {"Load", 0x2335C4, with_board<load, &GameObject::m_profile_board>},
    {"ExistsProps", 0x23F14C, with_board<exists_props, &GameObject::m_profile_board>},
    {"ExistsProp", 0x23DE3C, with_board<exists_prop, &GameObject::m_profile_board>},
    {"GetProp", 0x2381AC, with_board<get_prop, &GameObject::m_profile_board>},
    {"SetProp", 0x2385E4, with_board<set_prop, &GameObject::m_profile_board>},
    {"Reset", 0x234B58, with_board<reset, &GameObject::m_profile_board>},
    {"ResetWithExceptionList", 0x245218, with_board<reset_with_exception_list, &GameObject::m_profile_board>},
    {"Log", 0x230A78, does_nothing},
};

// 0x6C80F0
const std::vector<Native> kVolatileBlackboardNatives = {
    {"ExistsProps", 0x23F8AC, with_board<exists_props, &GameObject::m_volatile_board>},
    {"ExistsProp", 0x23F1E0, with_board<exists_prop, &GameObject::m_volatile_board>},
    {"GetProp", 0x23B168, with_board<get_prop, &GameObject::m_volatile_board>},
    {"SetProp", 0x23B674, with_board<set_prop, &GameObject::m_volatile_board>},
    {"Reset", 0x236B38, with_board<reset, &GameObject::m_volatile_board>},
    {"Log", 0x2335F8, does_nothing},
};

}  // namespace msr::script

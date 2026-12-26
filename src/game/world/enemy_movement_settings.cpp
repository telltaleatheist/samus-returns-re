#include "game/world/enemy_movement_settings.h"

#include "crt/arm_float.h"
#include "game/reflection/declare.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassEnemyMovement::s_class = a_class<CCharClassEnemyMovement, CCharClassMovementComponent>("CCharClassEnemyMovement");

namespace {

using State = CCharClassEnemyMovement::State;
using Turn180 = CCharClassEnemyMovement::Turn180;
constexpr Choices<State>::Choice kStateNames[] = {{"Idle", State::kIdle}, {"Walking", State::kWalking}, {"Flying", State::kFlying}, {"Side", State::kSide}};
constexpr Choices<State> kStates{kStateNames, State::kNone};
constexpr Choices<Turn180>::Choice kTurnNames[] = {{"AxisX", Turn180::kAxisX}, {"AxisY", Turn180::kAxisY}, {"Dot", Turn180::kDot}};
constexpr Choices<Turn180> kTurns{kTurnNames, Turn180::kNone};

float in_radians(float degrees) { return canonical(canonical(degrees * 0x1.921fb6p+1f) * 0x1.6c16c2p-8f); }
float in_degrees(float radians) { return canonical(radians * 0x1.ca5dcp+5f); }

}  // namespace

float CCharClassEnemyMovement::up_from() const { return in_degrees(flying_up_from); }
void CCharClassEnemyMovement::set_up_from(float degrees) { flying_up_from = in_radians(degrees); }
float CCharClassEnemyMovement::down_from() const { return in_degrees(flying_down_from); }
void CCharClassEnemyMovement::set_down_from(float degrees) { flying_down_from = in_radians(degrees); }
float CCharClassEnemyMovement::turn_y() const { return in_degrees(most_turn_y); }
void CCharClassEnemyMovement::set_turn_y(float degrees) { most_turn_y = in_radians(degrees); }
float CCharClassEnemyMovement::turn_z() const { return in_degrees(most_turn_z); }
void CCharClassEnemyMovement::set_turn_z(float degrees) { most_turn_z = in_radians(degrees); }
float CCharClassEnemyMovement::middle_y() const { return in_degrees(usual_turn_y); }
void CCharClassEnemyMovement::set_middle_y(float degrees) { usual_turn_y = in_radians(degrees); }
float CCharClassEnemyMovement::middle_z() const { return in_degrees(usual_turn_z); }
void CCharClassEnemyMovement::set_middle_z(float degrees) { usual_turn_z = in_radians(degrees); }

void CCharClassEnemyMovement::declare(Declare<CCharClassEnemyMovement>& d) {
    using C = CCharClassEnemyMovement;
    d.property<&C::can_fall>("m_bCanFall", true);
    d.choice<&C::initial_state, kStates>("m_eInitialState", "None");
    d.choice<&C::turn_180, kTurns>("m_eTurn180Mode", "AxisY");
    d.property<&C::idle>("m_sIdleAnim", "relax");
    d.property<&C::walking_relax>("m_sWalkingRelaxAnim", "relax");
    d.property<&C::walking_front>("m_sWalkingFrontAnim", "walk");
    d.property<&C::walking_back>("m_sWalkingBackAnim", "back");
    d.property<&C::walking_front_begins>("m_sWalkingFrontInitAnim", "walkinit");
    d.property<&C::walking_back_begins>("m_sWalkingBackInitAnim", "backinit");
    d.property<&C::walking_front_ends>("m_sWalkingFrontEndAnim", "walkend");
    d.property<&C::walking_back_ends>("m_sWalkingBackEndAnim", "backend");
    d.property<&C::flying_relax>("m_sFlyingRelaxAnim", "relax");
    d.property<&C::flying_front>("m_sFlyingFrontAnim", "");
    d.property<&C::flying_back>("m_sFlyingBackAnim", "");
    d.property<&C::flying_up>("m_sFlyingUpAnim", "");
    d.property<&C::flying_down>("m_sFlyingDownAnim", "");
    d.property<&C::flying_blend>("m_fFlyingStateChangeBlendTime", -1.0f);
    d.property<&C::up_from, &C::set_up_from>("m_fFlyingUpStartAng", 28.0f);
    d.property<&C::down_from, &C::set_down_from>("m_fFlyingDownStartAng", 28.0f);
    d.property<&C::side_relax>("m_sSideRelaxAnim", "relax");
    d.property<&C::side_walk>("m_sSideWalkAnim", "walk");
    d.property<&C::side_left>("m_sSideLeftPrefix", "left");
    d.property<&C::side_right>("m_sSideRightPrefix", "right");
    d.property<&C::collision_rounds>("m_iNumScenarioCollisionSteps", 1);
    d.property<&C::stops_in_last_round>("m_bOnLastCollisionStepHitResetTickVelocities", false);
    d.property<&C::only_its_scenery>("m_bUseCurrentScenarioCollisionScene", true);
    d.property<&C::turns_as_it_moves>("m_bRotateWhenMoving", false);
    d.property<&C::least_speed_to_turn>("m_fMinSpeedToRotate", 0.0f);
    d.property<&C::full_speed_to_turn>("m_fMaxSpeedToRotate", 100.0f);
    d.property<&C::turn_y, &C::set_turn_y>("m_fMaxAngleRotationY", 0x1.0c1524p-1f);   // its 30 degrees in radians, and it is converted once more
    d.property<&C::middle_y, &C::set_middle_y>("m_fDefaultAngleRotationY", 0.0f);
    d.property<&C::turn_z, &C::set_turn_z>("m_fMaxAngleRotationZ", 0x1.0c1524p-1f);
    d.property<&C::middle_z, &C::set_middle_z>("m_fDefaultAngleRotationZ", 0.0f);
    d.property<&C::walk_up>("m_sWalkUpAnim", "walk");
    d.property<&C::walk_up_blend>("m_fWalkUpExitBlend", -1.0f);
    d.property<&C::walk_down>("m_sWalkDownAnim", "walk");
    d.property<&C::walk_down_blend>("m_fWalkDownExitBlend", -1.0f);
    d.property<&C::corner_from>("m_fStickyDistanceToAnticipateCornerAnim", 50.0f);
    d.property<&C::corner_until>("m_fStickyDistanceToQuitCornerAnim", 75.0f);
    d.property<&C::corner_by_distance>("m_bUseDistanceModeToChangeCornerAnim", true);
    d.property<&C::walk_up_goes_on>("m_bSynchronizeUpAnim", true);
    d.property<&C::walk_down_goes_on>("m_bSynchronizeDownAnim", true);
    d.property<&C::flying_turn_speed>("m_fFlyingAngleAccumulativeInterpolationSpeedFactor", 3.0f);
    d.property<&C::has_flying_turn_speed>("m_bUseFlyingAngleAccumulativeInterpolationSpeedFactor", false);
    d.property<&C::along_ground>("m_bInPathMode", false);
    d.property<&C::ground_tolerance>("m_fSupportedOnFloorTolerance", 65.0f);
    d.property<&C::on_two_legs>("m_bBipedMode", false);
    d.property<&C::moves_when_frozen>("m_bRelocateOnFrozen", false);
}

}  // namespace msr::game

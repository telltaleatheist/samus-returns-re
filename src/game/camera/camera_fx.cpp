#include "game/camera/camera_fx.h"

#include "game/reflection/declare.h"

namespace msr::game {

constinit CClass CCameraFX::s_class = a_class<CCameraFX, CTypedObject>("CCameraFX");
constinit CClass CCameraFX_Shake::s_class = a_class<CCameraFX_Shake, CCameraFX>("CCameraFX_Shake");
constinit CClass CCameraFX_CrossShake::s_class = a_class<CCameraFX_CrossShake, CCameraFX_Shake>("CCameraFX_CrossShake");
constinit CClass CCameraFX_MotionShake::s_class = a_class<CCameraFX_MotionShake, CCameraFX_Shake>("CCameraFX_MotionShake");
constinit CClass CCameraFX_RandShake::s_class = a_class<CCameraFX_RandShake, CCameraFX_Shake>("CCameraFX_RandShake");
constinit CClass CCameraFX_RotationShake::s_class = a_class<CCameraFX_RotationShake, CCameraFX_Shake>("CCameraFX_RotationShake");

// @ 0x0059C2F4
void CCameraFX::declare(Declare<CCameraFX>& d) { d.field<&CCameraFX::id>("m_sID", ""); }

// @ 0x002D491C
void CCameraFX_Shake::declare(Declare<CCameraFX_Shake>& d) { d.field<&CCameraFX_Shake::time>("m_fTime", 0.0f); }

// @ 0x0037F47C
void CCameraFX_CrossShake::declare(Declare<CCameraFX_CrossShake>& d) {
    using C = CCameraFX_CrossShake;
    d.field<&C::distance>("m_fDistance", 0.0f);
    d.field<&C::iterations>("m_fIterations", 0);
}

// @ 0x00391F98
void CCameraFX_MotionShake::declare(Declare<CCameraFX_MotionShake>& d) {
    using C = CCameraFX_MotionShake;
    d.field<&C::distance>("m_fDistance", 0.0f);
    d.field<&C::function>("m_sFunction", "SqooooooszI");
}

// @ 0x0035D898
void CCameraFX_RandShake::declare(Declare<CCameraFX_RandShake>& d) {
    using C = CCameraFX_RandShake;
    d.field<&C::function>("m_sFunction", "");
    d.field<&C::distance>("m_fDistance", 0.0f);
    d.field<&C::twist>("m_fTwist", 0.0f);
}

// @ 0x003B3620
void CCameraFX_RotationShake::declare(Declare<CCameraFX_RotationShake>& d) {
    using C = CCameraFX_RotationShake;
    d.field<&C::amplitude>("m_fAmplitude", 0.0f);
    d.field<&C::function>("m_sFunction", "SqooooooszI");
    d.field<&C::centered>("m_bCentered", false);
}

}  // namespace msr::game

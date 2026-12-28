// What test_model_in_pass.py has in place of a loaded model and what moves it. scene_models.py has the real ones.
#include <new>

#include "../tests/graphics/placed_model.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/model_motion.h"
#include "game/graphics/texture_units.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/model.h"
#include "game/resource/resource_manager.h"

using namespace msr;
using namespace msr::game;

void tell(const char* what);   // a note, by the test's glue

namespace msr::resource {
Model::~Model() {}
int ResourceManager::give_back(Resource*) { return 0; }
}  // namespace msr::resource

namespace msr::game {
alignas(Drawer) static unsigned char drawer[sizeof(Drawer)];
Material::~Material() {}
void Material::take_file_colors() {}
void LargeItemPool::give_back_all(const DrawnModel&) {}
void ModelObject::fill() {}
void ModelObject::step(float) { tell("settled"); }
void ModelObject::settle() {}
int32_t ModelObject::find_material(const StringId&) const { return -1; }
void ModelObject::set_mix_color(uint32_t, uint32_t, const float (&)[4]) {}
Joint* Skeleton::find(uint32_t) { return nullptr; }
Matrix* Pose::find(uint32_t) { return nullptr; }
void LoadedObject::set_resource(resource::Resource*) {}
void LoadedAnimation::set(resource::Resource*) {}
void Pose::begin(const Skeleton&) {}
void hang_in(ModelObject&, Pose&) {}
AnimationPlayer::AnimationPlayer(ModelObject&) : AnimationGroup(nullptr) {}
AnimationPlayer::~AnimationPlayer() {}
bool AnimationGroup::add(AnimationPart*) { return false; }
void AnimationPlayer::step(float) {}
void AnimationPlayer::pose(Pose&) {}
bool AnimationPlayer::move(Pose&, float, bool) { return false; }
}  // namespace msr::game

OursInstead::OursInstead(DrawnModel& item) : item(item), given(static_cast<PlacedModel*>(item.m_drawn)) {
    g_drawer = reinterpret_cast<Drawer*>(drawer);
    if (!given) return;
    auto* const ours = new ModelObject;
    ours->m40 = given->m_place;
    item.m_drawn = ours;
}
OursInstead::~OursInstead() {
    g_drawer = nullptr;
    if (!given) return;
    given->m_place = item.model()->m40;
    delete item.model();
    item.m_drawn = given;
}

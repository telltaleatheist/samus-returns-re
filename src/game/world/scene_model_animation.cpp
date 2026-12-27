#include "game/world/scene_model_animation.h"

#include <utility>

#include "game/data/file_reader.h"
#include "game/graphics/animation.h"
#include "game/reflection/declare.h"
#include "game/world/shared_animations.h"
#include "game/world/sub_areas.h"

namespace msr::game {

constinit CClass CCharClassSceneModelAnimationComponent::s_class = a_class<CCharClassSceneModelAnimationComponent, CCharClassComponent>("CCharClassSceneModelAnimationComponent");
constinit CClass CSceneModelAnimationComponent::s_class = a_class<CSceneModelAnimationComponent, CComponent>("CSceneModelAnimationComponent");

using Row = CCharClassSceneModelAnimationComponent::Row;
Row::Row(const StringId& model, const StringId& name, std::unique_ptr<KeptAnimation> animation) : m_model(model), m_name(name), m_animation(std::move(animation)) {}
Row::Row(Row&&) noexcept = default;
Row::~Row() = default;

void CCharClassSceneModelAnimationComponent::read_settings(data::FileReader& from) {
    CCharClassComponent::read_settings(from);
    const auto models = from.take<int32_t>();
    for (int32_t i = 0; i < models && from.good(); ++i) {
        const StringId model(from.text());
        const auto count = from.take<int32_t>();
        for (int32_t k = 0; k < count && from.good(); ++k) {
            const StringId name(from.text()), file(from.text());
            if (!from.good()) return;
            m_rows.emplace_back(model, name, g_shared_animations ? KeptAnimation::load(g_shared_animations->resources(), file) : nullptr);
        }
    }
}

void CCharClassSceneModelAnimationComponent::animate(const StringId& name) {
    if (m_at_play == name) return;
    m_at_play = name;
    for (const Row& row : m_rows)
        if (row.m_name == name && row.m_animation) animate_scenery(row.m_model, row.m_animation->m_animation);   // FIX (A): of one whose file isn't there the original reads through null
}

void CSceneModelAnimationComponent::declare(Declare<CSceneModelAnimationComponent>& d) {
    using C = CSceneModelAnimationComponent;
    d.property<&C::name, &C::animate>("sModelAnim", "default");
}

void CSceneModelAnimationComponent::animate(const char* name) {
    m_name = StringId(name);
    if (auto* const its = dynamic_cast<CCharClassSceneModelAnimationComponent*>(settings)) its->animate(m_name);
}

}  // namespace msr::game

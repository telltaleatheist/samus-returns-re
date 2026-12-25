#include "game/world/actor_actions.h"

#include <algorithm>
#include <deque>
#include <string>

#include "game/data/file_reader.h"
#include "game/graphics/animation.h"

namespace msr::game {
namespace {

constexpr uint32_t kMostFrames = 0x10000;   // an action's length has two bytes in the file

std::unique_ptr<NamedValues> read_values(data::FileReader& from) {
    auto values = std::make_unique<NamedValues>();
    if (!values->read(from, false)) from.spoil();   // FIX (A): the original goes on, out of step
    return values;
}

// Inline at 0x001F794C.
uint32_t buckets_for(int32_t actions) { return actions < 5 ? 11 : static_cast<uint32_t>(actions) / 4; }

template <class T>
void delete_values(OrderedTable<StringId, T*>& table) {
    for (auto* node = table.first(); node; node = node->next) delete node->value;
}

}  // namespace

void ActionCall::Span::read(data::FileReader& from) {
    first = from.take<int32_t>();
    last = from.take<int32_t>();
    arguments = read_values(from);
}

void ActionCall::read(data::FileReader& from, int32_t frames) {
    const auto count = from.take<uint32_t>();
    name = StringId(from.text());
    for (uint32_t i = 0; i < count && from.good(); ++i) spans.emplace_back().read(from);
    whole = count == 0 || (count == 1 && !spans.empty() &&
                           static_cast<uint32_t>(spans[0].last) - static_cast<uint32_t>(spans[0].first) == static_cast<uint32_t>(frames));
}

void ActionEvent::read(data::FileReader& from) {
    frame = from.take<uint32_t>();
    kind = static_cast<int16_t>(from.take<int32_t>());
    m10 = from.flag();
    arguments = read_values(from);
}

void ActionNote::read(data::FileReader& from) {
    kind = static_cast<int16_t>(from.take<int32_t>());
    arguments = read_values(from);
}

std::unique_ptr<Action> Action::read(data::FileReader& from, ActionSet* set, const StringId& actor) {
    const auto frames = from.take<uint16_t>();
    const auto calls = from.take<uint8_t>(), more_animations = from.take<uint8_t>(), events = from.take<uint8_t>();
    const uint8_t notes[3] = {from.take<uint8_t>(), from.take<uint8_t>(), from.take<uint8_t>()};
    auto made = std::make_unique<Action>(more_animations + 1u);
    made->name = StringId(from.text());
    made->actor = actor;
    made->set = set;
    made->frames = frames;
    made->seconds = static_cast<float>(frames) * kFrame;
    const char* const animation = from.text();
    if (const char* const other = from.text(); *other) made->m24 = StringId(other);
    made->flags = from.take<uint32_t>();
    if (made->flags & 1) made->m04 = 1;
    else if (made->flags & 2) made->m04 = 2;
    made->m08 = from.take<int32_t>();
    made->m14 = from.take<float>();
    made->m18 = from.take<float>();
    made->add_animation(StringId("Default"), animation);
    for (int i = 0; i < calls && from.good(); ++i) made->calls.emplace_back().read(from, frames);
    for (int i = 0; i < events && from.good(); ++i) {
        ActionEvent event;
        event.read(from);
        if (event.frame >= kMostFrames) from.spoil();   // FIX (A): the original makes a list that long
        if (!from.good()) break;
        if (made->events.size() <= event.frame) made->events.resize(event.frame + 1);
        made->events[event.frame].push_back(std::move(event));
    }
    for (int which = 0; which < 3; ++which)
        for (int i = 0; i < notes[which] && from.good(); ++i) made->notes[which].emplace_back().read(from);
    for (int i = 0; i < more_animations && from.good(); ++i) {
        const StringId when(from.text());
        made->add_animation(when, from.text());
    }
    return made;
}

void Action::add_animation(const StringId& when, const char* file) {
    if (animations.find(when)) return;
    ActionAnimation added{nullptr, StringId(file)};
    if (g_shared_animations) {
        if (flags & kShared)
            g_shared_animations->want(shared(when), added.file);
        else
            added.animation = KeptAnimation::load(g_shared_animations->resources(), added.file).release();
    }
    animations.add(when, added);
}

SharedAnimations::Key Action::shared(const StringId& when) const {
    return {.action = name, .set = set ? set->name : StringId(), .actor = actor, .when = when};
}

KeptAnimation* Action::animation(const StringId& when) const {
    const auto* const node = animations.find(when);
    if (!node || node->value.animation) return node ? node->value.animation : nullptr;
    return flags & kShared && g_shared_animations ? g_shared_animations->find(shared(when)) : nullptr;
}

Action::~Action() {
    for (auto* node = animations.first(); node; node = node->next) {
        if (!(flags & kShared))
            delete node->value.animation;
        else if (g_shared_animations)
            g_shared_animations->forget(shared(node->key));
    }
}

ActionSet::ActionSet(const StringId& name, int32_t count, ActionGroup* group) : actions(buckets_for(count)), name(name), group(group) {}

ActionSet::~ActionSet() { delete_values(actions); }

const ActionCall::Span* Action::call(const StringId& name, int32_t frame) const {
    const auto in = [&](const std::deque<ActionCall>& calls) -> const ActionCall* {
        const auto found = std::find_if(calls.begin(), calls.end(), [&](const ActionCall& one) { return one.name == name; });
        return found == calls.end() ? nullptr : &*found;
    };
    const ActionCall* found = in(calls);
    if (!found) found = in(set->group->calls);
    if (!found || found->spans.empty()) return nullptr;
    if (found->whole) return &found->spans.front();
    for (const ActionCall::Span& span : found->spans) {
        if (frame < span.first) return nullptr;   // they stand in order
        if (frame <= span.last) return &span;
    }
    return nullptr;
}

NamedValues* Action::arguments(const StringId& name, int32_t frame) const {
    const ActionCall::Span* const span = call(name, frame);
    return span ? span->arguments.get() : nullptr;
}

const Action* ActionSet::find(const StringId& name, uint32_t place) const {
    const char* const before = place == 1 ? "left" : place == 2 ? "right" : place == 4 ? "water" : "";
    if (*before)
        if (const auto* const own = actions.find(StringId((std::string(before) + name.c_str()).c_str()))) return own->value;
    const auto* const plain = actions.find(name);
    return plain ? plain->value : nullptr;
}

ActionGroup::~ActionGroup() { delete_values(sets); }

ActionSet* ActionGroup::set_named(const StringId& name, int32_t count) {
    if (const auto* const node = sets.find(name)) return node->value;
    auto* const made = new ActionSet(name, count, this);
    sets.add(name, made);
    return made;
}

void ActionGroup::read(data::FileReader& from, const StringId& actor) {
    const auto call_count = from.take<int32_t>();
    for (int32_t i = 0; i < call_count && from.good(); ++i) calls.emplace_back().read(from, 0);
    const auto set_count = from.take<int32_t>();
    for (int32_t i = 0; i < set_count && from.good(); ++i) {
        const StringId set_name(from.text());
        const auto count = from.take<int32_t>();
        if (count > 0 && static_cast<size_t>(count) > from.left()) from.spoil();   // FIX (A): the original makes room for them
        if (!from.good()) return;
        ActionSet* const set = set_named(set_name, count);
        for (int32_t j = 0; j < count && from.good(); ++j) {
            std::unique_ptr<Action> action = Action::read(from, set, actor);
            if (!from.good()) return;
            const StringId& action_name = action->name;
            set->actions.add(action_name, action.release());
        }
    }
}

}  // namespace msr::game

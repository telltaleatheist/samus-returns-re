#include "game/world/scanning_pulse.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/memory_stream.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/picture_pool.h"
#include "game/graphics/shared_effects.h"
#include "game/menus/menu_looks.h"
#include "game/menus/metroid_radar.h"
#include "game/minimap/minimap.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/samus_tunables.h"
#include "game/engine/game_steps.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/audio_component.h"
#include "game/world/blocks.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/pickable_component.h"
#include "game/world/scenario_entities.h"
#include "game/world/special_energy_component.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr float kHalf = 50;                          // of a block
constexpr float kFades = 0.3f;                       // seconds
const StringId& bank() { static const StringId kIt("scanningpulse"); return kIt; }
const StringId& strip_name() { static const StringId kIt("detected"); return kIt; }

const CTunableAbilityScanningPulse& numbers() { return CTunableAbilityScanningPulse::s_tunable; }

struct FourNumbers { float all[4]; };
FourNumbers color_of(const Vector3& color, float alpha) { return {{color.x, color.y, color.z, alpha}}; }
FourNumbers first_color() { return color_of(numbers().discovered_tile_initial_color, numbers().discovered_tile_initial_alpha); }
FourNumbers full_color() { return color_of(numbers().discovered_tile_color, numbers().discovered_tile_alpha); }
FourNumbers last_color() { return color_of(numbers().discovered_tile_end_color, numbers().discovered_tile_end_alpha); }

void end_after_last(HeldEffect* effect) {
    if (effect) let_emit(*effect, false), effect->m_object.end_after_last();
}

HeldEffect* take_effect(const StringId& name) {
    HeldEffect* const its = shared_effects().take(name);
    if (its) its->m_object.m_with_scene = false, its->set_on(false);
    return its;
}

// Not one that is broken, nor one that stands in plain sight.
bool is_still_hidden(const Block& block) { return block.m_state != BlockState::kBroken && (block.m39 || block.m_state != BlockState::kStanding); }

}  // namespace

CAbilityScanningPulse::CAbilityScanningPulse(const AbilityKind& kind) : CAbility(kind) {
    static const StringId kCharge("actors/characters/samus/fx/specialabcharge.bcptl");
    m_charge = take_effect(kCharge);
    m_cost = numbers().energy_on_activation;
    m_wait = numbers().charging_time;
    m_blocks.reserve(kMostBlocks);
}

CAbilityScanningPulse::~CAbilityScanningPulse() {
    for (HeldEffect* const each : {m_charge, m_place_effect, m_her_effect})
        if (each) shared_effects().give_back(each);
    picture_pool().drop_strips(bank());
    picture_pool().drop(m_pictures);
}

void CAbilityScanningPulse::begin(CAbilityComponent& part) {
    CAbility::begin(part);
    PictureGroupSettings its;
    its.m_count = kMostBlocks, its.m_columns = 4, its.m_rows = 4;
    std::ranges::fill(its.m_any_color, 1.0f);
    its.m_adds = its.m_are_boxes = true;
    its.m_depth_test = its.m_on = false;
    m_pictures = picture_pool().add(StringId("actors/characters/samus/models/textures/scanningpulse.bctex"), its);
    PictureStrip strip;
    strip.m_name = strip_name();
    strip.m_count = 16;
    strip.m_loops = true;
    strip.m_across = strip.m_up = static_cast<int32_t>(kHalf);
    picture_pool().add_strip(bank(), strip);
}

Color CAbilityScanningPulse::color() const { return {0, 0.33f, 1, 1}; }

bool CAbilityScanningPulse::has_enough_aeion() const {
    const CSpecialEnergyComponent* const aeion = aeion_of(whose());
    return aeion && is_enough(aeion->amount());
}

PictureGroup* CAbilityScanningPulse::pictures() const { return picture_pool().group(m_pictures); }

// "fssf". FIX (A): numbers that aren't there stay as they were, where the original takes 1 and 0.
bool CAbilityScanningPulse::take_arguments(FunctionCall& given) {
    if (!given.arguments.has_more()) return false;
    char at_place[MemoryStream::kText + 1], on_her[MemoryStream::kText + 1];
    m_lasts = 1;
    given.arguments.read(&m_lasts, sizeof m_lasts);
    given.arguments.read_text(at_place), given.arguments.read_text(on_her);
    if (*at_place && !m_place_effect) m_place_effect = take_effect(StringId(at_place));
    if (!m_her_effect) m_her_effect = take_effect(StringId(on_her));
    return true;
}

void CAbilityScanningPulse::begins_to_play() {
    if (state() == kCharging) lay_on(m_charge, &whose());
    if (m_her_effect && m_her_effect->m_object.m_on) lay_on(m_her_effect, &whose());
}

void CAbilityScanningPulse::stops_playing(CEntity* next) {
    if (state() == kCharging) lay_on(m_charge, next);
    if (m_her_effect && m_her_effect->m_object.m_on) lay_on(m_her_effect, next);
}

// FIX (A): without a next one the original reads through null.
void CAbilityScanningPulse::lay_on(HeldEffect* effect, CEntity* whom) {
    if (!effect || !whom) return;
    shared_effects().end_following(*effect);
    auto* const effects = dynamic_cast<CFXComponent*>(whom->way(Way::kFX));
    if (!effects) return;
    const bool is_ball = whom == game_entities().m_second_player.get();
    const bool in_middle = is_ball || action_has(*whom, "Spin Jump");
    effects->go_with_joint(*effect, {0, in_middle ? 0.0f : 25.0f, 0}, in_middle ? "DC_Root" : "C01_Master_SKN");
    m_charge_size = is_ball ? 0.5f : 1.0f;
}

void CAbilityScanningPulse::begin_charging() {
    CAbility::begin_charging();
    if (g_minimap) g_minimap->begin_wave();
    if (m_charge) {
        m_charge->set_on(true);
        m_charge->set_shown(true);
        m_charge->m_object.restart();
        lay_on(m_charge, &whose());
    }
    sound_of(whose(), numbers().charge_play_sound, {.volume = 1, .near = 500, .far = 2000, .pitch = 1});
}

void CAbilityScanningPulse::step_charging(float delta) {
    CAbility::step_charging(delta);
    if (!m_charge) return;
    const float share = canonical(delta * 10.0f);
    Vector3 size = m_charge->m_object.m_place.scale();
    const auto grow = [&](float from) { return share >= 1 ? m_charge_size : share >= 0 ? canonical(canonical(from * canonical(1.0f - share)) + canonical(m_charge_size * share)) : from; };
    m_charge->m_object.set_scale({grow(size.x), grow(size.y), grow(size.z)});
    const bool spins = action_has(whose(), "Spin Jump");
    if (std::exchange(m_spins, spins) != spins) lay_on(m_charge, &whose());
}

void CAbilityScanningPulse::end_charging() {
    const bool is_done = m_states.soon() == kActive;
    if (!is_done && m_charge) m_charge->set_on(false), show_on_her();
    if (!is_done) sound_of(whose(), numbers().charge_cancel_sound, {.volume = 1, .near = 500, .far = 2000, .pitch = 1.3f});
    if (g_minimap) is_done ? g_minimap->wave_is_done() : g_minimap->end_wave(false);
    if (!is_done) end_sound_of(whose(), numbers().charge_play_sound, 0.5f);
}

void CAbilityScanningPulse::begin_active() {
    CAbility::begin_active();
    if (CScriptComponent* const script = script_of(whose()); script && m_states.before() != kUnavailable) script->call_own("OnAbilitySPBegin");
    constexpr Vector3 kUpright{1.57f, 0, 0};
    const Vector3 at = whose().place.place();
    for (HeldEffect* const each : {m_place_effect, m_her_effect}) {
        if (!each) continue;
        each->set_on(true);
        each->m_object.restart();
        each->m_object.end_after_last();
        each->set_place(at);
        each->set_angles(kUpright);
    }
    if (m_her_effect) m_from = at, lay_on(m_her_effect, &whose());
    m_shows_for = numbers().discovered_tiles_time;
    m_her_place = {at.x, at.y};
    show_blocks();
    const MetroidRadar* const radar = metroid_radar();
    m_screams_in = radar ? radar->seconds_to_scream() : -1.0f;       // FIX (A): without a radar the original reads through null
    m_left = m_lasts;
}

void CAbilityScanningPulse::turn_off(bool shows) {
    CAbility::turn_off(shows);
    if (g_minimap) g_minimap->end_wave(true);
    m_left = m_shows_for = -0.001f;
    hide(false);
}

void CAbilityScanningPulse::step(float delta) {
    CAbility::step(delta);
    step_wave(delta);
    if (state() == kActive && m_left <= 0) turn_off(false);
    step_scream(delta);
    step_blocks(delta);
}

// Only as long as the blocks are shown. It is heard at Samus, whole up to 100 meters and gone at 300, so all the same wherever the Metroid is.
void CAbilityScanningPulse::step_scream(float delta) {
    if (!(m_shows_for > 0) || !(m_screams_in >= 0)) return;
    m_screams_in = canonical(m_screams_in - delta);
    if (!(m_screams_in < 0)) return;
    m_screams_in = -1.0f;
    static const StringId kScreams[] = {StringId("generic/scream_metroid_01.wav"), StringId("generic/scream_metroid_02.wav"), StringId("generic/scream_metroid_03.wav")};
    if (const CEntity* const samus = game_entities().m_player.get()) begin_sound_at({.file = kScreams[crt::random() % 3]}, samus->place.place(), 10000, 30000);
}

// On her no more is born while she is far from where it began.
void CAbilityScanningPulse::step_wave(float delta) {
    if (!(m_left > 0)) return;
    m_left = std::max(canonical(m_left - delta), 0.0f);
    if (!(m_left > 0)) {
        end_after_last(m_place_effect), end_after_last(m_her_effect);
        return;
    }
    if (!m_her_effect) return;
    const Vector3 now = whose().place.place();
    const auto squared = [](float x) { return canonical(x * x); };
    const float far = canonical(canonical(squared(canonical(m_from.x - now.x)) + squared(canonical(m_from.y - now.y))) + squared(canonical(m_from.z - now.z)));
    const bool is_near = far < squared(numbers().discovered_tiles_distance);
    let_emit(*m_her_effect, is_near);
    if (is_near) m_her_effect->set_on(true);
    else m_her_effect->m_object.end_after_last();
}

// --- the blocks ---

bool CAbilityScanningPulse::is_near(const Block& block) const {
    const float x = canonical(block.m_at.x + kHalf), y = canonical(block.m_at.y + kHalf), most = numbers().discovered_tiles_distance;
    const auto away = [](float her, float middle) { return std::fabs(canonical(her - canonical(her > middle ? middle + kHalf : middle - kHalf))); };
    return most >= away(m_her_place.x, x) && most >= away(m_her_place.y, y);
}

// Those of the sub-area that have something in front of them, and those that hide an item, standing or not.
void CAbilityScanningPulse::find_blocks() {
    const auto take = [this](const Block& block) {
        if (is_near(block) && m_blocks.size() < kMostBlocks) m_blocks.push_back(&block);
    };
    if (const SubAreaState* const now = g_sub_areas ? g_sub_areas->now() : nullptr; now && g_level_blocks)
        if (const StringId group = group_of_part(*now->m_area, now->setup(), kBlocksPart); !group.empty())
            if (const Blocks::Groups* const its = g_level_blocks->find(group))
                for (const BlockGroup* const each : *its)
                    for (const Block& block : each->m_blocks)
                        if (block.m_state == BlockState::kCovered && block.m_kind != BlockKind::kWeight) take(block);
    if (const ScenarioEntities* const level = game_entities().m_scenario)
        for (const CPickableItemComponent* const item : level->m_hidden_items)
            if (item->m_block && item->m_block->m_state < BlockState::kBroken) take(*item->m_block);
}

void CAbilityScanningPulse::show_blocks() {
    m_blocks.clear();
    find_blocks();
    if (m_blocks.empty()) return;
    const CrossingFade fade = crossing_fade();
    if (static const StringId kShows("generic/scanpulse_ok.wav"); !cutscene_is_playing() && !fade.runs && !fade.is_out && !sound_is_heard(m_sound))
        m_sound = begin_sound({.file = kShows, .volume = 0.6f, .repeats = true});
    PictureGroup* const all = pictures();
    if (!all) return;
    all->reset(), all->turn(true);
    for (size_t i = 0; i < m_blocks.size(); ++i) {
        all->m_pictures[i].fade(kFades, first_color().all, full_color().all, true, false);
        show(all->m_pictures[i], *m_blocks[i]);
    }
}

// The random number is for a frame to begin at, and then it is the first one.
void CAbilityScanningPulse::show(PooledPicture& picture, const Block& block) {
    picture.m_place_is_own = true;
    picture.set_place({canonical(block.m_at.x + kHalf), canonical(block.m_at.y + kHalf), canonical(whose().place.place().z + kHalf)});
    if (const PictureStrip* const strip = picture_pool().strip(bank(), strip_name())) {
        if (strip->m_count) crt::random();
        picture.start_strip(strip, 0);
    }
    picture.m_shown = true;
}

void CAbilityScanningPulse::step_blocks(float delta) {
    if (!(m_shows_for > 0)) return;
    const float before = m_shows_for;
    m_shows_for = canonical(m_shows_for - delta);
    if (m_shows_for > 0 && sound_is_heard(m_sound)) set_sound_loudness(m_sound, canonical(m_shows_for / numbers().discovered_tiles_time));
    if (PictureGroup* const all = m_shows_for > 0 && !m_blocks.empty() ? pictures() : nullptr) {
        const bool ends = before >= kFades && m_shows_for < kFades;
        size_t gone = 0;
        for (size_t i = 0; i < m_blocks.size(); ++i) {
            if (m_blocks[i] && !is_still_hidden(*m_blocks[i])) all->m_pictures[i].m_shown = false, ++gone;
            else if (ends) all->m_pictures[i].fade(kFades, full_color().all, last_color().all, false, true);
        }
        if (gone == m_blocks.size()) end_loop();
    }
    const SubAreaState* const now = g_sub_areas ? g_sub_areas->now() : nullptr;
    if (!now) return;
    const StringId blocks = now->group_of(kBlocksPart), actors = now->group_of(kActorsPart);
    if ((blocks.empty() || blocks == m_blocks_of) && (actors.empty() || actors == m_actors_of)) return;
    show_blocks();
    m_blocks_of = blocks, m_actors_of = actors;
}

// Blocks that are turned on while it shows some take the pictures that are free. Late ones begin with the color that the others are at.
void CAbilityScanningPulse::keep_empty_place(std::vector<const Block*>& blocks) {
    if (blocks.size() < kMostBlocks && std::ranges::find(blocks, nullptr) == blocks.end()) blocks.push_back(nullptr);
}

void CAbilityScanningPulse::blocks_have_turned(BlockGroup& group, bool on) {
    PictureGroup* const all = m_shows_for > 0 ? pictures() : nullptr;
    if (!all) return;
    if (!on) {
        for (const Block& block : group.m_blocks)
            for (size_t i = 0; i < m_blocks.size(); ++i)
                if (m_blocks[i] == &block) m_blocks[i] = nullptr, all->m_pictures[i].m_shown = false;
        return;
    }
    keep_empty_place(m_blocks);
    for (const Block& block : group.m_blocks) {
        if (block.m_state != BlockState::kCovered || block.m_kind == BlockKind::kWeight || !is_near(block)) continue;
        const auto at = static_cast<size_t>(std::ranges::find(m_blocks, nullptr) - m_blocks.begin());
        if (at >= kMostBlocks) return;
        if (at == m_blocks.size()) m_blocks.push_back(nullptr);
        m_blocks[at] = &block;
        PooledPicture& its = all->m_pictures[at];
        const FourNumbers full = full_color(), last = last_color();
        if (m_shows_for > kFades) {
            std::ranges::copy(full.all, its.m_color_now);
            its.m_fade_left = 0;
        } else {
            const Color now = mix({full.all[0], full.all[1], full.all[2], full.all[3]}, {last.all[0], last.all[1], last.all[2], last.all[3]}, canonical(m_shows_for * 0x1.aaaaaap+1f));
            its.fade(m_shows_for, {now.r, now.g, now.b, now.a}, last.all, false, true);
        }
        show(its, block);
        keep_empty_place(m_blocks);
    }
}

void CAbilityScanningPulse::end_loop() {
    if (sound_is_heard(m_sound)) stop_sound(m_sound), m_sound = 0;
}

void CAbilityScanningPulse::drop_blocks() {
    m_blocks.clear();
    if (PictureGroup* const all = pictures()) all->reset(), all->turn(false);
}

void CAbilityScanningPulse::left() {
    m_shows_for = 0;
    drop_blocks();
}

void CAbilityScanningPulse::hide(bool at_once) {
    m_screams_in = -1.0f;
    m_shows_for = 0;
    drop_blocks();
    end_loop();
    if (g_minimap) g_minimap->stop_wave_clock();
    if (m_place_effect) m_place_effect->set_on(false);
    if (!m_her_effect) return;
    if (at_once) m_her_effect->set_on(false);
    else end_after_last(m_her_effect);
}

}  // namespace msr::game

#include "game/world/dna_seal.h"

#include <bit>
#include <string>

#include "crt/arm_float.h"
#include "game/camera/camera_around.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shared_effects.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_by_name.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/hazardous_pool.h"
#include "game/world/husks.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/smart_object.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassMetroidDNAUsableComponent::s_class = a_class<CCharClassMetroidDNAUsableComponent, CCharClassUsableComponent>("CCharClassMetroidDNAUsableComponent");
constinit CClass CMetroidDNAUsableComponent::s_class = a_class<CMetroidDNAUsableComponent, CUsableComponent>("CMetroidDNAUsableComponent");

void CCharClassMetroidDNAUsableComponent::declare(Declare<CCharClassMetroidDNAUsableComponent>& d) {
    using C = CCharClassMetroidDNAUsableComponent;
    d.field<&C::m_ends_with_all>("m_sUseDrainPoolEndAction", "");
    d.field<&C::m_all_camera>("m_sUseDrainPoolEndCamera", "");
    d.field<&C::m_all_camera_id>("m_sUseDrainPoolEndCameraID", "");
    d.field<&C::m_end_camera>("m_sUseEndCamera", "");
    d.field<&C::m_end_camera_id>("m_sUseEndCameraID", "");
    d.field<&C::m_checking>("m_sUseCheckingAction", "");
    d.field<&C::m_waits_after>("m_sUseCheckingToWaitingAction", "");
    d.field<&C::m_checking_camera>("m_sUseCheckingCamera", "");
    d.field<&C::m_checking_camera_id>("m_sUseCheckingCameraID", "");
}

void CMetroidDNAUsableComponent::declare(Declare<CMetroidDNAUsableComponent>& d) {
    using C = CMetroidDNAUsableComponent;
    d.read_only<&C::can_be_used>("bCanProceedWithUse");
    d.read_only<&C::should_be_explained>("bShouldHintUseDNA");
    d.field<&C::m_blink_effect>("m_sBlinkFX", "blink");
    d.field<&C::m_receive_effect>("m_sReceiveFX", "receive");
    d.field<&C::m_left_eye_glow>("m_sLeftEyeGlow", "liteyesa");
    d.field<&C::m_right_eye_glow>("m_sRightEyeGlow", "liteyesb");
    d.told<&C::explained>("SetHintUseDNAExecuted", "");
}

namespace {

constexpr int32_t kPlaces = 10;                      // that its model has

const StringId& dna() { static const StringId kName("ITEM_ADN"); return kName; }
const StringId& game_section() { static const StringId kName("GAME"); return kName; }
const StringId& is_explained() { static const StringId kName("DNAMechIntroDone"); return kName; }
const StringId& orb() { static const StringId kFile("props/unlockarea/adn_orb.wav"); return kFile; }   // @ 0x00750EE0
const StringId& open_action() { static const StringId kName("relaxon"); return kName; }

// The parts of its model for one DNA: 0x007929A4, 0x0079297C, 0x00792954 and the material at 0x007929CC.
struct Place { StringId closed, crystal, light, material; };
const Place& place(int32_t which) {
    static const auto name = [](const char* what, int32_t i, bool two_digits) { return StringId((std::string(what) + (two_digits && i == kPlaces ? "" : "0") + std::to_string(i)).c_str()); };
    static const std::vector<Place> kAll = [] {
        std::vector<Place> all;
        for (int32_t i = 1; i <= kPlaces; ++i)
            all.push_back({name("empty", i, true), name("cristal", i, false), name("dna", i, true), StringId(("MP_DNABubbleMtl00_04" + std::to_string(i)).c_str())});
        return all;
    }();
    return kAll[size_t(which)];
}

// What the original compares as whole numbers: NaN is after all.
bool is_past(float now, float when) { return std::bit_cast<int32_t>(now) > std::bit_cast<int32_t>(when); }

HeldModel* model_of(const CEntity& entity) {
    auto* const part = static_cast<CModelUpdaterComponent*>(entity.way(Way::kModelUpdater));
    return part ? part->m_held : nullptr;
}
// @ 0x005BC3A0, false without such a part
bool shows_part(const HeldModel& its, const StringId& name) {
    ModelObject* const model = its.m_object.m_item->model();
    const ObjectMeshId* const part = model ? model->find_id(name.hash()) : nullptr;
    return part && part->m_shown;
}
DrawnModel* drawn_of(const CEntity& entity) {
    CComponent* const part = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = part ? part->drawn_model() : nullptr;
    return drawn && drawn->model() ? drawn : nullptr;
}
CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }

CInventoryComponent* items_of_samus() {
    const CEntity* const player = g_game ? game_entities().m_player.get() : nullptr;
    return player ? dynamic_cast<CInventoryComponent*>(player->way(Way::kInventory)) : nullptr;
}

CHazarousPoolComponent* pool_called(const char* name) {
    static const StringId kPool("HAZAROUSPOOL");
    const CEntity* const its = game_entities().find(StringId(name), EntityLists::kAsScripts);
    return its ? dynamic_cast<CHazarousPoolComponent*>(its->part(kPool)) : nullptr;
}

StringId used_dna_of(const char* seal) { return StringId((std::string("entity_") + seal + "_usedDNA").c_str()); }

}  // namespace

// FIX (A): without such settings the original reads past their end.
const CCharClassMetroidDNAUsableComponent* CMetroidDNAUsableComponent::own() const {
    return settings && is_a(*settings, &CCharClassMetroidDNAUsableComponent::s_class) ? static_cast<const CCharClassMetroidDNAUsableComponent*>(settings) : nullptr;
}

int32_t CMetroidDNAUsableComponent::has(int32_t without) const {
    g_game->m_board.get(section_of_level(), m_kept_as, &without);
    return without;
}

void CMetroidDNAUsableComponent::set_scenario_params(MemoryStream& given) {
    CUsableComponent::set_scenario_params(given);
    char text[MemoryStream::kText + 1];
    if (!given.has_more()) return;
    given.read(&m_wants, 4);
    given.read_text(text);
    m_pool.set(text);
    for (String* const each : {&m_own_camera, &m_other_pool}) {
        if (!given.has_more()) return;
        given.read_text(text);
        each->set(text);
    }
}

void CMetroidDNAUsableComponent::pre_begin_play() {
    m_kept_as = used_dna_of(entity->name.c_str());
    CUsableComponent::pre_begin_play();
}

void CMetroidDNAUsableComponent::show_place(int32_t which, bool open) const {
    HeldModel* const model = model_of(*entity);
    if (!model || which >= kPlaces) return;          // FIX (A): the original reads on behind the names of its ten
    const Place& its = place(which);
    model->show_part(its.closed, !open);
    model->show_part(its.crystal, open);
    model->show_part(its.light, open);
}

// FIX (A): as in show_place.
void CMetroidDNAUsableComponent::fill_place(int32_t which, bool full, float seconds) const {
    DrawnModel* const drawn = drawn_of(*entity);
    if (!drawn || which < 0 || which >= kPlaces) return;
    const float color[4] = {0, 0, 0, full ? 1.0f : 0.0f};
    if (seconds > 0) drawn->change_mix_color(place(which).material, 1, color, seconds);
    else drawn->set_mix_color(place(which).material, 1, color);
}

void CMetroidDNAUsableComponent::glow(float how_much, float seconds) const {
    static const StringId kGlow("MP_FXMeshMtl00_00");
    DrawnModel* const drawn = drawn_of(*entity);
    float color[4]{1, 1, 1, 1};
    if (!drawn || !drawn->mix_color(kGlow, 0, color)) return;
    color[3] = !(how_much > 0) ? 0.0f : is_past(1.0f, how_much) ? how_much : 1.0f;
    drawn->change_mix_color(kGlow, 0, color, seconds);
}

void CMetroidDNAUsableComponent::begin_play() {
    player_is_reset(g_game->m_board);
    const int32_t used = has(0);
    const bool has_all = used == m_wants;
    for (int32_t i = 0; i < kPlaces; ++i) show_place(i, false), fill_place(i, false, 0);
    if (m_was_found)
        for (int32_t i = 0; i < m_wants && i < kPlaces; ++i) show_place(i, true), fill_place(i, i < used, 0);
    glow(m_was_found && !has_all && m_is_explained ? 1.0f : 0.0f, 0.1f);
    CAnimationComponent* const animation = has_all ? animation_of(*entity) : nullptr;
    if (!animation) return;
    animation->set_default(open_action());
    start_action(*entity, animation->m_default.c_str(), 1);
}

void CMetroidDNAUsableComponent::renew() {
    CUsableComponent::renew();
    m_takes = m_has_all = m_was_found = false;
    m_since = 0;
}

void CMetroidDNAUsableComponent::player_is_reset(Blackboard& kept) {
    CUsableComponent::player_is_reset(kept);
    if (int32_t used = 0; !kept.get(section_of_level(), m_kept_as, &used)) kept.set(section_of_level(), m_kept_as, int32_t{0});
    if (!kept.get(game_section().hash(), is_explained(), &m_is_explained)) kept.set(game_section().hash(), is_explained(), false);
}

bool CMetroidDNAUsableComponent::can_be_used() const {
    const CInventoryComponent* const items = items_of_samus();
    return items && items->amount(dna()) > 0;
}

bool CMetroidDNAUsableComponent::should_be_explained() const {
    bool is_done = true;
    return can_be_used() && g_game->m_board.get(game_section().hash(), is_explained(), &is_done) && !is_done;
}

uint32_t CMetroidDNAUsableComponent::found_section() const { return section_of_level(); }
StringId CMetroidDNAUsableComponent::found_name() const {
    return StringId((std::string(GameObject::blackboard_section_of(g_game->m_scenario).c_str()) + "|" + entity->name.c_str()).c_str());
}

StringId CMetroidDNAUsableComponent::use_action(uint32_t state) const {
    const CCharClassMetroidDNAUsableComponent* const its = own();
    if (state == kEnds && m_has_all) return its ? its->m_ends_with_all : StringId();
    if (state == kIdle && !m_has_all) return its ? its->m_waits_after : StringId();
    return CUsableComponent::use_action(state);
}

void CMetroidDNAUsableComponent::explained(MemoryStream&) {
    g_game->m_board.set(game_section().hash(), is_explained(), true);
    m_is_explained = true;
    glow(1, 0.1f);
    if (CFXComponent* const effects = effects_of(*entity)) effects->activate(m_blink_effect, true, false);   // FIX (A): without that part the original reads through null, here and in begin_begins
    play_effect_stream("streams/music/event_jingle_placeholder.wav");
    g_game->keep(String("AfterDNAStatueEnable"), String("[MANTAIN]"), {});
}

void CMetroidDNAUsableComponent::found_begins() {
    if (m_is_explained) CUsableComponent::found_begins(), glow(1, 1);
    m_until_next = 0;
}

void CMetroidDNAUsableComponent::found_steps(float delta) {
    static const StringId kFlash("actors/props/systemmechdna/fx/systemflash.bcptl");
    HeldModel* const model = model_of(*entity);
    if (!model) return;
    if (crt::gt_or_nan(m_until_next, 0)) {
        m_until_next = canonical(m_until_next - delta);
        return;
    }
    int32_t next = 0;
    while (next < m_wants && next < kPlaces && !shows_part(*model, place(next).closed)) ++next;
    if (next < m_wants && next < kPlaces) {
        show_place(next, true);
        Vector3 at{0, 0, 0};
        place_of_joint(*entity, place(next).crystal, &at);
        shared_effects().fire(kFlash, at, {0, 0, 0}, entity->drift_factor, {1, 1, 1});
        sound_of(*entity, orb(), {.volume = 1, .near = 500, .far = 2500, .pitch = 1.5f});
        if (next < m_wants - 1) {
            m_until_next = 0.2f;
            return;
        }
    }
    ask(kIdle);
}

void CMetroidDNAUsableComponent::player_comes() { lock_panels({.lower = true}); }

void CMetroidDNAUsableComponent::begin_begins() {
    if (CFXComponent* const effects = effects_of(*entity)) effects->activate(m_blink_effect, false, false);
    if (g_minimap) g_minimap->end_flash(true);       // @ 0x0050FF88
}

void CMetroidDNAUsableComponent::player_uses_it() {
    if (CFXComponent* const effects = effects_of(*entity)) effects->activate(m_receive_effect, true, false);
    static const StringId kBegins("props/unlockarea/adn_insert.wav"), kGoesOn("props/unlockarea/adn_insert_loop.wav");
    sound_of(*entity, kBegins, {.volume = 0.5f, .near = 500, .far = 2000, .pitch = 1});
    if (!sound_is_heard(m_sound)) m_sound = sound_of(*entity, kGoesOn, {.volume = 0.3f, .near = 500, .far = 2000, .pitch = 1, .fade_in = 2, .loops = true});
}

void CMetroidDNAUsableComponent::take_one() {
    float left = -1;
    if (CInventoryComponent* const items = items_of_samus()) {
        left = canonical(items->amount(dna()) - 1.0f);
        items->set(dna(), left);
    }
    end_sound(*entity, m_sound, canonical(canonical(left + 1.0f) * 0.65f));   // it fades out over as long as all of them take, and doesn't begin anew
    const int32_t now = has(-1) + 1;
    g_game->m_board.set(section_of_level(), m_kept_as, now);
    tell_of_seal(false);
    fill_place(now - 1, true, 0x1.f33332p-2f);       // 0.4875
    sound_of(*entity, orb(), {.volume = 1, .near = 500, .far = 2000, .pitch = 1});
}

bool CMetroidDNAUsableComponent::around_samus(StringId Its::* file, StringId Its::* camera, float exit_seconds, bool loops, const StringId& instead) const {
    const Its* const its = own();
    if (!its) return false;
    const StringId& played = instead.empty() ? its->*file : instead;
    CEntity* const samus = game_entities().m_first_player.get();
    if (!samus || played.empty()) return false;
    play_camera_around(samus, {.file = played, .camera = its->*camera, .exit_seconds = exit_seconds, .loops = loops});
    return true;
}

void CMetroidDNAUsableComponent::takes_on(float before) {
    constexpr float kTaken = 0.65f, kNext = 0.9f, kLast = 1.5f;
    if (!is_past(m_since, kTaken)) return;
    if (!is_past(before, kTaken)) return take_one();
    if (!is_past(m_since, kNext)) return;
    const int32_t used = has(-1);
    const CInventoryComponent* const items = items_of_samus();
    if (items && items->amount(dna()) > 0 && m_wants > used) {
        m_since = 0;
        return;
    }
    if (is_past(kLast, m_since)) return;
    m_since = 0;
    m_takes = false;
    glow(0, 1);
    if (CFXComponent* const effects = effects_of(*entity)) effects->activate(m_receive_effect, false, true);
    m_has_all = m_wants == used;
    if (!m_has_all) {
        choose_husk(g_game->m_scenario.c_str());
        around_samus(&Its::m_end_camera, &Its::m_end_camera_id, -1.0f, false);
        return;
    }
    play_music("k_matad_jinchozo", sound::kEvent, sound::kResumes, 0, 0, 2);
    CAnimationComponent* const animation = animation_of(*entity);
    if (!animation) return;
    animation->set_default(open_action());
    start_action(*entity, "activating", 0);
}

void CMetroidDNAUsableComponent::has_all_steps(float before) {
    static const StringId kSmartObject("SMARTOBJECT");
    constexpr float kLooks = 0.15f, kDrains = 1.4f, kIsOver = 4.6f;
    if (is_past(m_since, kLooks) && !is_past(before, kLooks)) around_samus(&Its::m_all_camera, &Its::m_all_camera_id, 1.1f, false, StringId(m_own_camera.c_str()));
    if (is_past(m_since, kDrains) && !is_past(before, kDrains)) {
        drain_pool();
        const CEntity* const platform = m_belongs_to.get();
        if (auto* const its = platform ? dynamic_cast<CWeightActivatedPlatformSmartObjectComponent*>(platform->part(kSmartObject)) : nullptr) its->finish();
    }
    if (is_past(m_since, kIsOver)) end_use(true);
}

void CMetroidDNAUsableComponent::use_steps(float delta) {
    const float before = m_since;
    m_since = canonical(before + delta);
    if (m_takes) return takes_on(before);
    if (m_has_all) return has_all_steps(before);
    if (g_husk_is_shown || !is_past(m_since, 0x1.ccccccp+0f)) return;
    if (!g_husk_is_chosen) around_samus(&Its::m_checking_camera, &Its::m_checking_camera_id, 0, true);
    m_since = g_husk_is_chosen ? 0 : 4.6f;           // with one the camera waits until she has let go
    end_use(true);
}

void CMetroidDNAUsableComponent::end_steps(float delta) {
    constexpr float kShows = 2.3f;
    m_since = canonical(m_since + delta);
    if (!g_husk_is_chosen && !g_husk_is_shown) {
        CUsableComponent::end_steps(delta);
        m_takes = false;
        return;
    }
    if (is_past(kShows, m_since) && !m_takes) {
        m_takes = around_samus(&Its::m_checking_camera, &Its::m_checking_camera_id, 0, true);
    } else if (is_past(m_since, kShows)) {
        const Husk* const its = light_chosen_husk(g_game->m_board);
        auto* const menu = static_cast<CIngameMenu*>(g_game->m_menu_of_play.get());
        if (its && menu) menu->say_husk(StringId(its->name.c_str()));
    }
}

// FIX (A): what goes by the pool's name and isn't one is left alone; the original goes on with null.
void CMetroidDNAUsableComponent::drain_pool() {
    const bool is_named = game_entities().find(StringId(m_pool.c_str()), EntityLists::kAsScripts);
    if (!is_named && !game_entities().find(StringId("LE_HazarousPool"), EntityLists::kAsScripts)) return;
    if (CHazarousPoolComponent* const pool = pool_called(is_named ? m_pool.c_str() : "LE_HazarousPool")) pool->drain();
    if (CHazarousPoolComponent* const other = pool_called(m_other_pool.c_str())) other->fill();
    fill_life();
    fill_ammunition();
    fill_special_energy();
}

bool approach_seal(const char* seal, int32_t wants, bool sounds) {
    static const StringId kSeal("CurrentDNAMechID"), kLevel("CurrentDNAMechScenario"), kWants("CurrentDNAMechMax"), kUsable("USABLE");
    Blackboard& board = g_game->m_board;
    String now("");
    board.get(game_section().hash(), kSeal, &now);
    int32_t used = 0;
    if (!*now.c_str()) board.get(g_game->m_scenario.hash(), used_dna_of(seal), &used);
    if (!*now.c_str() && used < 1) {
        board.set(game_section().hash(), kSeal, String(seal));
        board.set(game_section().hash(), kLevel, String(g_game->m_scenario.c_str()));
        board.set(game_section().hash(), kWants, wants);
        tell_of_seal(true);
        if (sounds) play_menu_sound("gui/hud_eggfound.wav");      // @ 0x0018C940
    }
    const CEntity* const its = game_entities().find(StringId(seal), EntityLists::kAsScripts);
    if (auto* const part = its ? dynamic_cast<CMetroidDNAUsableComponent*>(its->part(kUsable)) : nullptr; part && !part->was_found()) part->find();
    return its;
}

}  // namespace msr::game

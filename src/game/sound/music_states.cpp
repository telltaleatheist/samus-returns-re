#include "game/sound/music_states.h"

#include <algorithm>
#include <string>

#include "crt/arm_float.h"
#include "game/data/file_reader.h"
#include "game/sound/music_keeper.h"

namespace msr::sound {
namespace {

constexpr int kMostChanges = 10;                // in a step
constexpr float kPause = 0.5f;                  // seconds, from the end of a piece to what follows

MusicState state_of(const std::string& name) {
    return name == "RELAX" ? MusicState::kRelax : name == "DEATH" ? MusicState::kDeath : name == "COMBAT" ? MusicState::kCombat : MusicState::kNothing;
}

const StringId& any() {                         // at 0x0070816C
    static const StringId kAny("default");
    return kAny;
}

}  // namespace

// Which kind of boss, in which level, made by which group, and what goes on. Without a state there is no piece for all three, and the level's own goes on.
void MusicStates::read(data::FileReader& from) {
    m_pieces.clear();
    from.take<uint32_t>();                      // how many in all, for the room
    const auto bosses = from.take<int32_t>();
    for (int32_t i = 0; i < bosses && from.good(); ++i) {
        OfFight its;
        its.boss = StringId(from.text());
        const auto levels = from.take<int32_t>();
        for (int32_t k = 0; k < levels && from.good(); ++k) {
            its.level = StringId(from.text());
            const auto groups = from.take<int32_t>();
            for (int32_t n = 0; n < groups && from.good(); ++n) {
                its.group = StringId(from.text());
                const auto states = from.take<int32_t>();
                if (!states && from.good()) {
                    OfFight none = its;
                    none.fade_in = none.fade_out = -1, none.surroundings = 1;
                    for (const auto each : {MusicState::kRelax, MusicState::kDeath, MusicState::kCombat}) none.state = each, m_pieces.push_back(none);
                }
                for (int32_t m = 0; m < states && from.good(); ++m) {
                    OfFight piece = its;
                    piece.state = state_of(from.text());
                    const auto count = from.take<int32_t>();
                    for (int32_t p = 0; p < count && from.good(); ++p) {
                        piece.place = from.take<int32_t>();
                        piece.file = StringId(from.text());
                        piece.fade_in = from.take<float>(), piece.fade_out = from.take<float>(), piece.volume = from.take<float>();
                        from.skip(8);
                        piece.repeats = from.take<int32_t>();
                        piece.crosses = from.take<uint8_t>() != 0;
                        piece.surroundings = from.take<float>();
                        piece.fades.clear();
                        const auto fades = from.take<int32_t>();
                        for (int32_t q = 0; q < fades && from.good(); ++q) {
                            const MusicState next = state_of(from.text());
                            piece.fades.emplace_back(next, from.take<float>());
                        }
                        if (from.good()) m_pieces.push_back(piece);   // FIX (A): the original reads on behind the file's end
                    }
                }
            }
        }
    }
}

void MusicStates::set_mode(MusicMode mode) {
    m_next_mode = mode;
    if (!m_steps) change_mode();
}

void MusicStates::change_mode() {
    if (m_mode != m_next_mode) {
        if (m_mode == MusicMode::kInGame) {     // 0x0057BC98
            m_state_before = m_state;
            m_next_state = MusicState::kNothing;
            if (m_next_mode == MusicMode::kMainMenu) m_keeper.stop(kAllMusic, kThenNext | kStopClears | kNorWaiting, 0);
        }
        m_mode = m_next_mode;
        if (m_mode == MusicMode::kInGame) m_next_state = m_state_before;   // 0x0057BF4C
    }
    m_next_mode = MusicMode::kNone;
}

void MusicStates::begin_level() {
    set_mode(MusicMode::kInGame);
    ask(MusicState::kRelax, 0.5f);
}

void MusicStates::ask(MusicState state, float in, bool always) {
    if (always) m_is_kept = false;
    if (m_is_kept || !(always || m_mode == MusicMode::kInGame)) return;
    m_asked = state;
    m_in = in;
    m_waited = 0;
    if (in <= 0) m_next_state = state;
}

void MusicStates::step(float delta) {
    m_steps = true;
    for (int i = 0; i < kMostChanges; ++i) {
        if (m_mode == MusicMode::kInGame) step_play(delta);
        if (m_next_mode == MusicMode::kNone) break;
        change_mode();
    }
    m_steps = false;
}

void MusicStates::step_play(float delta) {
    if (m_waited >= 0 && m_in >= 0 && m_asked != MusicState::kNothing && !fight().is_her_end) {
        m_waited = crt::canonical(m_waited + delta);
        if (m_waited >= m_in) m_next_state = m_asked;
    }
    if (m_next_state != MusicState::kNone) change_state();
    for (int i = 0; i < kMostChanges; ++i) {
        if (m_state == MusicState::kCombat && fight().boss.empty() && (m_next_mode == MusicMode::kNone ? m_mode : m_next_mode) != MusicMode::kMainMenu)   // 0x0057C52C
            ask(MusicState::kRelax, 0);
        if (m_next_state == MusicState::kNone) break;
        change_state();
    }
}

void MusicStates::change_state() {
    if (m_state != m_next_state) {
        const MusicState next = m_next_state;
        leave(m_state, next);
        m_state = next;
        enter(next);
        m_asked = MusicState::kNothing;         // 0x005E3B90
        m_in = m_waited = -1;
    }
    m_next_state = MusicState::kNone;
}

void MusicStates::enter(MusicState state) {
    if (state == MusicState::kRelax) m_keeper.stop(1u << kState, kThenNext | kNorWaiting, 0);
    else if (state == MusicState::kDeath) begin_fight(state);
    else if (state == MusicState::kCombat) fight().boss.empty() ? ask(MusicState::kRelax, 0) : begin_fight(state);
}

void MusicStates::leave(MusicState state, MusicState next) {
    if ((state != MusicState::kDeath && state != MusicState::kCombat) || !m_plays) return;
    m_plays = false;
    const auto fade = std::ranges::find(m_fades, next, &std::pair<MusicState, float>::first);
    m_keeper.stop(1u << kState, kThenNext, fade == m_fades.end() ? -1 : fade->second);
}

void MusicStates::begin_fight(MusicState state) {
    const auto found = find(state);
    m_plays = false;
    m_fades.clear();
    if (found[0]) m_fades = found[0]->fades;
    for (size_t place = 0; place < found.size(); ++place) {
        const OfFight* const its = found[place];
        if (!its || !*its->file.c_str()) continue;
        Piece piece;
        piece.repeats = its->repeats;
        piece.when_over = [this, state](const char*) { is_over(state); };
        piece.file = its->file;
        piece.importance = kState;
        piece.volume = its->volume;
        piece.fade_out = its->fade_out, piece.fade_in = its->fade_in;
        piece.change = its->crosses ? 2 : 1;
        piece.surroundings = its->surroundings;
        m_plays = true;
        m_keeper.play(place, piece, kResumes);
    }
}

void MusicStates::is_over(MusicState state) {
    if (m_state != state) return;
    if (state == MusicState::kCombat && m_next_state != MusicState::kNone && m_next_state != state) return;
    ask(MusicState::kRelax, kPause);
}

// The one for just this level counts before one for any, and so does the one for just this group.
std::array<const MusicStates::OfFight*, 2> MusicStates::find(MusicState state) const {
    const Fight now = fight();
    std::array<const OfFight*, 2> found{};
    for (const OfFight& each : m_pieces) {
        if (each.state != state || uint32_t(each.place) >= found.size() || !(each.boss == now.boss)) continue;
        if (!(each.level == now.level || each.level == any()) || !(each.group == now.group || each.group == any())) continue;
        const OfFight*& best = found[size_t(each.place)];
        if (!best || (best->level == any() && !(each.level == any())) || (best->group == any() && !(each.group == any()))) best = &each;
    }
    return found;
}

}  // namespace msr::sound

#include "game/sound/music_keeper.h"

#include <algorithm>
#include <utility>

#include "game/data/file_reader.h"
#include "game/sound/sound_player.h"

namespace msr::sound {

namespace {

bool is_there(const Piece& piece) { return *piece.file.c_str() != 0; }

}  // namespace

void MusicKeeper::read(data::Bytes file) {
    m_defined.clear();
    data::FileReader from(file);
    from.skip(8);                                    // "MDEF" and a version, which it doesn't look at
    from.take<uint32_t>();                           // how many in all, for the room
    const auto names = from.take<int32_t>();
    for (int32_t i = 0; i < names && from.good(); ++i) {
        const StringId name(from.text());
        const auto count = from.take<int32_t>();
        for (int32_t k = 0; k < count && from.good(); ++k) {
            Defined its;
            its.name = name;
            its.place = from.take<int32_t>();
            its.file = StringId(from.text());
            from.skip(8);
            its.repeats = from.take<int32_t>();
            its.fade_in = from.take<float>(), its.fade_out = from.take<float>(), its.volume = from.take<float>();
            its.crosses = from.take<uint8_t>() != 0;
            its.surroundings = from.take<float>();
            if (from.good()) m_defined.push_back(its);   // FIX (A): the original reads on behind the file's end
        }
    }
    m_states.read(from);
}

float MusicKeeper::volume_of(const StringId& file) const {
    const auto found = std::ranges::find(m_defined, file, &Defined::file);
    if (found != m_defined.end()) return found->volume;
    const auto of_fight = std::ranges::find(m_states.pieces(), file, &MusicStates::OfFight::file);
    return of_fight == m_states.pieces().end() ? 1 : of_fight->volume;
}

bool MusicKeeper::play(const StringId& name, uint32_t importance, uint32_t way, float fade_out, float fade_in, uint32_t change, int32_t from) {
    if (!*name.c_str()) return false;
    if (way & kClearsWaiting)
        for (Place& each : m_places) each.waiting.clear();
    std::array<Piece, 2> pieces;
    const auto first = std::ranges::find(m_defined, name, &Defined::name);   // 0x001D96F4
    for (auto each = first; each != m_defined.end() && each->name == name; ++each) {
        if (uint32_t(each->place) >= pieces.size()) continue;
        Piece& piece = pieces[size_t(each->place)];
        piece.repeats = each->repeats;
        piece.file = each->file;
        piece.volume = each->volume;
        piece.fade_in = each->fade_in, piece.fade_out = each->fade_out;
        piece.change = each->crosses ? 2 : 1;
        piece.surroundings = each->surroundings;
    }
    for (size_t place = 0; place < pieces.size(); ++place) {
        Piece& piece = pieces[place];
        if (!is_there(piece)) continue;
        if (fade_in >= 0) piece.fade_in = fade_in;
        if (fade_out >= 0) piece.fade_out = fade_out;
        if (change) piece.change = change;
        piece.from = from;
        piece.importance = importance;
        play(place, piece, way);
    }
    return is_there(pieces[0]) || is_there(pieces[1]);
}

void MusicKeeper::play(size_t place, const Piece& piece, uint32_t way) {
    if (place >= m_places.size()) return;            // FIX (A): the original makes room for more, which nothing asks for
    Place& at = m_places[place];
    if (is_there(at.now) && at.now.file == piece.file) {
        begin(at, piece, way);
        return;
    }
    const bool waits = (m_loads && piece.importance != kLoading) || (is_there(at.now) && piece.importance < at.now.importance);
    if (waits && !(way & kInstead)) {
        Piece later = piece;
        later.from = 0;
        if (is_there(later)) keep_waiting(at, std::move(later));
        return;
    }
    if (is_there(at.now)) {
        const bool matters_more = piece.importance > at.now.importance;
        if ((way & kResumes || matters_more) && !(way & (kForgets | kClearsWaiting))) {
            Piece later = at.now;                    // 0x001E8140
            later.from = way & kResumes ? m_player.streams().sample_of(later.file) : 0;
            keep_waiting(at, std::move(later));
        }
        end(at, piece.fade_out);
    }
    begin(at, piece, way);
}

void MusicKeeper::keep_waiting(Place& at, Piece piece) {
    forget(at, 1u << piece.importance);
    const auto before = std::ranges::find_if(at.waiting, [&piece](const Piece& each) { return each.importance >= piece.importance; });
    at.waiting.insert(before, std::move(piece));
}

void MusicKeeper::forget(Place& at, uint32_t importances) {
    std::erase_if(at.waiting, [importances](const Piece& each) { return importances >> each.importance & 1; });
}

// Left out: while the music is held, one that begins is held too (+0x3C, 0x001E4958), but for kNeverHeld.
void MusicKeeper::begin(Place& at, const Piece& piece, uint32_t way) {
    if (!is_there(piece)) return;
    StreamPlayer& streams = m_player.streams();
    StreamStart how;
    how.repeats = piece.repeats;
    how.volume = piece.follows_volume ? piece.volume * m_volume : piece.volume;
    how.fade_in = piece.fade_in;
    how.wait = piece.change != 2 && streams.count(1u << kMusic) ? piece.fade_out : 0;
    how.from = way & kFromLoop ? -1 : piece.from;
    if (m_enabled && streams.begin(kMusic, piece.file, how)) m_player.set_group_volume(kSurroundings, piece.surroundings, how.fade_in + how.wait);
    at.now = piece;
}

void MusicKeeper::end(Place& at, float fade_out) {
    if (!is_there(at.now)) return;
    if (fade_out < 0) fade_out = at.now.fade_out;
    const Piece was = at.now;
    if (fade_out > 0) m_player.streams().fade(was.file, fade_out, 0);
    else m_player.streams().stop(was.file);
    at.now.from = 0;
    at.now.file = {};
    at.now.importance = 1;
    if (was.when_over) was.when_over(was.file.c_str());
}

void MusicKeeper::stop(uint32_t importances, uint32_t how, float fade_out) {
    for (size_t place = 0; place < m_places.size(); ++place) {
        Place& at = m_places[place];
        if (how & kStopClears) at.waiting.clear();
        const bool stops = is_there(at.now) && importances >> at.now.importance & 1;
        if (stops) end(at, fade_out);
        if (how & kNorWaiting) forget(at, importances);
        if (!stops) continue;
        if (how & kThenNext) next(place);
        else m_player.set_group_volume(kSurroundings, 1, fade_out >= 0 ? fade_out : 1);
    }
}

void MusicKeeper::next(size_t place) {
    Place& at = m_places[place];
    if (at.waiting.empty()) {
        if (place == 0) m_player.set_group_volume(kSurroundings, 1, 0.5f);
        return;
    }
    const Piece piece = std::move(at.waiting.back());
    at.waiting.pop_back();
    begin(at, piece, 0);
}

void MusicKeeper::load(bool loads) {
    if (m_loads == loads) return;
    m_loads = loads;
    constexpr float kFade = 0.5f;
    if (loads) return stop(kAllMusic & ~(1u << kLoading), 0, kFade);
    stop(1u << kLoading, kNorWaiting, kFade);
    for (size_t place = 0; place < m_places.size(); ++place) next(place);
}

bool MusicKeeper::plays(const StringId& name, uint32_t importances) const {
    std::array<StringId, 2> files;
    for (const Defined& each : m_defined)
        if (each.name == name && uint32_t(each.place) < files.size()) files[size_t(each.place)] = each.file;
    return std::ranges::any_of(m_places, [&](const Place& at) {
        return is_there(at.now) && importances >> at.now.importance & 1 && std::ranges::find(files, at.now.file) != files.end();
    });
}

void MusicKeeper::step(float delta) {
    if (!m_enabled) return;
    m_states.step(delta);
    for (size_t place = 0; place < m_places.size(); ++place) {
        Place& at = m_places[place];
        if (!is_there(at.now) || m_player.streams().is_there(at.now.file)) continue;
        if (at.now.when_over) at.now.when_over(at.now.file.c_str());
        at.now.file = {};
        at.now.importance = 1;
        next(place);
    }
}

void MusicKeeper::set_volume(float volume) {
    if (m_volume == volume || m_volume_is_kept) return;
    for (const Place& each : m_places)
        if (is_there(each.now) && each.now.follows_volume) m_player.streams().fade(each.now.file, 0.5f, each.now.volume * volume);
    m_volume = volume;
}

void MusicKeeper::enable(bool on) {
    if (m_enabled == on) return;
    m_enabled = on;
    if (!on) {
        m_player.streams().end_group(kMusic, 0);
        return;
    }
    for (Place& each : m_places) begin(each, Piece(each.now), kInstead);
}

}  // namespace msr::sound

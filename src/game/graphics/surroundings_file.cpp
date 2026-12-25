#include "game/graphics/surroundings_file.h"

#include <algorithm>
#include <cstring>
#include <type_traits>

namespace msr::game {
namespace {

constexpr size_t kHead = 8;           // what the file is, and its version: nothing looks at them
constexpr size_t kLongestName = 0x100;

class Reader {
 public:
    Reader(const uint8_t* data, size_t size) : at_(data), end_(data + size) {}

    void skip(size_t count) {
        if (take(count)) at_ += count;
    }
    template <typename T>
    void read(T& out) {
        static_assert(std::is_same_v<std::remove_all_extents_t<T>, float> || std::is_same_v<T, int32_t> || std::is_same_v<T, Vector3>);
        if (!take(sizeof out)) return;
        std::memcpy(&out, at_, sizeof out);
        at_ += sizeof out;
    }
    // FIX (A): the original reads on past the room it has for a name; one that long is refused.
    void read(StringId& out) {
        const uint8_t* const last = at_ + std::min<size_t>(end_ - at_, kLongestName);
        const uint8_t* const end = std::find(at_, last, uint8_t{0});
        whole_ = whole_ && end != last;
        if (!whole_) return;
        out = StringId(reinterpret_cast<const char*>(at_));
        at_ = end + 1;
    }
    void read(SurroundingsPreset::From& out) {
        read(out.m_name);
        read(out.m_speed);
    }
    void read(SurroundingsPreset::FromBoth& out) {
        read(out.m_name);
        read(out.m_speed);
        read(out.m_second_speed);
    }
    template <typename T>
    void read(List<T>& out) {
        int32_t count = 0;
        read(count);
        if (count > 0) read(out, count);   // else what was there stays
    }
    template <typename T>
    void read(List<T>& out, int32_t count) {
        if (!take(count < 0 ? SIZE_MAX : static_cast<size_t>(count))) return;   // FIX (A): each has a byte at least
        out.resize(static_cast<uint32_t>(count));
        for (T& each : out) read(each);
    }
    void read(SurroundingsPreset& p) {
        read(p.m_name);
        read(p.m_fog_speed), read(p.m_fog_color), read(p.m_fog_reach_speed), read(p.m_fog_reach), read(p.m_fog_from);
        read(p.m_overall_speed), read(p.m_overall_light), read(p.m_overall_from);
        read(p.m_depth_speed), read(p.m_depth_color), read(p.m_depth), read(p.m_depth_from);
        read(p.m_picture_speed), read(p.m_picture_color), read(p.m_picture_strength_speed), read(p.m_picture_strength), read(p.m_picture_from);
        read(p.m_player_speed), read(p.m_player_colors), read(p.m_player_range_speed), read(p.m_player_range), read(p.m_player_from);
        read(p.m_sky_speed), read(p.m_sky), read(p.m_ground_speed), read(p.m_ground), read(p.m_corner_from);
        read(p.m_bloom_speed), read(p.m_bloom), read(p.m_bloom_from);
    }

    bool whole() const { return whole_; }

 private:
    bool take(size_t count) { return whole_ = whole_ && static_cast<size_t>(end_ - at_) >= count; }

    const uint8_t* at_;
    const uint8_t* end_;
    bool whole_ = true;
};

}  // namespace

bool read_surroundings(const uint8_t* data, size_t size, List<SurroundingsPreset>* presets) {
    Reader reader(data, size);
    reader.skip(kHead);
    int32_t count = 0;
    reader.read(count);
    reader.read(*presets, count);
    if (!reader.whole()) presets->clear();   // FIX (A): the original goes on with names of spaces and what the memory held
    return reader.whole();
}

}  // namespace msr::game

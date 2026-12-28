// Ours: the world drawn wider than on the 3DS, with more of it at both sides. What the game asks of its view, and what the drawing tells the game, is as on the 3DS. docs/wide-view.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/graphics/scene_objects.h"

namespace msr::game {

struct Bounds;
struct Material;
struct PoolItem;

inline constexpr int32_t kTopLength = 400, kWideBeside = 13;   // 426 by 240 is as near to 16 to 9 as whole points get
// Points at each side of the 400 that the 3DS shows; 0: the original's drawing. Set before the drawing starts.
inline int32_t g_points_beside = 0;
inline float beside_factor() { return float(kTopLength + 2 * g_points_beside) / float(kTopLength); }

// Only at the sides, where the 3DS doesn't show it. Changes nothing of the thing.
bool is_seen_beside(const Bounds& bounds, const CameraView& view);
bool would_be_seen(const Bounds& bounds, const CameraView& view);   // by the 3DS's, as is_seen has it for the large pool

// A material keeps its settings from its first draw on. One that is drawn first at the sides forgets them after it, so that it is kept when the original would.
class KeptBeside {
public:
    KeptBeside(DrawnItem* const* items, uint32_t count, PoolItem* const* seen, uint32_t seen_count, uint32_t beside_count);
    ~KeptBeside();
    KeptBeside(const KeptBeside&) = delete;
    KeptBeside& operator=(const KeptBeside&) = delete;

private:
    std::vector<Material*> m_early;
};

}  // namespace msr::game

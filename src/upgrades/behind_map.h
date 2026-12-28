// Ours: whether a creature that fights Samus is behind the small map, and how far the map gives way to it. docs/map-view.md, "When a creature is behind it".
#pragma once

namespace msr {

struct ViewPart {
    float left, top, right, bottom;   // in shares of the view, from its upper left corner
};

// A creature that fights her is seen there, or would be, were nothing over the view.
bool is_fighter_at(const ViewPart& part);

// From 0, the map as ever, to 1, as see-through as the settings have it.
class GivesWay {
public:
    void step(const ViewPart& map);   // once a step
    void forget() { far_ = 0, is_behind_ = false, share_ = 0; }
    bool is_behind() const { return is_behind_; }
    float share() const { return share_; }

private:
    bool is_behind_ = false;
    int far_ = 0;                     // steps since the last creature was near the map
    float share_ = 0;
};

}  // namespace msr

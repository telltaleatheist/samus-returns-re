// Ours: whether a creature that fights Samus, or she herself, is behind what lies over the view, and how far that gives way. docs/map-view.md, "When a creature is behind it".
#pragma once

namespace msr {

struct ViewPart {
    float left, top, right, bottom;   // in shares of the view, from its upper left corner
};

// A creature that fights her is seen there, or would be, were nothing over the view.
bool is_fighter_at(const ViewPart& part);
bool is_samus_at(const ViewPart& part);

enum class Behind { kFighters, kFightersAndSamus };

// From 0, all as ever, to 1, as see-through as the settings have it.
class GivesWay {
public:
    void step(const ViewPart& place, Behind who = Behind::kFighters);   // once a step
    void forget() { far_ = 0, is_behind_ = false, share_ = 0; }
    bool is_behind() const { return is_behind_; }
    float share() const { return share_; }

private:
    bool is_behind_ = false;
    int far_ = 0;                     // steps since the last creature was near it
    float share_ = 0;
};

}  // namespace msr

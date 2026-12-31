// Ours: the gift bags in the game that runs. Every half hour of play brings one, and what is won is kept in the game's own blackboard, so it goes back with the time after a death. docs/gift-bags.md.
#pragma once
#include <vector>

#include "platform/settings/settings.h"
#include "upgrades/gift_order.h"

namespace msr {

class GiftBags {
public:
    explicit GiftBags(GiftSetting setting);
    ~GiftBags();
    GiftBags(const GiftBags&) = delete;
    GiftBags& operator=(const GiftBags&) = delete;

    void step();                                          // once a step
    GiftBook book() const;                                // of the game now; with all open one of each lasting gift that isn't there yet, and the Metroid finder
    GiftSetting setting() const { return setting_; }
    void set(GiftSetting setting) { setting_ = setting; }   // counts at once, and what the game has of bags stays
    bool are_there() const { return setting_ != GiftSetting::kNone; }
    bool are_won() const { return setting_ == GiftSetting::kPlay; }   // by playing: they have numbers

    enum class Use { kYes, kFull, kNotNow, kNoneLeft, kIsMarked };   // kFull: it would do nothing, or she has that tank; kNotNow: she has nothing that it fills; kNoneLeft: no Metroid is left on this map; kIsMarked: one is marked already
    Use can_use(Gift gift) const;
    static bool is_asked_first(Gift gift);                // a Reserve Tank, which can't be taken out again
    static bool is_for_gallery(Gift gift);                // what it opens is seen at the title
    bool use(Gift gift);                                  // whether it could; then there is one less
    void look_at(const std::vector<Gift>& gifts);         // they aren't new any more

private:
    void finish(game::Blackboard& saved);
    GiftBook won() const;                                 // what the game's section says

    GiftSetting setting_;
    GiftRandom random_;
};

extern GiftBags* g_gift_bags;   // the one of the game that runs, or null

}  // namespace msr

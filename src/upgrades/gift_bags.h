// Ours: the gift bags in the game that runs. Every half hour of play brings one, and what is won is kept in the game's own blackboard, so it goes back with the time after a death. docs/gift-bags.md.
#pragma once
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
    GiftBook book() const;                                // of the game now
    void use(GiftSetting setting) { setting_ = setting; }

private:
    void finish(game::Blackboard& saved);

    GiftSetting setting_;
    GiftRandom random_;
};

extern GiftBags* g_gift_bags;   // the one of the game that runs, or null

}  // namespace msr

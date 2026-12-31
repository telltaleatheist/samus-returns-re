// Ours: the gift bags that are won by playing, as numbers: which there are, when each comes, and what a game has of them. All that may be changed by taste is in the one table in gift_order.cpp. docs/gift-bags.md.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>

#include "game/engine/blackboard.h"

namespace msr {

enum class Gift : uint8_t { kEnergy, kMissiles, kSuperMissiles, kPowerBombs, kAeion, kMetroidFinder, kEnergyTank, kAeionTank, kMissileTank, kFusionMode, kMetroid2Art, kConceptArt, kMusic };
inline constexpr size_t kGifts = 13;

struct GiftKind {
    char letter;             // it stands for it in the save, so it never changes
    const char* name;        // what the save calls their number, the same
    int bags;                // of it in the order
    int first, last;         // the bags among which a permanent one lies, from 1 on; 0: a common one, which fills the rest
    bool is_permanent() const { return first > 0; }
};
const GiftKind& gift_kind(Gift gift);
int gift_bags_due(float seconds);                         // so many are won by then
int gift_bags_in_order();

// Numbers of its own (SplitMix64), so the game's are the same with bags and without.
class GiftRandom {
public:
    explicit GiftRandom(uint64_t seed) : state_(seed) {}
    size_t below(size_t most);

private:
    uint64_t state_;
};
std::string gift_order(GiftRandom& random);               // a letter for each bag

// What a game's section of the blackboard says about its bags.
struct GiftBook {
    enum class State { kNone, kGood, kDamaged, kLater };  // kLater: of a later version of ours, which is left alone
    State state = State::kNone;
    std::string order;
    int given = 0;
    std::array<int, kGifts> held{};                       // not used yet
    std::array<bool, kGifts> looked_at{};
    bool finished = false;                                // the game was, and what is missing is still to be given

    int& of(Gift gift) { return held[size_t(gift)]; }
};
GiftBook read_gifts(game::Blackboard& board, int due);    // changes nothing, and makes no section
void write_gifts(game::Blackboard& board, const GiftBook& book);

struct GiftRules {
    std::function<bool(Gift)> has;                        // a permanent one is there already
    std::function<bool(Gift)> is_of_use;                  // she can have what it fills
};
// All bags that are due by then go into the board. Whether it changed anything.
bool give_gifts(game::Blackboard& board, float seconds, const GiftRules& rules, GiftRandom& random);
// The game of that board is finished: with the next step in it all permanent ones that are missing are given.
void finish_gifts(game::Blackboard& board, float seconds, GiftRandom& random);

}  // namespace msr

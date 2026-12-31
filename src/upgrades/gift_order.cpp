#include "upgrades/gift_order.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace msr {
namespace {

using game::Blackboard;

constexpr float kSecondsToOne = 30 * 60;
// In the order of Gift. The bags of all lines together are the order's length; after it only common ones come.
constexpr GiftKind kKinds[kGifts] = {
    {'e', "Energy", 7, 0, 0},           {'m', "Missiles", 7, 0, 0},           {'s', "SuperMissiles", 2, 0, 0},   {'p', "PowerBombs", 1, 0, 0},      {'a', "Aeion", 2, 0, 0},
    {'f', "MetroidFinder", 2, 0, 0},    {'E', "EnergyTank", 1, 1, 10},        {'A', "AeionTank", 1, 1, 10},      {'M', "MissileTank", 1, 1, 10},    {'F', "FusionMode", 1, 11, 20},
    {'2', "Metroid2Art", 1, 11, 20},    {'C', "ConceptArt", 1, 11, 20},       {'S', "Music", 1, 11, 20},
};
constexpr Gift kInPlaceOfOthers[] = {Gift::kEnergy, Gift::kMissiles};   // in turn, for what is of no use or there already

constexpr int kVersion = 1;                              // a later one is for a section that this one would misread
constexpr int kMostHeld = 999, kMostDue = 100'000;
constexpr size_t kLongestOrder = 1000;

const uint32_t kSection = StringId("GIFT_BAGS").hash();
const StringId kVersionName("Version"), kOrder("Order"), kGiven("Given"), kLookedAt("LookedAt"), kFinished("Finished");
const std::array<StringId, kGifts>& names() {
    static const auto all = [] {
        std::array<StringId, kGifts> made;
        for (size_t i = 0; i < kGifts; ++i) made[i] = StringId(kKinds[i].name);
        return made;
    }();
    return all;
}

int number_of(char letter) {
    for (size_t i = 0; i < kGifts; ++i)
        if (kKinds[i].letter == letter) return int(i);
    return -1;
}

Gift in_place_of_others(int number) { return kInPlaceOfOthers[size_t(number) % std::size(kInPlaceOfOthers)]; }

// The bag of that number, from 0 on. After the order its common ones come again, one after the other.
Gift gift_in(const std::string& order, int number) {
    if (size_t(number) < order.size()) return Gift(number_of(order[size_t(number)]));
    std::vector<Gift> common;
    for (const char letter : order)
        if (const auto gift = Gift(number_of(letter)); !gift_kind(gift).is_permanent()) common.push_back(gift);
    return common.empty() ? in_place_of_others(number) : common[(size_t(number) - order.size()) % common.size()];
}

void give(GiftBook& book, Gift gift) {
    int& held = book.of(gift);
    held = std::min(held + 1, kMostHeld);
    book.looked_at[size_t(gift)] = false;
}

bool number(Blackboard& board, const StringId& name, int least, int most, int* out) {
    int32_t value = 0;
    if (!board.get(kSection, name, &value) || value < least || value > most) return false;
    *out = value;
    return true;
}

}  // namespace

size_t GiftRandom::below(size_t most) {
    uint64_t mixed = state_ += 0x9E3779B97F4A7C15u;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return size_t((mixed ^ (mixed >> 31)) % most);
}

const GiftKind& gift_kind(Gift gift) { return kKinds[size_t(gift)]; }

int gift_bags_due(float seconds) {
    if (!(seconds > 0)) return 0;                        // so is what isn't a number
    return int(std::min(seconds / kSecondsToOne, float(kMostDue)));
}

int gift_bags_in_order() {
    int all = 0;
    for (const GiftKind& each : kKinds) all += each.bags;
    return all;
}

std::string gift_order(GiftRandom& random) {
    std::string order(size_t(gift_bags_in_order()), ' '), common;
    for (const GiftKind& each : kKinds)
        for (int i = 0; i < each.bags; ++i) {
            if (!each.is_permanent()) {
                common += each.letter;
                continue;
            }
            std::vector<size_t> free;
            for (size_t at = size_t(each.first - 1); at < std::min(size_t(each.last), order.size()); ++at)
                if (order[at] == ' ') free.push_back(at);
            if (free.empty()) free.push_back(order.find(' '));
            order[free[random.below(free.size())]] = each.letter;
        }
    for (char& place : order) {
        if (place != ' ') continue;
        const size_t at = random.below(common.size());
        place = common[at];
        common.erase(at, 1);
    }
    return order;
}

GiftBook read_gifts(Blackboard& board, int due) {
    GiftBook book;
    if (!board.has_section(kSection)) return book;
    int version = 0;
    if (board.get(kSection, kVersionName, &version) && version > kVersion) {
        book.state = GiftBook::State::kLater;
        return book;
    }
    bool good = version == kVersion;
    String text("");
    if (board.get(kSection, kOrder, &text)) book.order = text.c_str();
    if (book.order.empty() || book.order.size() > kLongestOrder || std::any_of(book.order.begin(), book.order.end(), [](char each) { return number_of(each) < 0; })) book.order.clear(), good = false;
    // One more than are due is right: the time that is kept with it may be up to a second older.
    if (!number(board, kGiven, 0, due + 1, &book.given)) book.given = due, good = false;
    for (size_t i = 0; i < kGifts; ++i)
        if (!number(board, names()[i], 0, kMostHeld, &book.held[i])) good = false;
    if (board.get(kSection, kLookedAt, &text))
        for (const char* letter = text.c_str(); *letter; ++letter) {
            const int its = number_of(*letter);
            if (its >= 0) book.looked_at[size_t(its)] = true;
            good &= its >= 0;
        }
    board.get(kSection, kFinished, &book.finished);
    book.state = good ? GiftBook::State::kGood : GiftBook::State::kDamaged;
    return book;
}

// A value that is there keeps its kind, whatever is written over it, so what is damaged goes first.
void write_gifts(Blackboard& board, const GiftBook& book) {
    if (book.state != GiftBook::State::kGood) board.remove(kSection);
    board.set(kSection, kVersionName, int32_t{kVersion});
    board.set(kSection, kOrder, String(book.order.c_str()));
    board.set(kSection, kGiven, int32_t{book.given});
    std::string looked_at;
    for (size_t i = 0; i < kGifts; ++i) {
        board.set(kSection, names()[i], int32_t{book.held[i]});
        if (book.looked_at[i]) looked_at += kKinds[i].letter;
    }
    board.set(kSection, kLookedAt, String(looked_at.c_str()));
    board.set(kSection, kFinished, book.finished);
}

bool give_gifts(Blackboard& board, float seconds, const GiftRules& rules, GiftRandom& random) {
    if (board.is_locked()) return false;                 // a later step finds it open
    const int due = gift_bags_due(seconds);
    GiftBook book = read_gifts(board, due);
    if (book.state == GiftBook::State::kLater) return false;
    if (book.state == GiftBook::State::kNone && !due) return false;
    if (book.state == GiftBook::State::kGood && !book.finished && book.given >= due) return false;
    const auto is_there = [&](Gift gift) { return book.of(gift) || rules.has(gift); };
    size_t missing_up_to = 0;                            // bags that are over, and may have been lost
    if (book.order.empty()) {
        book.order = gift_order(random);
        if (book.state == GiftBook::State::kDamaged) missing_up_to = book.order.size();
    } else if (book.state == GiftBook::State::kDamaged) {
        missing_up_to = size_t(book.given);
    }
    if (book.finished) missing_up_to = book.order.size(), book.finished = false;
    for (size_t at = 0; at < std::min(missing_up_to, book.order.size()); ++at)
        if (const auto gift = Gift(number_of(book.order[at])); gift_kind(gift).is_permanent() && !is_there(gift)) give(book, gift);
    for (; book.given < due; ++book.given) {
        const Gift gift = gift_in(book.order, book.given);
        const bool is_wanted = gift_kind(gift).is_permanent() ? !is_there(gift) : rules.is_of_use(gift);
        give(book, is_wanted ? gift : in_place_of_others(book.given));
    }
    write_gifts(board, book);
    return true;
}

void finish_gifts(Blackboard& board, float seconds, GiftRandom& random) {
    GiftBook book = read_gifts(board, gift_bags_due(seconds));
    if (board.is_locked() || book.state == GiftBook::State::kLater) return;
    if (book.state == GiftBook::State::kNone) book.order = gift_order(random);
    book.finished = true;
    write_gifts(board, book);
}

}  // namespace msr

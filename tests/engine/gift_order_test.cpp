// Ours alone: the order of the gift bags, what is due by when, and the section of a save that keeps them: with a time that goes back, written and read, damaged in each of its values, of a later version, and beside the sections of the game.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <set>
#include <string>

#include "crt/random.h"
#include "game/data/file_reader.h"
#include "upgrades/gift_order.h"

using namespace msr;
using namespace msr::game;
using Bytes = std::vector<uint8_t>;

namespace {

int failed = 0, checks = 0;
void check(bool good, const std::string& what) {
    ++checks;
    if (!good && ++failed < 30) std::printf("FAIL: %s\n", what.c_str());
}

const uint32_t kSection = StringId("GIFT_BAGS").hash();
constexpr float kBag = 1800;
constexpr Gift kPermanent[] = {Gift::kEnergyTank, Gift::kAeionTank, Gift::kMissileTank, Gift::kFusionMode, Gift::kMetroid2Art, Gift::kConceptArt, Gift::kMusic};

const GiftRules kAllOfUse{[](Gift) { return false; }, [](Gift) { return true; }};

Bytes written(Blackboard& board) {
    MemoryStream to;
    board.write(nullptr, to);
    return Bytes(to.data(), to.data() + to.place());
}
bool read(Blackboard& board, const Bytes& bytes) {
    data::FileReader from(bytes);
    return board.read(from);
}
int all_held(const GiftBook& book) {
    int all = 0;
    for (const int each : book.held) all += each;
    return all;
}
bool has_all_permanent(const GiftBook& book) {
    for (const Gift each : kPermanent)
        if (book.held[size_t(each)] != 1) return false;
    return true;
}
void play_section(Blackboard& board) {
    board.set(StringId("GAME").hash(), StringId("TotalPlayTime"), 12.5f);
    board.set(StringId("PLAYER").hash(), StringId("StartPoint"), String("ST_somewhere"));
}

void orders() {
    GiftRandom random(1);
    std::set<std::string> different;
    bool counted = true, placed = true;
    for (int i = 0; i < 2000; ++i) {
        const std::string order = gift_order(random);
        different.insert(order);
        counted &= int(order.size()) == gift_bags_in_order();
        for (size_t gift = 0; gift < kGifts; ++gift) {
            const GiftKind& kind = gift_kind(Gift(gift));
            counted &= std::count(order.begin(), order.end(), kind.letter) == kind.bags;
            const int at = int(order.find(kind.letter)) + 1;
            placed &= !kind.is_permanent() || (at >= kind.first && at <= kind.last);
        }
    }
    check(gift_bags_in_order() == 28, "28 bags");
    check(counted, "each order has every kind as often as it should");
    check(placed, "the permanent ones lie where they should: the tanks in the first ten, all in the first twenty");
    check(different.size() > 1990, "hardly any two are the same");
}

void due() {
    check(gift_bags_due(0) == 0 && gift_bags_due(1799.9f) == 0 && gift_bags_due(1800) == 1 && gift_bags_due(3599.9f) == 1 && gift_bags_due(14 * 3600.0f) == 28, "one every half hour");
    const float none[] = {-5000, -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()};
    for (const float each : none) check(gift_bags_due(each) == 0, "a time that can't be brings none");
    check(gift_bags_due(std::numeric_limits<float>::infinity()) == gift_bags_due(1e30f), "and there is a bound");
}

void a_game() {
    GiftRandom random(2);
    Blackboard board;
    play_section(board);
    const Bytes before = written(board);
    check(!give_gifts(board, 1799, kAllOfUse, random) && read_gifts(board, 0).state == GiftBook::State::kNone && written(board) == before, "nothing is written before the first one, and looking changes nothing");
    std::string order;
    for (int i = 1; i <= 60; ++i) {
        check(give_gifts(board, kBag * float(i), kAllOfUse, random), "a bag comes");
        check(!give_gifts(board, kBag * float(i) + 1700, kAllOfUse, random), "and no other one before its time");
        const GiftBook book = read_gifts(board, i);
        if (i == 1) order = book.order;
        check(book.state == GiftBook::State::kGood && book.given == i && all_held(book) == i && book.order == order, "it is counted, and the order stays");
        if (i == 10) check(book.held[size_t(Gift::kEnergyTank)] && book.held[size_t(Gift::kAeionTank)] && book.held[size_t(Gift::kMissileTank)], "the tanks are there by the tenth");
        if (i >= 20) check(has_all_permanent(book), "everything permanent by the twentieth, and once");
    }
    // Back, as after a death: the board of then, with its time.
    Blackboard now, kept;
    give_gifts(now, 5 * kBag, kAllOfUse, random);
    kept.copy_from(&now);
    give_gifts(now, 6 * kBag, kAllOfUse, random);
    const GiftBook sixth = read_gifts(now, 6);
    now.copy_from(&kept);
    check(!give_gifts(now, 5 * kBag + 3, kAllOfUse, random) && read_gifts(now, 5).given == 5, "after a death it is as it was at the checkpoint");
    give_gifts(now, 6 * kBag, kAllOfUse, random);
    check(read_gifts(now, 6).held == sixth.held, "and the same bag comes again");
    check(!give_gifts(now, 6 * kBag - 0.5f, kAllOfUse, random) && read_gifts(now, 5).state == GiftBook::State::kGood, "a time that was kept a moment too early costs and brings nothing");
    // An old save, all at once.
    Blackboard old;
    give_gifts(old, 10 * 3600, kAllOfUse, random);
    check(read_gifts(old, 20).given == 20 && all_held(read_gifts(old, 20)) == 20 && has_all_permanent(read_gifts(old, 20)), "an old save has at once what its time is worth");
}

void replaced() {
    GiftRandom random(3);
    Blackboard board;
    const GiftRules poor{[](Gift gift) { return gift == Gift::kMusic || gift == Gift::kEnergyTank; }, [](Gift gift) { return gift != Gift::kSuperMissiles && gift != Gift::kPowerBombs && gift != Gift::kAeion; }};
    give_gifts(board, 28 * kBag, poor, random);
    const GiftBook book = read_gifts(board, 28);
    check(all_held(book) == 28 && !book.held[size_t(Gift::kMusic)] && !book.held[size_t(Gift::kEnergyTank)] && !book.held[size_t(Gift::kSuperMissiles)] && !book.held[size_t(Gift::kPowerBombs)] && !book.held[size_t(Gift::kAeion)],
          "what is there already or of no use isn't given");
    check(book.held[size_t(Gift::kEnergy)] + book.held[size_t(Gift::kMissiles)] == 14 + 7, "energy and missiles are in its place");
}

void finished() {
    GiftRandom random(4);
    Blackboard board;
    give_gifts(board, 2 * kBag, kAllOfUse, random);
    finish_gifts(board, 2 * kBag, random);
    give_gifts(board, 2 * kBag + 10, kAllOfUse, random);
    const GiftBook book = read_gifts(board, 2);
    check(book.given == 2 && has_all_permanent(book) && !book.finished, "the ending brings what is missing");
    check(!give_gifts(board, 2 * kBag + 20, kAllOfUse, random), "once");
    give_gifts(board, 28 * kBag, kAllOfUse, random);
    check(has_all_permanent(read_gifts(board, 28)), "and nothing permanent comes twice after it");
    Blackboard early;
    finish_gifts(early, 100, random);
    give_gifts(early, 100, kAllOfUse, random);
    check(has_all_permanent(read_gifts(early, 0)) && all_held(read_gifts(early, 0)) == 7, "also where no bag was won before");
}

void in_a_file() {
    GiftRandom random(5);
    Blackboard board, second;
    play_section(board);
    give_gifts(board, 9 * kBag, kAllOfUse, random);
    GiftBook book = read_gifts(board, 9);
    book.looked_at[size_t(Gift::kEnergy)] = book.looked_at[size_t(Gift::kMusic)] = true;
    write_gifts(board, book);
    const Bytes bytes = written(board);
    check(read(second, bytes), "the file is read");
    const GiftBook again = read_gifts(second, 9);
    check(again.state == GiftBook::State::kGood && again.order == book.order && again.given == 9 && again.held == book.held && again.looked_at == book.looked_at, "and says the same");
    check(written(second) == bytes, "one that doesn't look at them writes them back as they were");
}

// Each value with every other kind, with numbers and texts that can't be, or gone. The rest of the save stays, and no permanent one is lost.
void damaged() {
    GiftRandom random(6);
    const std::vector<std::string> values = [] {
        std::vector<std::string> all{"Version", "Order", "Given", "LookedAt", "Finished"};
        for (size_t i = 0; i < kGifts; ++i) all.push_back(gift_kind(Gift(i)).name);
        return all;
    }();
    int cases = 0;
    for (const std::string& name : values)
        for (int how = 0; how < 12; ++how) {
            Blackboard board, spoiled;
            play_section(board);
            give_gifts(board, 20 * kBag, kAllOfUse, random);
            const GiftBook before = read_gifts(board, 20);
            const StringId id(name.c_str());
            spoiled.copy_from(&board);
            spoiled.remove(kSection);
            for (const std::string& each : values) {
                const StringId its(each.c_str());
                int32_t number = 0;
                String text("");
                bool on = false;
                if (each == name) continue;
                if (board.get(kSection, its, &number)) spoiled.set(kSection, its, number);
                else if (board.get(kSection, its, &text)) spoiled.set(kSection, its, text);
                else if (board.get(kSection, its, &on)) spoiled.set(kSection, its, on);
            }
            switch (how) {
                case 0: break;                            // it isn't there
                case 1: spoiled.set(kSection, id, true); break;
                case 2: spoiled.set(kSection, id, 3.5f); break;
                case 3: spoiled.set(kSection, id, Vector3{1, 2, 3}); break;
                case 4: spoiled.set(kSection, id, Bytes{1, 2, 3}); break;
                case 5: spoiled.set_bits(kSection, id, 7); break;
                case 6: spoiled.set(kSection, id, int32_t{-1}); break;
                case 7: spoiled.set(kSection, id, int32_t{-2147483647}); break;
                case 8: spoiled.set(kSection, id, String("")); break;
                case 9: spoiled.set(kSection, id, String("no order at all")); break;
                case 10: spoiled.set(kSection, id, String(std::string(3000, 'e').c_str())); break;
                case 11: spoiled.set(kSection, id, name == "Version" ? int32_t{0} : int32_t{2147483647}); break;
            }
            const std::string what = name + ", way " + std::to_string(how);
            const Bytes as_file = written(spoiled);
            Blackboard loaded;
            check(read(loaded, as_file), what + ": the save is read");
            give_gifts(loaded, 20 * kBag, kAllOfUse, random);
            give_gifts(loaded, 21 * kBag, kAllOfUse, random);
            const GiftBook after = read_gifts(loaded, 21);
            check(after.state == GiftBook::State::kGood && after.given == 21, what + ": it is whole again");
            for (const Gift each : kPermanent) check(after.held[size_t(each)] == 1, what + ": " + gift_kind(each).name + " is there once");
            float seconds = 0;
            String place("");
            check(loaded.get(StringId("GAME").hash(), StringId("TotalPlayTime"), &seconds) && seconds == 12.5f && loaded.get(StringId("PLAYER").hash(), StringId("StartPoint"), &place) && place == "ST_somewhere", what + ": the game's own is as it was");
            ++cases;
        }
    std::printf("%d damaged sections\n", cases);
}

void later() {
    GiftRandom random(7);
    Blackboard board;
    play_section(board);
    board.set(kSection, StringId("Version"), int32_t{2});
    board.set(kSection, StringId("Order"), String("something new"));
    board.set(kSection, StringId("Given"), 0.5f);
    const Bytes before = written(board);
    check(!give_gifts(board, 40 * kBag, kAllOfUse, random), "nothing comes with a section of a later version");
    finish_gifts(board, 40 * kBag, random);
    check(read_gifts(board, 40).state == GiftBook::State::kLater && written(board) == before, "which stays as it is, byte for byte");
}

void locked() {
    GiftRandom random(8);
    Blackboard board;
    give_gifts(board, 3 * kBag, kAllOfUse, random);
    board.lock(true);
    check(!give_gifts(board, 4 * kBag, kAllOfUse, random) && read_gifts(board, 4).given == 3, "while the board takes nothing no bag comes");
    board.lock(false);
    check(give_gifts(board, 4 * kBag, kAllOfUse, random) && read_gifts(board, 4).given == 4, "it comes afterwards");
}

}  // namespace

int main() {
    crt::seed_random(77);
    const int32_t first = crt::random(), second = crt::random();
    crt::seed_random(77);
    check(crt::random() == first, "the game's numbers");
    orders(), due(), a_game(), replaced(), finished(), in_a_file(), damaged(), later(), locked();
    check(crt::random() == second, "the bags take none of the game's own random numbers");
    std::printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}

// The balance file's loader on made-up files, whole and damaged. What each check expects of the original is in
// docs/reflection.md, "Tunables"; the player's own file is shipped_values.py's.
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "game/file/pack_manager.h"
#include "game/tunables/balance_file.h"
#include "game/tunables/enemy_shield.h"
#include "game/tunables/metroid_tunables.h"
#include "game/tunables/weapon_tunables.h"
#include "game/tunables/world_tunables.h"

using namespace msr;
using namespace msr::game;

namespace {

int failed = 0, checks = 0;
#define CHECK(x) (++checks, (x) ? void() : void((++failed, std::printf("FAIL line %d: %s\n", __LINE__, #x))))

const char* const kFile = "system/tunables/tunables.bmtun";

struct Loose : file::Storage {
    std::map<std::string, std::string> files;
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        const auto it = files.find(path);
        if (it == files.end()) return file::Status::NotFound;
        out->assign(it->second.begin(), it->second.end());
        return file::Status::Ok;
    }
    file::Status size(const std::string& path, uint64_t* out) override {
        const auto it = files.find(path);
        if (it == files.end()) return file::Status::NotFound;
        *out = it->second.size();
        return file::Status::Ok;
    }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::Failed; }
};

template <class T> std::string raw(T value) { return std::string(reinterpret_cast<const char*>(&value), sizeof value); }
std::string text(const std::string& s) { return s + '\0'; }
std::string head(int32_t classes) { return "MTUN????" + raw(classes); }
std::string tunable(const std::string& path, int32_t values) { return text(path) + raw(values); }
template <class T> std::string value(const std::string& field, char letter, T what) { return text(field) + letter + raw(what); }
std::string value(const std::string& field, const std::string& what) { return text(field) + 's' + text(what); }

bool load(const std::string* data) {
    Loose rom, save;
    if (data) rom.files[kFile] = *data;
    const auto files = file::start_files(&rom, &save);
    return load_tunables(files->devices);
}
bool load(const std::string& data) { return load(&data); }

bool same(const Vector3& a, const Vector3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
bool same(const Value& a, const Value& b) {
    return a.index() == b.index() && std::visit([&b]<class T>(const T& in_a) {
        const T& in_b = std::get<T>(b);
        if constexpr (std::is_same_v<T, const char*>) return std::strcmp(in_a, in_b) == 0;
        else if constexpr (std::is_same_v<T, Vector3>) return same(in_a, in_b);
        else return in_a == in_b;
    }, a);
}

bool all_defaults() {
    for (const Tunable& t : tunables()) {
        if (!t.object->ready || t.object->loaded) return false;
        for (const Field& f : *t.object->get_class()->fields)
            if (!same(f.get(*t.object), f.initial)) return false;
    }
    return true;
}

}  // namespace

int main() {
    build_classes();
    auto& queen = CTunableCharClassQueenAIComponent::s_tunable;
    auto& aim = CTunableAim::s_tunable;
    auto& shield = CTunableEnemyShield::s_tunable;
    auto& bomb = CTunableBomb::s_tunable;
    auto& reverb = Reverb::s_tunable;

    CHECK(!queen.ready);
    CHECK(!load(nullptr));   // no file
    CHECK(all_defaults());

    const std::string queen_values = value("fBombFactor", 'f', 2.5f) + value("iFinalStaggerMaxNumGiantBite", 'i', int32_t(-7)) +
                                     value("bLifeFeedbackByStages", 'b', uint8_t(1));
    const std::string good = head(5) + tunable("Queen|CTunableCharClassQueenAIComponent", 3) + queen_values +
                             tunable("CTunableAim", 1) + value("vLaserLockedColor0", 'v', Vector3{0.25f, 0.5f, 0.75f}) +
                             tunable("CTunableEnemyShield", 1) + value("sFunction", "a curve") +
                             tunable("CTunableBomb", 1) + value("sDamageSource", "BOMB|HEAT") +
                             tunable("Sound|Reverb", 1) + value("uFilterSizeComb0", 'i', int32_t(20));
    CHECK(load(good));
    CHECK(queen.power_bomb == 7.0f && queen.bomb == 2.5f && queen.final_stagger_max_bites == -7 && queen.life_feedback_by_stages);
    CHECK(queen.loaded == 3);
    CHECK(same(aim.locked_color_0, Vector3{0.25f, 0.5f, 0.75f}) && aim.loaded == 1);
    CHECK(std::strcmp(shield.heat_curve.c_str(), "a curve") == 0);
    CHECK((bomb.source.kinds & (kBomb | kHeat | kMissile)) == (kBomb | kHeat));
    CHECK(reverb.comb_0_size == 3200);

    // Loaded again, with nothing for them: the defaults and the counts are back, but no kind of damage is taken away.
    CHECK(load(head(0)));
    CHECK(all_defaults());
    CHECK((bomb.source.kinds & (kBomb | kHeat)) == (kBomb | kHeat));

    // What matches nothing is passed over, and the rest still counts.
    const auto queen_file = [](const std::string& path, const std::string& first) {
        return head(1) + tunable(path, 2) + first + value("fBombFactor", 'f', 2.5f);
    };
    const char* const kQueen = "Queen|CTunableCharClassQueenAIComponent";
    for (const std::string& first : {value("fNoSuchField", 'f', 9.0f), value("m_fBombFactor", 'f', 9.0f),
                                     value("fbombfactor", 'f', 9.0f), value("fPowerBombFactor", 'i', int32_t(9)),
                                     value("", 'f', 9.0f), value("sNothing", "text")}) {
        CHECK(load(queen_file(kQueen, first)));
        CHECK(queen.bomb == 2.5f && queen.power_bomb == 7.0f && queen.loaded == 1);
    }
    for (const char* path : {"CTunableCharClassQueenAIComponent", "queen|CTunableCharClassQueenAIComponent", ""}) {
        CHECK(load(queen_file(path, value("fPowerBombFactor", 'f', 9.0f))));
        CHECK(all_defaults());
    }
    CHECK(load(queen_file(kQueen, value("fBombFactor", 'f', 9.0f))));   // given twice: the last stays, both count
    CHECK(queen.bomb == 2.5f && queen.loaded == 2);
    CHECK(load(head(-1)) && all_defaults());
    CHECK(load(head(1) + tunable(kQueen, -1)) && all_defaults());

    // Damaged: nothing of it is taken.
    for (size_t size = 0; size < good.size(); ++size) {
        const bool refused = !load(good.substr(0, size));
        if (!refused || !all_defaults()) {
            std::printf("FAIL: cut to %zu of %zu bytes\n", size, good.size());
            ++failed;
        }
        ++checks;
    }
    for (const char letter : {'x', '\0', 'F'}) {
        CHECK(!load(head(1) + tunable(kQueen, 2) + value("fPowerBombFactor", 'f', 9.0f) + value("fBombFactor", letter, 2.5f)));
        CHECK(all_defaults());
    }
    CHECK(!load(head(0x7FFFFFFF) + good.substr(12)));
    CHECK(all_defaults());
    CHECK(load(queen_file(kQueen, value(std::string(255, 'a'), 'f', 9.0f))));
    CHECK(!load(queen_file(kQueen, value(std::string(256, 'a'), 'f', 9.0f))));
    CHECK(all_defaults());

    std::printf("%d checks, %d failed\n", checks, failed);
    return failed != 0;
}

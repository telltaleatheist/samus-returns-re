#include "game/resource/particle_file.h"

#include <algorithm>

#include "game/resource/file_reader.h"

namespace msr::resource {

uint32_t numbers_of(ParticleValue value) {
    switch (value) {
        case ParticleValue::Life:
        case ParticleValue::Alpha:
        case ParticleValue::Turn: return 1;
        case ParticleValue::Shift:
        case ParticleValue::Scale: return 2;
        default: return 3;
    }
}

namespace {

constexpr int kDeepest = 8;   // rules in rules. FIX (A): the original has no end to them; the game's files have 3

// Those of one number and of two are fewer than those of three (0x00577DA0, 0x005775F4, 0x0057792C).
bool is_known(RuleWay way, uint32_t numbers) {
    switch (way) {
        case RuleWay::Constant:
        case RuleWay::Random:
        case RuleWay::Plus:
        case RuleWay::Times:
        case RuleWay::Curve:
        case RuleWay::Straight:
        case RuleWay::Every: return true;
        case RuleWay::Pictures: return numbers == 2;
        case RuleWay::Outward:
        case RuleWay::Turning:
        case RuleWay::Facing:
        case RuleWay::Move:
        case RuleWay::Placed: return numbers == 3;
    }
    return false;
}

// FIX (A): the original makes nothing of a rule that it doesn't know, and then calls it. This refuses the file.
ParticleRule read_rule(FileReader& file, uint32_t at, int depth = 0) {
    ParticleRule rule{ParticleValue(file.word(at)), RuleWay(file.word(at + 4)), {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}};
    const uint32_t each = numbers_of(rule.value), data = at + 8;
    if (rule.value > ParticleValue::Scale || !is_known(rule.way, each) || depth == kDeepest) {
        file.spoil();
        return rule;
    }
    const auto numbers = [&](uint32_t count) {
        for (uint32_t i = 0; i < count; ++i) rule.numbers.push_back(file.get<float>(data + 4 * i));
        return data + 4 * count;
    };
    const auto inside = [&](uint32_t place) {
        rule.inner = std::make_unique<ParticleRule>(read_rule(file, place, depth + 1));
        if (numbers_of(rule.inner->value) != each) file.spoil();   // the original goes by the outer one
    };
    const auto keys = [&] {
        rule.clock = RuleClock(file.word(data));
        rule.length = file.get<float>(data + 4);
        if (rule.clock == RuleClock::Every) {
            const uint32_t every = file.word(data + 8);
            if (every == 0) file.spoil();
            rule.every = file.get<float>(every);
            rule.apart = file.get<uint8_t>(every + 4);
        } else if (rule.clock > RuleClock::Every) {
            file.spoil();
        }
    };
    switch (rule.way) {
        case RuleWay::Constant: numbers(each); break;
        case RuleWay::Random: rule.flag = file.get<uint8_t>(numbers(2 * each)); break;
        case RuleWay::Plus:
        case RuleWay::Times: inside(data); break;
        case RuleWay::Curve:
            keys();
            file.each(file.word(data + 0xC), [&](uint32_t curve) {
                const uint32_t count = file.word(curve);
                ParticleRule::Curve& made = rule.curves.emplace_back(ParticleRule::Curve{file.get<float>(curve + 4), {}});
                const uint8_t* const from = file.data(curve + 8, uint64_t{count} * sizeof(ParticleRule::Key));
                if (!from || count == 0) return;
                made.keys.resize(count);
                std::memcpy(made.keys.data(), from, count * sizeof(ParticleRule::Key));
            });
            if (rule.curves.size() < each) file.spoil();
            break;
        case RuleWay::Straight: numbers(2 + 3 * each); break;
        case RuleWay::Pictures: {
            keys();
            rule.columns = file.word(data + 0xC);
            rule.rows = file.word(data + 0x10);
            const float count = rule.length + 0.5f;
            if (!(count > -1.0f && count < 65536.0f)) file.spoil();
            const uint32_t pictures = file.good() ? uint32_t(int32_t(count)) : 0;   // two of the game's files have a rule with none
            for (uint32_t i = 0; i < pictures && file.good(); ++i) rule.pictures.push_back(file.word(data + 0x14 + 4 * i));
            break;
        }
        case RuleWay::Outward: rule.flag = file.get<uint8_t>(numbers(1)); break;
        case RuleWay::Turning: numbers(4); break;
        case RuleWay::Facing:
            rule.other = file.word(data);
            if (rule.other == 0 || (rule.other > uint32_t(ParticleValue::Color) && rule.other != uint32_t(ParticleValue::Start))) file.spoil();
            break;
        case RuleWay::Move:
        case RuleWay::Placed: break;
        case RuleWay::Every:
            numbers(1);
            inside(data + 4);
            break;
    }
    return rule;
}

ParticleSet read_set(FileReader& file, uint32_t at) {
    ParticleSet set{file.get<uint8_t>(at) != 0, file.word(at + 4), file.word(at + 8), file.get<Vector2>(at + 0xC), file.get<float>(at + 0x14),
                    file.get<Vector3>(at + 0x18), file.get<Vector3>(at + 0x24), file.get<Vector3>(at + 0x30), file.get<Vector3>(at + 0x3C), file.get<Vector3>(at + 0x48),
                    file.get<Vector3>(at + 0x54), file.get<float>(at + 0x60), file.get<Vector2>(at + 0x64), file.get<float>(at + 0x6C), file.get<Vector2>(at + 0x70), {}, {}};
    file.each(file.word(at + 0x78), [&](uint32_t rule) { set.birth.push_back(read_rule(file, rule)); });
    file.each(file.word(at + 0x7C), [&](uint32_t rule) { set.steps.push_back(read_rule(file, rule)); });
    return set;
}

}  // namespace

ParticleFile::ParticleFile(file::Bytes bytes) {
    FileReader file(bytes);
    FileThings<ParticleSet> sets{file, sets_};
    FileThings<ModelMaterial> materials{file, materials_};
    period_ = file.get<float>(0x08);
    sets.read(file.word(0x10), [&](uint32_t at) { return read_set(file, at); });
    materials.read(file.word(0x14), [&](uint32_t at) { return read_material(file, at); });
    file.each(file.word(0x18), [&](uint32_t at) {
        drawn_.push_back({file.word(at), file.word(at + 4), materials.at(file.word(at + 8))});
        if (drawn_.back().set >= sets_.size() || !drawn_.back().material) file.spoil();
    });
    file.each(file.word(0x1C), [&](uint32_t at) {
        emitters_.push_back({file.get<float>(at), file.get<float>(at + 4), file.get<float>(at + 8), file.get<float>(at + 0xC), file.get<float>(at + 0x10), file.get<float>(at + 0x14),
                             file.word(at + 0x18), file.get<float>(at + 0x1C), file.get<Vector3>(at + 0x20), file.get<Vector3>(at + 0x2C), file.get<Vector3>(at + 0x38),
                             sets.at(file.word(at + 0x44))});
        if (!emitters_.back().set) file.spoil();
    });
    file.each(file.word(0x24), [&](uint32_t at) {
        const char* const name = file.text(file.word(at));
        parameters_.push_back({name, file.get<float>(at + 4), std::string_view(name) == "Preload" ? file.get<float>(at + 8) : 0.0f});
    });
    whole_ = file.good();
    if (whole_) return;
    period_ = 0;
    sets_.clear();
    materials_.clear();
    drawn_.clear();
    emitters_.clear();
    parameters_.clear();
}

Particles::Particles(GraphicsResource* resource) : file_(resource->bytes()) {
    for (const ModelMaterial& material : file_.materials()) textures_.push_back(hold_material(*resource, material));
}

Particles::~Particles() {
    for (const ModelMaterial& material : file_.materials()) drop_material(material);
}

}  // namespace msr::resource

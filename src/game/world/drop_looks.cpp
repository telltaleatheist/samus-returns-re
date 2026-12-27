// What is seen of the drops: each kind's pictures, and the four ways they move. docs/drops.md, "What is seen of it".
#include <algorithm>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/graphics/picture_pool.h"
#include "game/world/flying_drops.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kViolet[3] = {0.7f, 0.3f, 1.0f}, kOrange[3] = {1.0f, 0.65f, 0.1f}, kWhite[3] = {1.0f, 1.0f, 1.0f};

struct Look {
    DropKind kind;
    const char* strip;                   // its name; it is one picture of the texture
    uint32_t column, row;
    int32_t across, up;                  // halves
    const char* movement;                // "": none
    bool lit;                            // of the group whose light is added
    const float (&color)[3];
    float alpha;
    int32_t frame;                       // of its movement, at first; below 0: by chance
    bool any_turn;
};

// In the order in which they take their random numbers.
constexpr Look kLooks[] = {
    {DropKind::kLife, "Life2", 1, 0, 35, 35, "SpinScl", true, kViolet, 1.0f, 0, false},
    {DropKind::kLife, "Life1", 0, 0, 25, 25, "Scl", true, kViolet, 1.0f, -1, false},
    {DropKind::kLife, "Life0", 3, 0, 25, 25, "Scl", false, kViolet, 0.7f, -1, false},
    {DropKind::kBigLife, "LifeBig0", 3, 0, 40, 40, "Scl", false, kViolet, 0.7f, 0, false},
    {DropKind::kBigLife, "LifeBig1", 0, 1, 40, 40, "Scl", true, kViolet, 1.0f, -1, false},
    {DropKind::kBigLife, "LifeBig2", 2, 1, 30, 30, "Scl", true, kViolet, 0.3333f, 2, true},
    {DropKind::kBigLife, "LifeBig3", 0, 2, 30, -30, "SpinScl", true, kViolet, 1.0f, 25, false},
    {DropKind::kMissile, "Missile1", 3, 0, 25, 40, "Scl", false, kWhite, 0.5f, 0, false},
    {DropKind::kMissile, "Missile0", 1, 0, 40, 40, "", false, kWhite, 1.0f, -1, false},
    {DropKind::kSuperMissile, "SuperMissile1", 3, 0, 30, 60, "Scl", false, kWhite, 0.5f, 0, false},
    {DropKind::kSuperMissile, "SuperMissile0", 0, 0, 40, 40, "", false, kWhite, 1.0f, -1, false},
    {DropKind::kPowerBomb, "Powerbomb1", 3, 0, 45, 35, "Scl", false, kWhite, 0.5f, 0, false},
    {DropKind::kPowerBomb, "PowerBomb0", 2, 0, 40, 40, "", false, kWhite, 1.0f, -1, false},
    {DropKind::kAeion, "SpecialEnergy2", 1, 0, 35, 35, "SpinScl", true, kOrange, 1.0f, 0, false},
    {DropKind::kAeion, "SpecialEnergy1", 0, 0, 25, 25, "Scl", true, kOrange, 1.0f, -1, false},
    {DropKind::kAeion, "SpecialEnergy0", 3, 0, 25, 25, "Scl", false, kOrange, 0.7f, 2, true},
    {DropKind::kBigAeion, "SpecialEnergyBig0", 3, 0, 40, 40, "Scl", false, kOrange, 0.7f, 0, false},
    {DropKind::kBigAeion, "SpecialEnergyBig1", 0, 1, 40, 40, "Scl", true, kOrange, 1.0f, -1, false},
    {DropKind::kBigAeion, "SpecialEnergyBig4", 2, 1, 30, 30, "Scl", true, kOrange, 0.3333f, 2, true},
    {DropKind::kBigAeion, "SpecialEnergyBig6", 0, 2, 30, -30, "SpinScl", true, kOrange, 1.0f, 25, false},
};

const StringId& bank_of(DropKind kind) {
    static const StringId banks[] = {StringId(""),          StringId("LIFE"),          StringId("LIFEBIG"),         StringId("MISSILE"), StringId("SUPERMISSILE"),
                                     StringId("POWERBOMB"), StringId("SPECIALENERGY"), StringId("SPECIALENERGYBIG"), StringId("ADN")};
    return banks[size_t(kind)];
}

const StringId& relax() {
    static const StringId name("relax");   // each movement's, in a bank of its own
    return name;
}

// One of the two groups. FIX (A): one random number less for each picture, see docs/fixes.md. @ 0x001374B4
int32_t make_group(const char* texture, uint32_t count, uint32_t columns, uint32_t rows, bool adds) {
    PictureGroupSettings its;
    its.m_count = count, its.m_columns = columns, its.m_rows = rows;
    std::ranges::fill(its.m_any_color, 1.0f);
    its.m_adds = adds;
    its.m_turned = true;
    its.m_on = false;
    return picture_pool().add(StringId(texture), its);
}

void add_strip(const Look& look) {       // @ 0x001375C8
    PictureStrip its;
    its.m_name = StringId(look.strip);
    its.m_count = 1, its.m_column = look.column, its.m_row = look.row;
    its.m_loops = true;
    its.m_across = look.across, its.m_up = look.up;
    its.m_speed = 0.5f;
    picture_pool().add_strip(bank_of(look.kind), its);
}

template <typename Frame>
void add_movement(const char* bank, uint32_t frames, const Frame& frame) {
    PictureMovement its;
    its.m_name = relax();
    its.m_loops = true;
    its.m_places.resize(frames, {0, 0, 0});
    for (uint32_t i = 0; i < frames; ++i) frame(its, i, canonical(static_cast<float>(i) / static_cast<float>(frames)));
    picture_pool().add_movement(StringId(bank), its);
}

void add_movements() {
    add_movement("Spin", 20, [](PictureMovement& to, uint32_t i, float) {   // no drop uses it
        to.m_sizes.push_back(1.0f);
        to.m_turns.push_back(static_cast<uint8_t>(255 / 20 * i));
    });
    add_movement("Scl", 10, [](PictureMovement& to, uint32_t, float share) {
        to.m_sizes.push_back(canonical(1.0f + 0.1f * crt::f32_sin(canonical(share * 0x1.921fb6p+1f))));
        to.m_turns.push_back(0);
        to.m_alphas.push_back(1.0f);
    });
    add_movement("Sclfadein", 20, [](PictureMovement& to, uint32_t, float share) {   // nor this one
        to.m_sizes.push_back(1.0f + share);
        to.m_turns.push_back(0);
        to.m_alphas.push_back(1.0f - share);
    });
    add_movement("SpinScl", 50, [](PictureMovement& to, uint32_t i, float share) {
        to.m_sizes.push_back(0.75f + share);
        to.m_turns.push_back(static_cast<uint8_t>(crt::to_u32(255.0f / (50.0f * 2.0f) * static_cast<float>(i))));
        to.m_alphas.push_back(1.0f - share);
    });
}

uint32_t any_below(uint32_t count) { return (static_cast<uint32_t>(crt::random()) & 0x7FFF) % count; }

// The first of the group that isn't in use, or none. @ 0x003C812C
PooledPicture* take_picture(PictureGroup& group, const Look& look, const Vector3& at, uint8_t turn) {
    const auto free = std::ranges::find_if(group.m_pictures, [](const PooledPicture& each) { return !each.is_shown(); });
    if (free == group.m_pictures.end()) return nullptr;
    free->reset();
    free->m_place_is_own = true;
    free->set_place(at);
    free->set_turn(turn);
    const PictureStrip* const strip = picture_pool().strip(bank_of(look.kind), StringId(look.strip));
    if (strip && strip->m_count) free->start_strip(strip, any_below(strip->m_count));
    const PictureMovement* const movement = picture_pool().movement(StringId(look.movement), relax());
    if (movement) free->m_moves.start(-1.0f, movement, look.frame < 0 ? any_below(strip ? strip->m_count : 1) : static_cast<uint32_t>(look.frame), 0);
    free->m_shown = true;
    return &*free;
}

}  // namespace

void FlyingDrops::make_pictures() {
    m_plain_pictures = make_group("system/fx/textures/droppables00.bctex", 60, 4, 1, false);
    m_lit_pictures = make_group("system/fx/textures/droppables01.bctex", 300, 3, 3, true);
    if (const PictureGroup* const lit = picture_pool().group(m_lit_pictures)) lit->m_held->m_object.m_item->set_mix_color(1, {0.4f, 0.4f, 0.4f, 1.0f});
    for (const Look& each : kLooks) add_strip(each);
    add_movements();
}

// In 0x003C8EEC. FIX (A): when a group couldn't be made, the original has nothing fall; ours falls unseen.
void FlyingDrops::take_pictures(FlyingDrop& its, const Vector3& at) {
    PictureGroup* const plain = picture_pool().group(m_plain_pictures);
    PictureGroup* const lit = picture_pool().group(m_lit_pictures);
    if (!plain || !lit) return;
    lit->turn(true), plain->turn(true);
    for (const Look& look : kLooks) {
        if (look.kind != its.m_kind) continue;
        const uint8_t turn = look.any_turn ? static_cast<uint8_t>(any_below(0xFF)) : 0;
        PooledPicture* const picture = take_picture(look.lit ? *lit : *plain, look, at, turn);
        if (!picture) continue;
        picture->set_color({look.color[0], look.color[1], look.color[2], look.alpha});
        its.m_pictures.push_back(picture);   // 0x0059CD98, which has room for 15; none has more than four
    }
}

void FlyingDrop::use(bool on) {
    m_used = on;
    for (PooledPicture* const each : m_pictures) each->m_shown = on;
    if (!on) m_pictures.clear();
    show(on);
}

void FlyingDrop::show(bool on) {
    m_shown = on;
    for (PooledPicture* const each : m_pictures) each->m_steps = on;
}

void FlyingDrop::put_at(const Vector3& to) {
    m_at = to;
    for (PooledPicture* const each : m_pictures) each->set_place(to);
}

void FlyingDrop::set_size(float to) {
    m_size = to;
    for (PooledPicture* const each : m_pictures) each->m_size = to;
}

void FlyingDrop::set_opacity(float to) {
    m_opacity = to;
    for (PooledPicture* const each : m_pictures) each->set_alpha(to);
}

}  // namespace msr::game

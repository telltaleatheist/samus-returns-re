// An effect that is a material over other models, such as the one a dying creature dissolves in. docs/effects.md, "A material over other models".
#pragma once
#include <memory>
#include <vector>

#include "game/graphics/effect_in_pass.h"
#include "game/graphics/model_cover.h"

namespace msr::game {

struct CoverItem : DrawnItem {                         // @ 0x001D5B2C
    static constexpr uint32_t k3dsSize = 0x94;
    static constexpr uint16_t kPart = 0x2000;

    CoverItem() : DrawnItem{kEffectItem, kPart, reinterpret_cast<ItemHolder*>(this)} {}
    ~CoverItem() { stop(); }
    CoverItem(const CoverItem&) = delete;
    CoverItem& operator=(const CoverItem&) = delete;

    void show(resource::Resource* file);               // the first material of the file. @ 0x00588ABC
    void stop();                                       // in 0x00588D24
    void step(float seconds) { if (!m_cover.m_covered.empty()) m_model->step(seconds); }   // @ 0x00588DEC
    void restart();                                    // @ 0x00588DAC
    void add_part(const StringId& name);               // @ 0x00588C4C
    void lay_on(ModelObject& model, bool by_parts);    // by_parts: only on those of m_parts that it has, or on all of it without any. @ 0x00212C44

    // +0x08 not kept, 60 bytes: a sphere that nothing sets, and whether it is shown, which nothing asks
    std::unique_ptr<ModelObject> m_model;              // +0x44, the file's: only its material is drawn
    ModelCover m_cover;                                // +0x48
    std::vector<StringId> m_parts;                     // +0x78
};

// It has no place of its own. What it has in common with other effects is 4 bytes nearer to the start than theirs, from +0xDC on. Vtable 0x006E8668.
class CoverInPass : public EffectObject {
 public:
    static constexpr uint32_t k3dsSize = 0xFC;

    CoverInPass() { m_can_be_unseen = false; }         // @ 0x001B6EA4
    void stop() override { m_item.stop(); }            // @ 0x00588D24
    void step(float seconds) override;                 // @ 0x00580EFC
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3&) override {}
    void set_on(bool on) override;                     // off: it is taken off all its models. @ 0x00212BB4
    DrawnItem* item() override { return &m_item; }     // @ 0x005E0694
    void show_file(resource::Resource* file) override;   // @ 0x00580E84
    CoverInPass* cover() override { return this; }
    void restart() override { m_item.restart(); }      // @ 0x00588DA4

    CoverItem m_item;                                  // +0xD8, another object there
};

}  // namespace msr::game

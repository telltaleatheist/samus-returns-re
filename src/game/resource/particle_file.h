// An effect's file (MPSY): the sets of particles it draws, what gives birth to them, and the rules they live by. docs/effects.md.
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/file/devices.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"
#include "game/resource/model.h"

namespace msr::resource {

// What of a particle a rule works on.
enum class ParticleValue : uint32_t { Life, Place, Axis, Size, SecondSize, Speed, Color, Alpha, Shift, Turn, Scale, Start = 11 };
uint32_t numbers_of(ParticleValue value);   // 1 to 3

enum class RuleWay : uint32_t {
    Constant = 0,
    Random = 1,          // between two bounds
    Plus = 2,            // what the rule inside it gives is added to what was
    Times = 3,
    Curve = 4,
    Straight = 5,        // from one value to another, and at the end of its life to a third
    Pictures = 6,        // of a texture that holds several, one after the other
    Outward = 8,         // on from where it is born from
    Turning = 9,         // about an axis
    Facing = 10,         // the angles at which it looks where another of its values points
    Move = 11,           // by its speed
    Placed = 12,         // where the effect is, and turned as it is
    Every = 13,          // the rule inside it, once in so many seconds
};

enum class RuleClock : uint32_t {
    Own = 0,             // it stands still: a share of the particle's own, the same for all its life
    Life = 1,            // how much of its life is over
    Every = 2,           // round and round
};

struct ParticleRule {                    // as long as its way asks
    struct Key {                         // 0x10 bytes
        float at, in, out, value;
    };
    struct Curve {                       // of one number: 8 bytes and its keys
        float without;                   // +0x04, for one that has no keys
        std::vector<Key> keys;           // +0x08, their number at +0x00
    };

    ParticleValue value;                 // +0x00
    RuleWay way;                         // +0x04
    // +0x08. Constant: a value. Random: two. Straight: when it is there, when it goes on, three values. Turning: four numbers. Outward, Every: one.
    std::vector<float> numbers;
    uint8_t flag = 0;                    // after those. Random: all components get one random number. Outward: y counts for nothing
    uint32_t other = 0;                  // +0x08 of Facing: a ParticleValue
    std::unique_ptr<ParticleRule> inner; // +0x08 of Plus and Times, +0x0C of Every
    // Curve and Pictures.
    RuleClock clock = RuleClock::Own;    // +0x08
    float every = 0;                     // of the last clock, in seconds: at the place in +0x10
    uint8_t apart = 0;                   // after that: each particle begins elsewhere
    float length = 0;                    // +0x0C, of the curves, or how many pictures
    std::vector<Curve> curves;           // +0x14, a list, one of each number
    uint32_t columns = 0, rows = 0;      // +0x14, +0x18: Pictures
    std::vector<uint32_t> pictures;      // +0x1C
};

struct ParticleSet {                     // 0x80 bytes
    bool in_world;                       // +0x00: they stay where they were born when the effect moves on
    uint32_t most;                       // +0x04
    uint32_t kind;                       // +0x08, 0 to 2: how their corners are turned
    Vector2 pivot;                       // +0x0C
    float life;                          // +0x14
    Vector3 place, axis, size, second_size, speed, color;   // +0x18, +0x24, +0x30, +0x3C, +0x48, +0x54
    float alpha;                         // +0x60
    Vector2 shift;                       // +0x64, of the texture
    float turn;                          // +0x6C
    Vector2 scale;                       // +0x70, of the texture
    std::vector<ParticleRule> birth;     // +0x78
    std::vector<ParticleRule> steps;     // +0x7C
};

struct ParticleEmitter {                 // 0x48 bytes
    float life;                          // +0x00, below 0: for good
    float start;                         // +0x04
    float rate, rate_variance;           // +0x08, +0x0C
    float period, period_variance;       // +0x10, +0x14
    uint32_t shape;                      // +0x18
    float m1C;                           // +0x1C
    Vector3 place, angles, size;         // +0x20, +0x2C, +0x38
    const ParticleSet* set;              // +0x44
};

struct DrawnParticles {                  // 0x0C bytes
    uint32_t m00;                        // +0x00
    uint32_t set;                        // +0x04
    const ModelMaterial* material;       // +0x08
};

struct ParticleParameter {               // 0x08 bytes
    const char* name;                    // +0x00
    float value;                         // +0x04
    float second;                        // +0x08, only of Preload, else 0
};

class ParticleFile {
 public:
    explicit ParticleFile(file::Bytes bytes);   // 0x00550EEC, 0x00550E0C

    bool whole() const { return whole_; }       // or it has nothing in it
    float period() const { return period_; }
    const std::vector<ParticleSet>& sets() const { return sets_; }
    const std::vector<ModelMaterial>& materials() const { return materials_; }
    const std::vector<DrawnParticles>& drawn() const { return drawn_; }
    const std::vector<ParticleEmitter>& emitters() const { return emitters_; }
    const std::vector<ParticleParameter>& parameters() const { return parameters_; }

 private:
    bool whole_ = false;
    float period_ = 0;                          // the file's +0x08, in seconds
    std::vector<ParticleSet> sets_;             // +0x10
    std::vector<ModelMaterial> materials_;      // +0x14
    std::vector<DrawnParticles> drawn_;         // +0x18
    std::vector<ParticleEmitter> emitters_;     // +0x1C
    // +0x20 not kept: all the sets' rules in one list, by which the original finds their addresses
    std::vector<ParticleParameter> parameters_; // +0x24
};

// A loaded effect: its file, with the textures and shaders of its materials held. 0x20 bytes.
class Particles {
 public:
    explicit Particles(GraphicsResource* resource);   // 0x0055142C, 0x00551344
    ~Particles();                                     // 0x00551450
    Particles(const Particles&) = delete;
    Particles& operator=(const Particles&) = delete;

    const ParticleFile& file() const { return file_; }
    const std::vector<Model::Textures>& textures() const { return textures_; }   // by material

 private:
    ParticleFile file_;                               // +0x18
    // +0x1C not kept, 4 bytes: the resource
    std::vector<Model::Textures> textures_;
};

}  // namespace msr::resource

#include "game/resource/model_file.h"

#include <cstring>
#include <type_traits>

namespace msr::resource {
namespace {

// FIX (A): the original turns the file's offsets into addresses, and back when it is done, wherever they lead. This reads them
// in place and says when one leads outside.
class Reader {
 public:
    explicit Reader(file::Bytes bytes) : bytes_(bytes) {}
    bool good() const { return good_; }
    void spoil() { good_ = false; }

    const uint8_t* data(uint32_t at, uint64_t size) {
        if (at <= bytes_.size() && size <= bytes_.size() - at)
            return bytes_.data() + at;
        good_ = false;
        return nullptr;
    }
    template <class T> T get(uint32_t at) {
        static_assert(std::is_trivially_copyable_v<T>);
        T value{};
        if (const uint8_t* const from = data(at, sizeof value))
            std::memcpy(static_cast<void*>(&value), from, sizeof value);
        return value;
    }
    uint32_t word(uint32_t at) { return get<uint32_t>(at); }
    const char* text(uint32_t at) {
        if (at == 0)
            return "";
        if (at < bytes_.size() && std::memchr(bytes_.data() + at, 0, bytes_.size() - at))
            return reinterpret_cast<const char*>(bytes_.data() + at);
        good_ = false;
        return "";
    }
    // Calls `take` with the offset of each thing in a list.
    template <class Take> void each(uint32_t entry, Take take) {
        for (size_t left = bytes_.size() / 8; entry != 0 && good_; entry = word(entry + 4))
            if (left-- == 0)   // it goes in circles
                good_ = false;
            else
                take(word(entry));
    }

 private:
    file::Bytes bytes_;
    bool good_ = true;
};

// The things of one list, and where in the file each lies, for those that lead to them.
template <class T> struct Things {
    Reader& file;
    std::vector<T>& all;
    std::map<uint32_t, size_t> places = {};

    template <class Read> void read(uint32_t list, Read read_one) {
        file.each(list, [&](uint32_t at) {
            places[at] = all.size();
            all.push_back(read_one(at));
        });
    }
    // Good once all are read. Null for 0.
    const T* at(uint32_t offset) {
        if (offset == 0)
            return nullptr;
        const auto found = places.find(offset);
        if (found != places.end())
            return &all[found->second];
        file.spoil();
        return nullptr;
    }
};

ModelVertices read_vertices(Reader& file, uint32_t at) {
    ModelVertices v{file.word(at + 4), file.word(at + 8), file.word(at + 0xC), nullptr, {}};
    v.data = file.data(file.word(at + 0x10), v.bytes);
    const uint32_t attributes = file.word(at + 0x14);
    file.data(at + 0x18, uint64_t{attributes} * 0x10);
    for (uint32_t i = 0; i < attributes && file.good(); ++i) {
        const uint32_t from = at + 0x18 + 0x10 * i;
        const uint32_t use = file.word(from), offset = file.word(from + 4), numbers = file.word(from + 8);
        const uint64_t end = offset + uint64_t{v.count} * (numbers >> 16) * 4;   // floats: vertex_format.h makes them of any kind
        if (use >= game::kVertexUses || (!(v.flags & game::kInterleaved) && end > v.bytes))
            file.spoil();
        v.attributes.push_back({static_cast<game::VertexUse>(use), offset, numbers});
    }
    if (v.count == 0)   // the original divides by it
        file.spoil();
    return v;
}

ModelIndices read_indices(Reader& file, uint32_t at) {
    ModelIndices i{file.word(at + 4), file.word(at + 8), file.word(at + 0xC), nullptr};
    // One that copies them copies twice as much as there is (0x54F394).
    i.data = file.data(file.word(at + 0x10), uint64_t{i.count} * (i.flags & game::kOwnsData ? 4 : 2));
    return i;
}

ModelMaterial read_material(Reader& file, uint32_t at) {
    ModelMaterial m{};
    m.name = file.text(file.word(at));
    m.shader = file.text(file.word(at + 4));
    m.colors = file.get<MaterialColors>(at + 8);
    for (uint32_t i = 0; i < 3; ++i) {
        ModelTexture& texture = m.textures[i];
        texture.name = file.text(file.word(at + 0x94 + 8 * i));
        const uint32_t place = file.word(at + 0x98 + 8 * i);
        texture.there = place != 0;
        if (texture.there)
            texture.settings = file.get<TextureSettings>(place + 4);
    }
    m.state = file.get<MaterialState>(at + 0xAC);
    m.lookup = file.text(file.word(at + 0x100));
    m.m104 = file.word(at + 0x104);
    return m;
}

ModelCurve read_curve(Reader& file, uint32_t at) {
    if (at == 0)
        return {};
    ModelCurve c{file.word(at), file.word(at + 4), file.word(at + 8), file.word(at + 0xC), file.get<float>(at + 0x10), nullptr, true};
    if (const uint32_t keys = file.word(at + 0x14))
        c.keys = file.data(keys, uint64_t{c.count} * c.bytes_each);
    else if (c.count != 0)
        file.spoil();
    return c;
}

AnimationTrack read_track(Reader& file, uint32_t at, float without) {
    AnimationTrack track;
    track.value = without;
    if (at == 0)
        return track;
    track.count = file.get<uint16_t>(at);
    track.m02 = file.get<uint16_t>(at + 2);
    if (track.count == 0)
        track.value = file.get<float>(at + 8);
    for (uint32_t i = 0; i < track.count && file.good(); ++i)
        track.keys.push_back(file.get<AnimationTrack::Key>(at + 4 + 0x10 * i));
    return track;
}

}  // namespace

ModelFile::ModelFile(file::Bytes bytes) {
    Reader file(bytes);
    Things<ModelVertices> vertices{file, vertices_};
    Things<ModelIndices> indices{file, indices_};
    Things<ModelMesh> meshes{file, meshes_};
    Things<ModelMaterial> materials{file, materials_};
    Things<ModelMeshId> mesh_ids{file, mesh_ids_};
    Things<ModelTransform> transforms{file, transforms_};
    vertices.read(file.word(0x08), [&](uint32_t at) { return read_vertices(file, at); });
    indices.read(file.word(0x0C), [&](uint32_t at) { return read_indices(file, at); });
    meshes.read(file.word(0x10), [&](uint32_t at) {
        ModelMesh mesh{file.get<Matrix>(at), file.get<Vector3>(at + 0x40), vertices.at(file.word(at + 0x4C)), {}, file.get<Vector3>(at + 0x58)};
        file.each(file.word(at + 0x54), [&](uint32_t part) {
            const uint32_t count = file.word(part + 8);
            const uint8_t* const joints = file.data(file.word(part + 0xC), uint64_t{count} * 4);
            mesh.parts.push_back({indices.at(file.word(part)), file.word(part + 4), {}});
            if (joints && count) {
                mesh.parts.back().joints.resize(count);
                std::memcpy(mesh.parts.back().joints.data(), joints, size_t{count} * 4);
            }
        });
        return mesh;
    });
    materials.read(file.word(0x14), [&](uint32_t at) { return read_material(file, at); });
    mesh_ids.read(file.word(0x1C), [&](uint32_t at) { return ModelMeshId{file.text(file.word(at)), file.word(at + 4)}; });
    file.each(file.word(0x18), [&](uint32_t at) {
        nodes_.push_back({meshes.at(file.word(at)), materials.at(file.word(at + 4)), mesh_ids.at(file.word(at + 8)), file.word(at + 0xC), file.word(at + 0x10)});
    });
    transforms.read(file.word(0x20), [&](uint32_t at) {
        file.data(at, 0x64);
        return ModelTransform{file.get<Vector3>(at), file.get<Vector3>(at + 0xC), file.get<Vector3>(at + 0x18)};
    });
    if (const uint32_t skeleton = file.word(0x24))
        file.each(file.word(skeleton), [&](uint32_t at) {
            joints_.push_back({transforms.at(file.word(at)), file.text(file.word(at + 4)), file.text(file.word(at + 8)), file.word(at + 0xC)});
        });
    file.each(file.word(0x2C), [&](uint32_t at) {
        ModelMaterialAnimation a{materials.at(file.word(at)), file.text(file.word(at + 4)), file.word(at + 8), file.word(at + 0xC), file.get<float>(at + 0x10), file.get<int32_t>(at + 0x14), {file.word(at + 0x18) != 0, file.word(at + 0x1C) != 0, file.word(at + 0x20) != 0}, {}};
        const auto add = [&](uint32_t place, uint32_t count) {
            const uint32_t from = file.word(place);
            for (uint32_t i = 0; i < count; ++i)
                a.curves.push_back(read_curve(file, from ? file.word(from + 4 * i) : 0));
        };
        if (a.kind == 0) {
            add(at + 0x18, 2);
            add(at + 0x1C, 1);
            add(at + 0x20, 2);
        } else if (a.kind == 1) {
            add(at + 0x18, 4);
        }
        material_animations_.push_back(std::move(a));
    });
    whole_ = file.good();
    if (whole_)
        return;
    vertices_.clear();
    indices_.clear();
    meshes_.clear();
    materials_.clear();
    nodes_.clear();
    mesh_ids_.clear();
    transforms_.clear();
    joints_.clear();
    material_animations_.clear();
}

AnimationFile::AnimationFile(file::Bytes bytes) {
    Reader file(bytes);
    past_end_ = file.word(8);
    length_ = file.get<float>(0xC);
    const uint32_t count = file.word(0x10);
    file.data(0x14, uint64_t{count} * 0x28);
    for (uint32_t i = 0; i < count && file.good(); ++i) {
        const uint32_t at = 0x14 + 0x28 * i;
        AnimatedJoint joint{file.word(at), {}, {}, {}};
        for (uint32_t axis = 0; axis < 3; ++axis) {
            joint.place[axis] = read_track(file, file.word(at + 4 + 4 * axis), 0.0f);
            joint.angles[axis] = read_track(file, file.word(at + 0x10 + 4 * axis), 0.0f);
            joint.scale[axis] = read_track(file, file.word(at + 0x1C + 4 * axis), 1.0f);
        }
        joints_.push_back(std::move(joint));
    }
    whole_ = file.good();
    if (!whole_)
        joints_.clear();
}

CameraAnimationFile::CameraAnimationFile(file::Bytes bytes) {
    Reader file(bytes);
    const auto curves = [&](ModelCurve(&into)[3], uint32_t at) {
        for (uint32_t axis = 0; axis < 3; ++axis) into[axis] = read_curve(file, at ? file.word(at + 4 * axis) : 0);
    };
    file.each(file.word(8), [&](uint32_t at) {
        file.data(at, 0x64);
        MovedCamera camera{file.text(file.word(at)), file.word(at + 4), file.get<float>(at + 8), file.get<Vector3>(at + 0xC), file.get<Vector3>(at + 0x18),
                           file.get<Vector3>(at + 0x24), file.get<Vector3>(file.word(at + 0x30)), file.get<float>(at + 0x34), file.get<float>(at + 0x38),
                           file.get<float>(at + 0x3C), file.get<float>(at + 0x40), file.get<float>(at + 0x44), {}, {}, {}, {}, {}, {}, {}, {}, {}};
        if (file.word(at + 0x30) == 0) file.spoil();
        if (const uint32_t groups = file.word(at + 0x48)) {
            curves(camera.moves_place, file.word(groups));
            curves(camera.moves_angles, file.word(groups + 4));
            curves(camera.moves_scale, file.word(groups + 8));
        }
        curves(camera.moves_target, file.word(at + 0x4C));
        ModelCurve* const single[] = {&camera.moves_roll, &camera.moves_field, &camera.moves_m3C, &camera.moves_nearest, &camera.moves_farthest};
        for (uint32_t i = 0; i < 5; ++i) *single[i] = read_curve(file, file.word(at + 0x50 + 4 * i));
        cameras_.push_back(camera);
    });
    whole_ = file.good();
    if (!whole_)
        cameras_.clear();
}

LightFile::LightFile(file::Bytes bytes) {
    Reader file(bytes);
    file.each(file.word(8), [&](uint32_t at) {
        file.data(at, 0x9C);
        FileLight light{file.text(file.word(at)), file.get<uint8_t>(at + 4), file.get<float>(at + 8), file.get<float>(at + 0xC),
                        {file.get<float>(at + 0x10), file.get<float>(at + 0x14)}, file.get<float>(at + 0x18), file.get<Vector3>(at + 0x1C), {}, {}, {},
                        file.get<Vector3>(at + 0x68), file.word(at + 0x74), file.get<float>(at + 0x78), read_curve(file, file.word(at + 0x7C)),
                        read_curve(file, file.word(at + 0x80)), {}, {}, {}, {}, {}, {}};
        for (uint32_t i = 0; i < 4; ++i) {
            light.ambient[i] = file.get<float>(at + 0x28 + 4 * i);
            light.diffuse[i] = file.get<float>(at + 0x38 + 4 * i);
            for (uint32_t which = 0; which < 2; ++which) light.highlights[which][i] = file.get<float>(at + 0x48 + 0x10 * which + 4 * i);
        }
        const struct {
            ModelCurve* into;
            uint32_t count;
        } places[] = {{light.moves_place, 3}, {light.moves_ambient, 4}, {light.moves_diffuse, 4}, {light.moves_highlights[0], 4}, {light.moves_highlights[1], 4}, {light.moves_direction, 3}};
        for (uint32_t i = 0; i < 6; ++i) {
            const uint32_t curves = file.word(at + 0x84 + 4 * i);
            light.moves_one[i] = curves != 0;
            for (uint32_t k = 0; curves && k < places[i].count; ++k) places[i].into[k] = read_curve(file, file.word(curves + 4 * k));
        }
        lights_.push_back(light);
    });
    whole_ = file.good();
    if (!whole_)
        lights_.clear();
}

}  // namespace msr::resource

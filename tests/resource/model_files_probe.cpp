// Our model and animation files on what tests/resource/model_files.py sends: a length and as many bytes. The answer is the same,
// with a text in it that says what was read, or "damaged". Each file that isn't damaged is loaded as the game does too, without the
// textures and shaders it names, and given back.
#include <bit>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "game/file/pack_manager.h"
#include "game/resource/model.h"
#include "game/resource/model_file.h"

using namespace msr;
using namespace msr::resource;

namespace {

std::string said;

void say(const char* format, ...) {
    va_list values;
    va_start(values, format);
    char line[4096];
    said.append(line, std::vsnprintf(line, sizeof line, format, values));
    va_end(values);
}

// Each word after a space.
void say_words(const void* from, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t*>(from) + 4 * i, 4);
        say(" %x", word);
    }
}

template <class T> int which(const std::vector<T>& all, const T* one) { return one ? static_cast<int>(one - all.data()) : -1; }
unsigned from(const uint8_t* file, const uint8_t* at) { return static_cast<unsigned>(at - file); }

void say_model(const ModelFile& model, const uint8_t* file) {
    for (const ModelVertices& v : model.vertices()) {
        say("vertices %x %x %x at %x", v.flags, v.bytes, v.count, from(file, v.data));
        for (const auto& a : v.attributes)
            say(" [%x %x %x]", a.use, a.offset, a.numbers);
        say("\n");
    }
    for (const ModelIndices& i : model.indices())
        say("indices %x %x %x at %x\n", i.numbers, i.flags, i.count, from(file, i.data));
    for (const ModelMesh& mesh : model.meshes()) {
        say("mesh");
        say_words(&mesh.place, 16);
        say_words(&mesh.size, 3);
        say(" vertices %d shift", which(model.vertices(), mesh.vertices));
        say_words(&mesh.shift, 3);
        say("\n");
        for (const ModelPart& part : mesh.parts) {
            say("part %d %x joints", which(model.indices(), part.indices), part.joints_each);
            say_words(part.joints.data(), part.joints.size());
            say(part.joints.empty() ? " \n" : "\n");
        }
    }
    for (const ModelMaterial& m : model.materials()) {
        say("material %s,%s,%s", m.name, m.shader, m.lookup);
        say_words(&m.colors, 35);
        say_words(&m.state, 21);
        say(" %x", m.m104);
        say("\n");
        for (const ModelTexture& texture : m.textures) {
            say("texture %s", texture.name);
            if (texture.there)
                say_words(&texture.settings, 14);
            say(texture.there ? "\n" : " -\n");
        }
    }
    for (const ModelNode& n : model.nodes())
        say("node %d %d %d %x %x\n", which(model.meshes(), n.mesh), which(model.materials(), n.material), which(model.mesh_ids(), n.id), n.m0C, n.m10);
    for (const ModelMeshId& id : model.mesh_ids())
        say("id %s %x\n", id.name, id.shown);
    for (const ModelTransform& t : model.transforms()) {
        say("transform");
        say_words(&t, 9);
        say("\n");
    }
    for (const ModelJoint& j : model.joints())
        say("joint %d %s,%s %x\n", which(model.transforms(), j.transform), j.name, j.parent, j.m0C);
    for (const ModelMaterialAnimation& a : model.material_animations()) {
        say("moves %d %s %x %x %x %x\n", which(model.materials(), a.material), a.m04, a.kind, a.loops, std::bit_cast<uint32_t>(a.length), a.m14);
        for (const ModelCurve& c : a.curves)
            if (c.there)
                say("curve %x %x %x %x %x at %x\n", c.count, c.bytes_each, c.m08, c.m0C, std::bit_cast<uint32_t>(c.value), c.keys ? from(file, c.keys) : 0);
            else
                say("curve -\n");
    }
}

void say_animation(const AnimationFile& animation) {
    say("animation %x %x\n", animation.past_end(), std::bit_cast<uint32_t>(animation.length()));
    for (const AnimatedJoint& joint : animation.joints()) {
        say("joint %x\n", joint.joint);
        for (const auto* tracks : {joint.place, joint.angles, joint.scale})
            for (int axis = 0; axis < 3; ++axis) {
                const AnimationTrack& t = tracks[axis];
                say("track %d %d", t.count, t.m02);
                if (t.count)
                    say_words(t.keys.data(), 4 * t.keys.size());
                else
                    say_words(&t.value, 1);
                say("\n");
            }
    }
}

struct OneFile : file::Storage {
    std::vector<uint8_t> data;
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        if (path != "one")
            return file::Status::NotFound;
        *out = data;
        return file::Status::Ok;
    }
    file::Status size(const std::string&, uint64_t*) override { return file::Status::NotFound; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

// Whether a load makes all there is to make.
bool made(resource::ResourceManager& resources) {
    auto* const one = static_cast<GraphicsResource*>(resources.load(StringId("one"), Group::Graphics, kPlain));
    if (!one)
        return false;
    const Model* const model = one->model();
    const bool good = model ? model->file().whole() && model->vertices().size() == model->file().vertices().size() && model->indices().size() == model->file().indices().size() &&
                                  model->textures().size() == model->file().materials().size() && model->transforms().size() == model->file().transforms().size()
                            : one->animation() && one->animation()->whole();
    return resources.give_back(one) == 0 && good && resources.count() == 0;
}

}  // namespace

int main() {
    OneFile rom, save;
    const auto files = file::start_files(&rom, &save);
    const auto resources = start_resources(&files->devices);
    resources->set_maker(Group::Graphics, make_graphics_resource);
    uint32_t size;
    while (std::fread(&size, 4, 1, stdin) == 1) {
        const std::unique_ptr<uint8_t[]> file(new uint8_t[size]);   // as long as it says: a sanitizer sees a read past it
        if (std::fread(file.get(), 1, size, stdin) != size)
            return 1;
        said.clear();
        const file::Bytes bytes(file.get(), size);
        if (size >= 4 && std::memcmp(file.get(), "MMDL", 4) == 0) {
            const ModelFile model(bytes);
            model.whole() ? say_model(model, file.get()) : say("damaged\n");
        } else {
            const AnimationFile animation(bytes);
            animation.whole() ? say_animation(animation) : say("damaged\n");
        }
        if (said != "damaged\n") {
            rom.data.assign(file.get(), file.get() + size);
            say("made %d\n", made(*resources));
        }
        const auto length = static_cast<uint32_t>(said.size());
        std::fwrite(&length, 4, 1, stdout);
        std::fwrite(said.data(), 1, said.size(), stdout);
        std::fflush(stdout);
    }
    return 0;
}

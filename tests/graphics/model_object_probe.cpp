// Our side of tests/graphics/model_object.py. stdin: a command to a line; stdout: the joints and meshes that a model at play has then.
#include <bit>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/file/pack_manager.h"
#include "game/graphics/object_mesh.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/skeleton.h"
#include "game/resource/model.h"

#include "printing_cartridge.h"

using namespace msr;
using namespace msr::game;

namespace {

void say(const void* from, size_t bytes) {
    for (size_t i = 0; i < bytes; i += 4) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t*>(from) + i, 4);
        std::printf("%08x", word);
    }
}

void show(const std::vector<Joint>& joints, const std::vector<ObjectMesh>& meshes) {
    for (const Joint& joint : joints) {
        std::printf("joint %td %08x under %td over ", &joint - joints.data(), joint.m_name.hash(), joint.m_parent ? joint.m_parent - joints.data() : -1);
        for (size_t i = 0; i < joint.m_children.size(); ++i) std::printf("%s%td", i ? "," : "", joint.m_children[i] - joints.data());
        std::printf(" ");
        say(&joint.m_in_model, sizeof(Matrix));
        for (const Matrix* const one : {joint.m_back.get(), joint.m_moved.get()}) {
            std::printf(" ");
            one ? say(one, sizeof *one) : void(std::printf("-"));
        }
        std::puts("");
    }
    for (const ObjectMesh& mesh : meshes) {
        std::printf("mesh %x %x ", mesh.m_vertices->m_uses, mesh.m_first_use);
        say(&mesh.m_shift, sizeof mesh.m_shift);
        say(&mesh.m_shift_length, 4);
        for (const Vector3* const v : {&mesh.m_middle, &mesh.m_size, &mesh.m_middle_in_model, &mesh.m_half_size}) say(v, sizeof *v);
        say(&mesh.m_radius, 4);
        say(&mesh.m_place, sizeof mesh.m_place);
        say(mesh.m_corners, sizeof mesh.m_corners);
        std::printf(" %d\n", mesh.m_has_shift);
        for (const ObjectPart& part : mesh.m_parts) {
            std::printf("part %u %d", part.m_indices->m_held, part.m_joints_each);
            for (const Matrix* const at : part.m_joints)
                for (const Joint& joint : joints)
                    if (at == &joint.m_in_model || (at && at == joint.m_moved.get())) std::printf(" %td%s", &joint - joints.data(), at == &joint.m_in_model ? "" : "m");
            std::printf(" ");
            say(part.m_rows.data(), part.m_rows.size() * sizeof(JointRows));
            std::puts("");
        }
    }
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    Cartridge rom("rom:/"), save("data:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<resource::ResourceManager> resources;
    std::optional<Skeleton> skeleton;
    std::vector<ObjectMesh> meshes;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, where, name, kind, hex;
        words >> what;
        if (what == "new") {
            meshes.clear();
            skeleton.reset();
            delete std::exchange(g_shader_list, nullptr);
            resources.reset();
            files.reset();
            rom.files.clear();
        } else if (what == "file") {
            words >> where >> name >> kind >> hex;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            rom.files[name] = {kind, std::move(data)};
        } else if (what == "boot") {
            files = file::start_files(&rom, &save);
            std::printf("table %d\n", files->table_read);
        } else if (what == "models") {
            g_texture_pool.restart();
            resources = resource::start_resources(&files->devices);
            resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
            g_shader_list = new ShaderList(files->devices, *resources);
        } else if (what == "make") {
            auto* const one = dynamic_cast<resource::GraphicsResource*>(resources->load(StringId("one.bcmdl"), resource::Group::Graphics, resource::kPlain));
            std::printf("loaded %08x\n", one ? one->name() : 0);
            if (!one || !one->model()) return 1;
            const resource::Model& model = *one->model();
            skeleton.emplace(model);
            for (const resource::ModelMesh& mesh : model.file().meshes()) meshes.emplace_back(model, mesh).join(mesh, *skeleton);
        } else if (what == "move") {
            auto& joints = skeleton->m_joints;
            for (size_t i = 0; i < joints.size(); ++i) {
                joints[i].m_place = joints[(i * 7 + 3) % joints.size()].m_at_rest;
                joints[i].m_stays = i % 5 == 4;
            }
            for (Joint& joint : joints) joint.settle();
            for (ObjectMesh& mesh : meshes) mesh.take_joints();
        }
        if (skeleton) show(skeleton->m_joints, meshes);
    }
    return 0;
}

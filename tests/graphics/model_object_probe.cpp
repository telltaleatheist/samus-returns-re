// Our side of tests/graphics/model_object.py. stdin: a command to a line; stdout: what a model at play has then.
#include <bit>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/file/pack_manager.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shader_list.h"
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

void say_bytes(const uint8_t* bytes, size_t count) {
    while (count--) std::printf("%02x", *bytes++);
}

// Whose file a texture is in.
const char* owner(const Texture* texture, resource::ResourceManager& resources, const Cartridge& rom) {
    if (!texture) return "-";
    for (const auto& [name, file] : rom.files)
        if (auto* const one = dynamic_cast<const resource::GraphicsResource*>(resources.find(name_hash(name))); one && one->texture_file() && one->texture_file()->texture() == texture)
            return name.c_str();
    return "nobody";
}

template <uint32_t N> void show(const std::unique_ptr<MovingNumbers<N>>& moving, const uint8_t* file) {
    if (!moving) return void(std::printf(" -"));
    std::printf(" ");
    say(moving->m_now, sizeof moving->m_now);
    for (const MovingNumber& one : moving->m_numbers) {
        std::printf(" %08x%08x%08x", one.m_count, one.m04, one.m08);
        say(&one.m_value, 4);
        std::printf("@%td", one.m_keys ? one.m_keys - file : -1);
    }
}

void show(const ModelObject& one, resource::ResourceManager& resources, const Cartridge& rom) {
    const uint8_t* const file = one.m_resource->bytes().data();
    std::printf("object %u %u %08x ", one.m_triangles, one.m_bent_triangles, one.m_flags);
    say(&one.m40, sizeof one.m40);
    std::printf(" %08x%08x ", one.m84, one.m_moved_in);
    say(one.m_mix, sizeof one.m_mix);
    std::puts("");
    const auto lead = [&](const void* at, const void* own) {
        for (size_t i = 0; i < one.m_material_animations.size(); ++i) {
            const auto* const color = dynamic_cast<const ColorAnimation*>(one.m_material_animations[i].get());
            const auto* const texture = dynamic_cast<const TextureAnimation*>(one.m_material_animations[i].get());
            if ((color && color->m_color == at) || (texture && &texture->m_settings == at)) return void(std::printf(" a%zu", i));
        }
        std::printf(at == nullptr ? " -" : at == own ? " file" : " ?");
    };
    for (const Material& m : one.m_materials) {
        const resource::MaterialColors& own = m.m_from->colors;
        const char* shader = "-";
        for (const char* const name : {"mp_a", "error"})
            if (const Shader* const there = g_shader_list->find(StringId(name)); there && there == m.m_shader) shader = name;
        std::printf("material %s %08x%08x", shader, m.m08, m.m_cull);
        lead(m.m_light10, own.light10);
        lead(m.m_light1C, own.light1C);
        lead(m.m_light28, own.light28);
        for (int i = 0; i < 2; ++i) lead(m.m_light38[i], own.light38[i]);
        for (int i = 0; i < 3; ++i) lead(m.m_mix[i], own.mix[i]);
        std::printf(" ");
        for (const auto* const bytes : {&m.m_light10_bytes, &m.m_light1C_bytes, &m.m_light28_bytes}) say_bytes(*bytes, 3);
        for (const auto& bytes : m.m_light38_bytes) std::printf(" "), say_bytes(bytes, 3);
        for (const auto& bytes : m.m_mix_bytes) std::printf(" "), say_bytes(bytes, 4);
        for (int i = 0; i < 3; ++i) lead(m.m_textures[i], &m.m_from->textures[i].settings);
        for (int i = 0; i < 3; ++i) std::printf(" %s", owner(m.m_pictures[i], resources, rom));
        std::printf(" ");
        say(m.m_texture_places, sizeof m.m_texture_places);
        const resource::MaterialState& s = m.m_state;
        std::printf(" %08x %02x%02x%02x%02x%02x %08x%08x", s.mAC, s.lit, s.alpha_test, s.depth_test, s.depth_write, s.stencil, s.alpha_compare, s.depth_compare);
        say(&s.light_strength, 4);
        std::printf("%08x%08x ", s.flags, s.blend);
        say(s.blending, sizeof s.blending);
        std::printf(" ");
        say(s.mD8, sizeof s.mD8);
        std::printf(" %08x", s.mE4);
        say(s.stencil_operations, sizeof s.stencil_operations);
        say(s.stencil_compare, sizeof s.stencil_compare);
        std::printf("%08x %u %d\n", m.mA0, m.m_number - one.m_materials[0].m_number, m.m_corner_lights);
    }
    for (const auto& a : one.m_material_animations) {
        if (!a) {
            std::puts("still");
            continue;
        }
        std::printf("moves %u ", a->m_loops);
        say(&a->m_length, 4);
        say(&a->m_time, 4);
        std::printf(" %08x ", a->m_name.hash());
        say(&a->m_held_at, 4);
        std::printf(" %d", a->m_runs);
        if (const auto* const texture = dynamic_cast<const TextureAnimation*>(a.get())) {
            std::printf(" texture ");
            say(&texture->m_settings, sizeof texture->m_settings);
            show(texture->m_offset, file);
            show(texture->m_angle, file);
            show(texture->m_scale, file);
        } else if (const auto* const color = dynamic_cast<const ColorAnimation*>(a.get())) {
            std::printf(" color ");
            say(color->m_color, sizeof color->m_color);
            show(color->m_numbers, file);
        }
        std::puts("");
    }
    for (const ObjectMeshId& id : one.m_ids) std::printf("id %08x %d %d\n", id.m_name.hash(), id.m_shown, id.m_shown_before);
    for (const ObjectNode& node : one.m_nodes)
        std::printf("node %td %td %td %u %d %d\n", node.m_mesh - one.m_meshes.data(), node.m_material - one.m_materials.data(), node.m_id ? node.m_id - one.m_ids.data() : -1, node.m0C,
                    node.m10, node.m11);
    show(one.m_skeleton->m_joints, one.m_meshes);
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    Cartridge rom("rom:/"), save("data:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<resource::ResourceManager> resources;
    std::unique_ptr<ModelObject> object;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, where, name, kind, hex;
        words >> what;
        if (what == "new") {
            object.reset();
            delete std::exchange(g_shader_list, nullptr);
            resources.reset();
            files.reset();
            rom.files.clear();
            g_step_count = 0;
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
            object = std::make_unique<ModelObject>();
            object->set_resource(one);
        } else if (what == "move") {
            auto& joints = object->m_skeleton->m_joints;
            for (size_t i = 0; i < joints.size(); ++i) {
                joints[i].m_place = joints[(i * 7 + 3) % joints.size()].m_at_rest;
                joints[i].m_stays = i % 5 == 4;
            }
            for (Joint& joint : joints) joint.settle();
            for (ObjectMesh& mesh : object->m_meshes) mesh.take_joints();
        } else if (what == "step") {
            double seconds;
            int is_new;
            words >> seconds >> is_new;
            g_step_count += uint32_t(is_new);
            object->step(float(seconds));
        } else if (what == "run") {
            size_t which;
            int runs;
            double held_at;
            words >> which >> runs >> held_at;
            auto& all = object->m_material_animations;
            if (MaterialAnimation* const one = all.empty() ? nullptr : all[which % all.size()].get()) {
                one->m_held_at = float(held_at);
                one->m_runs = runs != 0;
            }
        } else if (what == "go") {
            const resource::Resource* const one = object->m_resource;
            object.reset();
            std::printf("gone %d\n", one->uses());
        }
        if (object) show(*object, *resources, rom);
    }
    return 0;
}

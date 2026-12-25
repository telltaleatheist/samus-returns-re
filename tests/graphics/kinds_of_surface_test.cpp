// Each of our vertex programs for the game's materials beside the original's own, on one of the player's models that uses it (MSR_DUMP): as the game's
// code draws it, then with every switch and number the program has. docs/renderer.md, "The game's vertex programs", says what is compared.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "drawn_beside.h"
#include "game/graphics/billboards.h"
#include "game/graphics/vertex_format.h"

namespace {

struct Kind {
    const char *shader, *pack, *model;
    Vector3 from;   // where it is seen from
};
constexpr Vector3 kFront{0.42f, 0.18f, 0.889f};
constexpr Kind kKinds[] = {
    {"mp_standardmtl00", "packs/maps/s070_area7/s070_area7.pkg", "actors/events/eventprop0701/models/eventprop0701.bcmdl", kFront},
    {"mp_standardpropmtl00", "packs/cutscenes/metroidhatchlingintro.pkg", "actors/characters/babyhatchling/models/babyhatchlingsmall.bcmdl", kFront},
    {"mp_samusmtl00", "packs/players/samus.pkg", "actors/characters/samuszerolow/models/samuszerolow.bcmdl", kFront},
    {"mp_vignettemtl00", "packs/cutscenes/ridley4.pkg", "actors/props/planetend/models/planetend.bcmdl", kFront},
    {"mp_fxmodelmtl02", "packs/maps/s050_area5/subareas/subarearp3.pkg", "actors/characters/zeta/models/zeta.bcmdl", kFront},
    {"mp_fxmeshmtl00", "packs/system/system.pkg", "actors/props/teleporter/models/samusaura.bcmdl", kFront},
    {"mp_texalphamtl00", "packs/cutscenes/ridley4.pkg", "actors/props/planetend/models/planetend.bcmdl", kFront},
    {"mp_omegamtl00", "packs/maps/s020_area2/subareas/subarearp1.pkg", "actors/characters/arachnus/models/arachnus.bcmdl", kFront},
    {"mp_transcubemtl00", "packs/cutscenes/intrometroidlarvasurface.pkg", "actors/characters/metroid/models/metroid.bcmdl", kFront},
    {"mp_metroidcoremtl00", "packs/cutscenes/intrometroidlarvasurface.pkg", "actors/characters/metroid/models/metroid.bcmdl", kFront},
    {"mp_fxmeshxt1mtl00", "packs/maps/s020_area2/s020_area2.pkg", "actors/props/doorshieldsupermissile/models/doorshieldsupermissile.bcmdl", kFront},
    {"mp_fxadditivefresnelmtl01", "packs/players/samus.pkg", "actors/characters/samus/models/shieldimmune.bcmdl", kFront},
    {"mp_charactermtl00", "packs/cutscenes/ridley2.pkg", "cutscenes/ridley2/models/ridleyhead/ridleyhead.bcmdl", {-0.6f, 0.77f, 0.2f}},
    {"mp_standardrefmtl00", "packs/maps/s050_area5/s050_area5.pkg", "actors/items/powerup_spacejump/models/powerup_spacejump.bcmdl", kFront},
    {"mp_energyshieldmtl00", "packs/players/power.pkg", "actors/characters/morphball/models/morphballpower.bcmdl", kFront},
    {"mp_fxmodelxt1mtl00", "packs/system/system.pkg", "actors/props/teleporter/models/teleporttunnel.bcmdl", kFront},
    {"mp_flowadditivealphaclipmtl00", "packs/maps/s000_surface/s000_surface.pkg", "actors/props/doorchargecharge/models/doorchargecharge.bcmdl", {-0.7f, 0.7f, 0.14f}},
    {"mp_orbmtl00", "packs/maps/s000_surface/s000_surface.pkg", "actors/items/powerup_scanningpulse/models/powerup_scanningpulse.bcmdl", kFront},
    {"mp_fxmtl00", "packs/maps/s010_cockpit/s010_cockpit.pkg", "actors/props/samusshipinterior/models/samusshipinterior.bcmdl", {0.05f, 0.99f, 0.13f}},
    {"mp_hazbubblemtl00", "packs/maps/s070_area7/subareas/subarearp6.pkg", "actors/weapons/manicminerbotrock/models/hazbubble.bcmdl", kFront},
    {"mp_billboardmtl00", nullptr, nullptr, kFront},   // no model has it: some pictures of our own
};

// The switches by what they do. The first three say how the joints work: one of them is on.
enum Switch : uint16_t {
    kNoJoints = 1 << 1, kOneJoint = 1 << 2, kSeveralJoints = 1 << 3, kNormals = 1 << 4, kPoints = 1 << 5, kSky = 1 << 6, kDepthColor = 1 << 7,
    kMovesFirst = 1 << 8, kMovesSecond = 1 << 9, kDepthOffset = 1 << 10, kLitByCorner = 1 << 11
};

void set(gfx::DrawSettings& s, int row, std::initializer_list<float> values) { std::copy(values.begin(), values.end(), s.numbers.rows[row]); }

// Three rows that also turn what they give about `middle`, make it grow and move it.
void turn(gfx::DrawSettings& s, int row, float angle, float grown, const Vector3& middle, const Vector3& by) {
    const float c = std::cos(angle) * grown, n = std::sin(angle) * grown;
    float (*const m)[4] = &s.numbers.rows[row];
    for (int i = 0; i < 4; ++i) {
        const float last = i == 3 ? 1.0f : 0, x = m[0][i] - last * middle.x, y = m[1][i] - last * middle.y, z = m[2][i] - last * middle.z;
        m[0][i] = c * x + n * z + last * (middle.x + by.x);
        m[1][i] = grown * y + last * (middle.y + by.y);
        m[2][i] = c * z - n * x + last * (middle.z + by.z);
    }
}

// What a mesh has for its corners, made up: every input the programs read but the places and the normals.
struct MadeUp {
    std::vector<float> joints, weights, uvs, colors;
    explicit MadeUp(size_t corners) {
        for (size_t i = 0; i < corners; ++i) {
            for (const size_t joint : {i % 5, i / 7 % 6, i / 3 % 20}) joints.push_back(float(joint));
            const float first = 0.4f + 0.2f * float(i % 3), second = (1 - first) * 0.75f;
            for (const float weight : {first, second, 1 - first - second}) weights.push_back(weight);
            for (int k = 0; k < 6; ++k) uvs.push_back(float((i * size_t(k + 3) + size_t(k) * 31) % 97) / 1024 + 0.001f);
            for (int k = 0; k < 4; ++k) colors.push_back(float((i * size_t(k + 1) + 5) % 11) / 10);
        }
    }
    void give(gfx::DrawSettings& s) const {
        const auto input = [](const std::vector<float>& from, int first, uint8_t count, uint32_t each) {
            return gfx::VertexInput{count, 3, from.data() + first, each * 4, uint32_t((from.size() - size_t(first)) * 4), {}};
        };
        s.inputs[3] = input(joints, 0, 3, 3);
        s.inputs[4] = input(weights, 0, 3, 3);
        for (int k = 0; k < 3; ++k) s.inputs[5 + k] = input(uvs, 2 * k, 2, 6);
        s.inputs[8] = input(colors, 0, 4, 4);
    }
};

// Where the corners lie in the world, by the original's program with a view that changes nothing.
void find_bounds(const std::vector<uint8_t>& file, Told told, Vector3* middle, float* radius) {
    for (int row = 0; row < 4; ++row) set(told.settings, 4 + row, {row == 0 ? 1.0f : 0, row == 1 ? 1.0f : 0, row == 2 ? 1.0f : 0, row == 3 ? 1.0f : 0});
    OriginalProgram program(file);
    tell(program, told.settings);
    float least[3] = {1e9f, 1e9f, 1e9f}, most[3] = {-1e9f, -1e9f, -1e9f};
    for (uint32_t i = 0; i < told.draw.count; ++i) {
        run_corner(program, told.settings, static_cast<const uint16_t*>(told.draw.indices)[i]);
        for (size_t k = 0; k < 3; ++k) {
            const float at = -program.outputs[kViewOut][k];
            least[k] = std::min(least[k], at), most[k] = std::max(most[k], at);
        }
    }
    *middle = {(least[0] + most[0]) / 2, (least[1] + most[1]) / 2, (least[2] + most[2]) / 2};
    *radius = std::hypot(most[0] - least[0], most[1] - least[1], most[2] - least[2]) / 2;
}

uint32_t bytes_drawn(const ObjectNode& node) { return node.m_mesh->m_parts.at(0).m_indices->m_bytes; }

// Around a middle, each nearer, turned further and in another color than the one before.
std::vector<Billboard> made_up_pictures() {
    std::vector<Billboard> all;
    for (int i = 0; i < 9; ++i) {
        const float at = float(i) * 0.7f;
        all.push_back({{float(i % 3 - 1) * 170, float(i / 3 - 1) * 170, 12 * at}, {0.3f + 0.08f * float(i), 1 - 0.1f * at, 0.2f + 0.1f * at, 0.5f + 0.05f * float(i)}, uint8_t(i % 2), uint8_t(i % 8),
                       int8_t(i % 2 ? 60 : -50), int8_t(i % 3 ? 45 : -55), uint8_t(i * 23)});
    }
    return all;
}

void compare_kind(DrawnModels& models, const Kind& kind) {
    const std::string shader = kind.shader;
    const gfx::Program ours = gfx::find_program((shader + "_ctr").c_str());
    ObjectNode* node = nullptr;
    auto object = std::make_unique<ModelObject>();
    std::unique_ptr<BillboardItem> pictures;
    const std::vector<Billboard> given = made_up_pictures();
    resource::Resource* loaded = nullptr;
    if (kind.model) {
        const StringId pack(kind.pack);
        CHECK(models.files->manager->is_mounted(pack) || models.files->manager->mount(pack));
        loaded = models.load(kind.model);
        if (!loaded) return void(++failures);
        object->set_resource(loaded);
    } else {
        pictures = std::make_unique<BillboardItem>();
        pictures->make_material();
        pictures->m_piece[0] = 0.5f, pictures->m_piece[1] = 0.125f, pictures->m_turned = true;
        pictures->set_room(uint32_t(given.size()));
        pictures->give(given.data(), uint32_t(given.size()));
        pictures->fill();
        node = &pictures->m_node;
    }
    for (ObjectNode& one : object->m_nodes) {
        if (gfx::find_program((std::string(one.m_material->m_from->shader) + "_ctr").c_str()) == ours &&
            (!node || bytes_drawn(one) > bytes_drawn(*node))) node = &one;
    }
    CHECK(node && ours != gfx::Program::kNone);
    if (!node) return;
    node->m10 = node->m11 = 1;   // a shield is hidden until it is up
    if (node->m_id) node->m_id->m_shown = true;
    const std::vector<uint8_t> file = bytes_of(models.files->devices, "system/shd/" + shader + "_ctr.bshdat");

    // Drawn twice: the first time only to see where its corners are.
    Vector3 middle{0, 0, 0};
    float radius = 100;
    Told told{};
    Drawer& drawer = *models.drawing->m_drawer;
    CameraView cameras[2];
    for (int time = 0; time < 2; ++time) {
        CameraView& camera = cameras[time];
        look_at_model(camera, middle, radius, kind.from);
        set_program(nullptr, g_told);   // what is already chosen isn't told the camera again
        drawer.tell_frame();
        begin_view(drawer, {0, 0, 400, 240, 0, 1});
        models.keeper.told.clear();
        set_camera(drawer, camera);
        if (pictures) draw_billboards(drawer, *node, false);
        else draw_object(drawer, *object, node);
        end_view(drawer);
        CHECK(!models.keeper.told.empty());
        if (models.keeper.told.empty()) return;
        told = models.keeper.told[0];
        if (time == 0) find_bounds(file, told, &middle, &radius);
    }
    told.settings.depth = {true, true, 4, 15};   // blended ones don't keep theirs, and then the last one drawn is seen
    told.settings.target_writes.color = told.settings.target_writes.depth = true;
    std::printf("%s: %s, %u corners, switches %X, radius %g\n", kind.shader, told.settings.program, told.draw.count, told.settings.numbers.switches, double(radius));
    // Each time from its start: what the original's registers keep from one draw to the next isn't compared.
    const auto beside = [&](const std::string& what, const Told& one) {
        OriginalProgram program(file);
        compare_values(shader + ", " + what, program, one);
    };
    beside("as told", told);

    uint32_t last = 0;
    for (uint32_t i = 0; i < told.draw.count; ++i) last = std::max<uint32_t>(last, static_cast<const uint16_t*>(told.draw.indices)[i]);
    const MadeUp made(last + 1);
    Told all = told;
    gfx::DrawSettings& s = all.settings;
    made.give(s);
    turn(s, 8, 0.2f, 1.1f, middle, {0.02f * radius, -0.03f * radius, 0.05f * radius});
    for (int joint = 0; joint < 20; ++joint) {
        if (joint) std::copy(told.settings.numbers.rows[19], told.settings.numbers.rows[22], s.numbers.rows[19 + 3 * joint]);
        turn(s, 19 + 3 * joint, 0.03f * float(joint % 7 - 3), 1 + 0.01f * float(joint % 3), middle,
             {0.01f * radius * float(joint % 5 - 2), 0.02f * radius * float(joint % 3 - 1), 0.01f * radius * float(joint % 4)});
    }
    set(s, 13, {0.8f, 0.3f, 0, 0.1f});
    set(s, 14, {-0.2f, 1.1f, 0.25f, 0});
    set(s, 15, {1.2f, -0.1f, 0.05f, 0});
    set(s, 16, {0.15f, 0.7f, 0, 0.3f});
    set(s, 80, {0.9f, 0.8f, 1, 0.2f * radius});
    for (int i = 0; i < 6; ++i) {   // around it, each in a color of its own; the last one doesn't fade but ends
        const float at = float(i) * 1.1f;
        set(s, 81 + i, {0.2f + 0.1f * float(i % 4), 0.5f - 0.08f * float(i), 0.15f * float(i % 3), (i == 5 ? 1.5f : 0.5f) * radius});
        set(s, 87 + i, {middle.x + 1.4f * radius * std::sin(at), middle.y + radius * (0.3f * float(i) - 0.7f), middle.z + 1.4f * radius * std::cos(at),
                        (i == 5 ? 1.5f : 2.0f) * radius});
    }
    set(s, 93, {0.1f, 0.3f, 0.5f, 0});
    set(s, 94, {0.4f, 0.2f, 0.05f, 0});
    const auto with = [&](std::initializer_list<float> places, uint32_t switches, std::initializer_list<int> loop) {
        Told one = all;
        set(one.settings, 95, places);
        one.settings.numbers.switches = uint16_t(switches);
        std::copy(loop.begin(), loop.end(), one.settings.numbers.loops[0]);
        return one;
    };
    const uint32_t others = kNormals | kDepthColor | kMovesFirst | kMovesSecond | kDepthOffset;
    beside("everything on", with({1, 2, 0, middle.z}, kSeveralJoints | kLitByCorner | kSky | kPoints | others, {5, 0, 1}));
    beside("two of the points", with({2, 0, 1, middle.z + radius}, kOneJoint | kLitByCorner | kPoints | kNormals | kDepthColor, {1, 2, 3}));
    beside("the sky", with({0, 1, 2, middle.z}, kNoJoints | kLitByCorner | kSky | kNormals | kDepthColor | kMovesSecond, {0, 0, 0}));
    beside("no light, no normals", with({0, 1, 2, middle.z}, kNoJoints | kSky | kPoints | kDepthColor | kMovesFirst, {5, 0, 1}));
    Told far = with({1, 2, 0, middle.z}, kSeveralJoints | kLitByCorner | kSky | kPoints | others, {5, 0, 1});
    far.settings.depth_range = {true, -1 / (5.5f * radius), 0};
    beside("everything on, by distance", far);
    object.reset();
    pictures.reset();
    if (loaded) models.resources->give_back(loaded);
}

}  // namespace

int main(int count, char** names) {
    if (!start_unseen()) return 1;
    crt::set_game_float_mode();
    DrawnModels models;
    if (!models.start()) return 1;
    for (const Kind& kind : kKinds)
        if (count < 2 || std::any_of(names + 1, names + count, [&](const char* name) { return !std::strcmp(name, kind.shader); })) compare_kind(models, kind);
    return finish("the kinds of surface");
}

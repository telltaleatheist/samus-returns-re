// The vertex programs of the materials, written by hand after the originals' instructions. All 50 of the game's begin with the same helpers and hand
// on the same seven values. docs/renderer.md, "The game's vertex programs".

// By the program's own numbers; it has no 2. What a mesh doesn't have, the game fills with one value for every corner.
struct MaterialIn {
    [[vk::location(0)]] float4 place : TEXCOORD0;
    [[vk::location(1)]] float4 normal : TEXCOORD1;
    [[vk::location(3)]] float4 joints : TEXCOORD3;
    [[vk::location(4)]] float4 weights : TEXCOORD4;
    [[vk::location(5)]] float4 uv0 : TEXCOORD5;
    [[vk::location(6)]] float4 uv1 : TEXCOORD6;
    [[vk::location(7)]] float4 uv2 : TEXCOORD7;
    [[vk::location(8)]] float4 color : TEXCOORD8;
};

bool is_on(uint number) { return (switches.x >> number & 1) != 0; }
static const uint kNoJoints = 1, kOneJoint = 2, kSeveralJoints = 3, kWithNormals = 4, kWithPoints = 5, kWithSky = 6, kWithDepthColor = 7,
                  kMovesTexture = 8, kMovesSecond = 9, kWithDepthOffset = 10, kLitByCorner = 11;

float3 by_rows(int first, float4 v) { return float3(dot(rows[first], v), dot(rows[first + 1], v), dot(rows[first + 2], v)); }
float3 place_by_rows(int first, float3 v) { return float3(along(rows[first], float4(v, 1)), along(rows[first + 1], float4(v, 1)), along(rows[first + 2], float4(v, 1))); }

struct Corner {
    precise float3 place;
    float3 normal;
};

// Rows 19 to 78 are the joints', three each. A number past the 20th reads the rows that come after, as in the original, up to the last there are.
Corner by_joint(Corner c, float joint) {
    const int row = 19 + clamp(int(3 * joint), 0, 74);
    Corner o;
    o.place = place_by_rows(row, c.place);
    o.normal = by_rows(row, float4(c.normal, 0));
    return o;
}

Corner by_several(Corner c, float3 joints, float3 weights) {
    const Corner x = by_joint(c, joints.x), y = by_joint(c, joints.y), z = by_joint(c, joints.z);
    Corner o;
    o.place = x.place * weights.x + y.place * weights.y + z.place * weights.z;
    o.normal = x.normal * weights.x + y.normal * weights.y + z.normal * weights.z;
    return o;
}

// Made one long, but the original counts z twice in the length, so it isn't quite.
float3 shortened(float3 n) {
    const float square = dot(n, n) + n.z * n.z;
    return square > 0 ? n * rsqrt(square) : 0;
}

// The least turn that takes 0, 0, 1 to where the normal points. For one that points straight away from the eye there are many: half a turn about x.
// With a normal from `shortened` the light falls a little as if the surface were turned aside.
float4 turn_to(float3 normal) {
    const float half_way = 0.5 * (1 + normal.z);
    return half_way > 0 ? float4(0.5 * normal.xy / sqrt(half_way), sqrt(half_way), 0) : float4(1, 0, 0, 0);
}

struct Surface {
    Between shown;
    Corner in_world;
    float3 to_eye;   // the normal as the eye sees it
};

// What comes before the textures and the color: the joints, the world, the eye and the screen. `farther` counts for the depth and the view alone.
Surface seen(MaterialIn v, float farther = 0) {
    Corner c = {v.place.xyz, v.normal.xyz};
    if (is_on(kSeveralJoints)) c = by_several(c, v.joints.xyz, v.weights.xyz);
    if (is_on(kOneJoint)) c = by_joint(c, v.joints.x);
    if (is_on(kNoJoints)) c = by_joint(c, 0);
    Surface s;
    s.in_world.place = place_by_rows(8, c.place);
    s.in_world.normal = is_on(kWithNormals) ? by_rows(8, float4(c.normal, 0)) : 0;
    s.to_eye = shortened(by_rows(4, float4(s.in_world.normal, 0)));
    precise float4 to_eye = float4(place_by_rows(4, s.in_world.place), 1);
    precise float4 at = float4(place_by_rows(0, to_eye.xyz), along(rows[3], to_eye));
    if (farther != 0) {
        to_eye.z -= farther;
        at.z = along(rows[2], to_eye);
    }
    // Near to far is 0 to -1 on the console. By distance, z decides only what is cut away.
    precise const float to_depth = at.z * depth.y + at.w * depth.z;
    s.shown.position = float4(at.xy, depth.w != 0 ? -at.z : to_depth, at.w);
    s.shown.distance = depth.w != 0 ? to_depth : 0;
    s.shown.turn = is_on(kWithNormals) ? turn_to(s.to_eye) : float4(1, 0, 0, 0);
    s.shown.view = -to_eye.xyz;
    s.shown.color = 0;
    s.shown.uv0 = s.shown.uv1 = s.shown.uv2 = 0;
    return s;
}

// Row 95 says which of the mesh's three texture coordinates each of the textures is on.
float2 uv_for(MaterialIn v, float which) { return which == 1 ? v.uv1.xy : which == 2 ? v.uv2.xy : v.uv0.xy; }

// Two rows from `row` on move it, when their switch is on.
float2 moved(float2 uv, uint number, int row) {
    return is_on(number) ? float2(dot(rows[row], float4(uv, 1, 1)), dot(rows[row + 1], float4(uv, 1, 1))) : uv;
}
float2 first_uv(MaterialIn v) { return moved(uv_for(v, rows[95].x), kMovesTexture, 13); }

float2 second_uv(MaterialIn v) { return moved(uv_for(v, rows[95].y), kMovesSecond, 15); }

// For a texture that lies on whatever way the surface faces, like a reflection.
float2 facing_uv(Surface s) { return 0.5 + 0.5 * s.to_eye.xy; }

float strongest(float3 light) { return max(max(light.r, light.g), light.b); }

// A light at a point: its color and where it begins to fade in rows 81 to 86, its place and where it ends in rows 87 to 92. Row 80 is the material's color.
// The normal isn't one long when a joint or the object has a scale, and the light is stronger or weaker for it.
float3 point_light(Corner c, int which) {
    const float4 color = rows[clamp(81 + which, 0, 95)], at = rows[clamp(87 + which, 0, 95)];
    const float3 way = at.xyz - c.place;
    const float away = length(way), span = at.w - color.w;
    const float falls = away > 0 ? saturate(dot(c.normal, way / away)) : 0;
    const float faded = span != 0 ? saturate((away - color.w) / span) : away > color.w ? 1 : 0;
    return rows[80].rgb * color.rgb * falls * (1 - faded);
}

// The light worked out at a corner: the sky's color from above, the ground's from below, then the points. In alpha, 1 less what the points added to
// the strongest of the three.
float4 corner_light(Corner c, bool with_points = true) {
    if (!is_on(kLitByCorner)) return 1;
    float3 light = 0;
    if (is_on(kWithSky)) {
        light = saturate(rows[93].rgb * max(0, c.normal.y));
        light = saturate(light + rows[94].rgb * max(0, -c.normal.y));
    }
    const float before = strongest(light);
    // switches.yzw: how many after the first one, the first, and the step to the next.
    if (with_points && is_on(kWithPoints))
        for (uint i = 0; i <= switches.y; ++i) light = saturate(light + point_light(c, int(switches.z + i * switches.w)));
    return float4(light, 1 - saturate(strongest(light) - before));
}

// mp_texmtl00 and mp_texadditivemtl00: one texture, no color of the corners' own.
Between textured_vertex(MaterialIn v) {
    Between o = seen(v).shown;
    o.color = float4(1, 1, 1, 0);
    o.uv0 = upward(first_uv(v));
    o.uv1 = v.uv1.xy;   // as the mesh has them
    o.uv2 = v.uv2.xy;
    return o;
}

// mp_standardmtl00 and mp_standardemmtl00: three textures and light. Where the world's z is less than row 95 says, the depth's color
// comes in through the alpha, less where the points shine.
Between standard_vertex(MaterialIn v) {
    const Surface s = seen(v);
    Between o = s.shown;
    o.uv0 = upward(uv_for(v, rows[95].x));
    o.uv1 = upward(uv_for(v, rows[95].y));
    o.uv2 = upward(uv_for(v, rows[95].z));
    const float4 light = corner_light(s.in_world);
    o.color = float4(light.rgb, is_on(kWithDepthColor) && s.in_world.place.z < rows[95].w ? light.a : 0);
    return o;
}

// mp_standardpropmtl00: the same without the depth's color.
Between prop_vertex(MaterialIn v) {
    const Surface s = seen(v);
    Between o = s.shown;
    o.uv0 = upward(uv_for(v, rows[95].x));
    o.uv1 = upward(uv_for(v, rows[95].y));
    o.uv2 = upward(uv_for(v, rows[95].z));
    o.color = float4(corner_light(s.in_world).rgb, 0);
    return o;
}

// mp_samusmtl00, mp_manicmtl00 and mp_ridleymtl00: the third texture lies on whatever way the surface faces, like a reflection.
Between reflecting_vertex(MaterialIn v) {
    const Surface s = seen(v);
    Between o = s.shown;
    o.uv0 = upward(uv_for(v, rows[95].x));
    o.uv1 = upward(uv_for(v, rows[95].y));
    o.uv2 = upward(facing_uv(s));
    o.color = float4(corner_light(s.in_world).rgb, 0);
    return o;
}

// mp_vignettemtl00: all as the mesh has it.
Between plain_vertex(MaterialIn v) {
    Between o = seen(v).shown;
    o.uv0 = v.uv0.xy;
    o.uv1 = v.uv1.xy;
    o.uv2 = v.uv2.xy;
    o.color = v.color;
    return o;
}

// mp_fluidsmtl00 and ten more: the first two textures move.
Between flowing_vertex(MaterialIn v) {
    Between o = seen(v).shown;
    o.uv0 = upward(first_uv(v));
    o.uv1 = upward(second_uv(v));
    o.uv2 = upward(uv_for(v, rows[95].z));
    o.color = v.color;
    return o;
}

// mp_fxmeshmtl00: one texture that moves, and a depth that row 80 can take farther away.
Between effect_vertex(MaterialIn v) {
    Between o = seen(v, is_on(kWithDepthOffset) ? rows[80].w : 0).shown;
    o.uv0 = upward(first_uv(v));
    o.uv1 = v.uv1.xy;
    o.uv2 = v.uv2.xy;
    o.color = v.color;
    return o;
}

// mp_texalphamtl00 and mp_fxspecialenergymtl00: one texture that moves, and the mesh's color.
Between colored_vertex(MaterialIn v) {
    Between o = textured_vertex(v);
    o.color = v.color;
    return o;
}

// mp_omegamtl00: reflecting_vertex, but only the sky and the ground light it.
Between skylit_vertex(MaterialIn v) {
    Between o = reflecting_vertex(v);
    o.color = float4(corner_light(seen(v).in_world, false).rgb, 0);
    return o;
}

// mp_transcubemtl00: the first texture is the one that lies as the surface faces.
Between shell_vertex(MaterialIn v) {
    const Surface s = seen(v);
    Between o = s.shown;
    o.uv0 = upward(facing_uv(s));
    o.uv1 = upward(uv_for(v, rows[95].y));
    o.uv2 = upward(uv_for(v, rows[95].z));
    o.color = float4(1, 1, 1, 0);
    return o;
}

// mp_metroidcoremtl00 and mp_dnabubblemtl00: all three do, and two of them move.
Between core_vertex(MaterialIn v) {
    const Surface s = seen(v);
    Between o = s.shown;
    o.uv0 = upward(moved(facing_uv(s), kMovesTexture, 13));
    o.uv1 = upward(moved(facing_uv(s), kMovesSecond, 15));
    o.uv2 = upward(facing_uv(s));
    o.color = v.color;
    return o;
}

// mp_fxmeshxt1mtl00: effect_vertex with a second texture that moves.
Between effect_pair_vertex(MaterialIn v) {
    Between o = effect_vertex(v);
    o.uv1 = upward(second_uv(v));
    return o;
}

// mp_dissolvemtl00 and the four for damage and immunity: three textures that stay.
Between still_vertex(MaterialIn v) {
    Between o = seen(v).shown;
    o.uv0 = upward(uv_for(v, rows[95].x));
    o.uv1 = upward(uv_for(v, rows[95].y));
    o.uv2 = upward(uv_for(v, rows[95].z));
    o.color = v.color;
    return o;
}

// mp_charactermtl00: one texture, and light.
Between character_vertex(MaterialIn v) {
    const Surface s = seen(v);
    Between o = s.shown;
    o.uv0 = upward(uv_for(v, rows[95].x));
    o.uv1 = v.uv1.xy;
    o.uv2 = v.uv2.xy;
    o.color = float4(corner_light(s.in_world).rgb, 0);
    return o;
}

// mp_standardrefmtl00: standard_vertex with the first two textures lying as the surface faces. Both can move.
Between mirror_vertex(MaterialIn v) {
    const Surface s = seen(v);
    Between o = standard_vertex(v);
    o.uv0 = upward(moved(facing_uv(s), kMovesTexture, 13));
    o.uv1 = upward(moved(facing_uv(s), kMovesSecond, 15));
    return o;
}

// mp_energyshieldmtl00: two textures that move, no color of the corners' own.
Between shield_vertex(MaterialIn v) {
    Between o = textured_vertex(v);
    o.uv1 = upward(second_uv(v));
    return o;
}

// mp_fxmodelxt1mtl00: the second texture lies on the screen, whatever the shape. Its places are across the triangles as any others, not by pixel.
Between screened_vertex(MaterialIn v) {
    const Surface s = seen(v);
    Between o = colored_vertex(v);
    const float4 at = s.shown.position;
    o.uv1 = upward(moved(1 - (0.5 + 0.5 * at.yx / at.w), kMovesSecond, 15));
    return o;
}

// mp_flowadditivealphaclipmtl00: three textures, of which the second moves.
Between streaming_vertex(MaterialIn v) {
    Between o = still_vertex(v);
    o.uv1 = upward(second_uv(v));
    return o;
}

// mp_orbmtl00: core_vertex without the mesh's color.
Between orb_vertex(MaterialIn v) {
    Between o = core_vertex(v);
    o.color = float4(1, 1, 1, 0);
    return o;
}

// mp_fxmtl00: effect_pair_vertex with a third texture whose place row 95 chooses.
Between effect_three_vertex(MaterialIn v) {
    Between o = effect_pair_vertex(v);
    o.uv2 = upward(uv_for(v, rows[95].z));
    return o;
}

// mp_billboardmtl00: one texture that stays, and the mesh's color. The small pictures of shots and sparks.
Between billboard_vertex(MaterialIn v) {
    Between o = seen(v).shown;
    o.uv0 = upward(uv_for(v, rows[95].x));
    o.uv1 = v.uv1.xy;
    o.uv2 = v.uv2.xy;
    o.color = v.color;
    return o;
}

// mp_hazbubblemtl00: the first texture lies as the surface faces, the second as the mesh says. Both can move.
Between bubble_vertex(MaterialIn v) {
    Between o = shield_vertex(v);
    o.uv0 = upward(moved(facing_uv(seen(v)), kMovesTexture, 13));
    return o;
}

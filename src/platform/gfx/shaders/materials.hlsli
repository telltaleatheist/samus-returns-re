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
};

bool is_on(uint number) { return (switches.x >> number & 1) != 0; }
static const uint kNoJoints = 1, kOneJoint = 2, kSeveralJoints = 3, kWithNormals = 4, kMovesTexture = 8;

float3 by_rows(int first, float4 v) { return float3(dot(rows[first], v), dot(rows[first + 1], v), dot(rows[first + 2], v)); }

struct Corner {
    float3 place, normal;
};

// Rows 19 to 78 are the joints', three each. A number past the 20th reads the rows that come after, as in the original, up to the last there are.
Corner by_joint(Corner c, float joint) {
    const int row = 19 + clamp(int(3 * joint), 0, 74);
    Corner o;
    o.place = by_rows(row, float4(c.place, 1));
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

// The least turn that takes 0, 0, 1 to where the normal points. For one that points straight away from the eye there are many: half a turn about x.
// The original counts z twice in the normal's length, so the turn isn't quite that: the light falls a little as if the surface were turned aside.
float4 turn_to(float3 n) {
    const float square = dot(n, n) + n.z * n.z;
    const float3 normal = square > 0 ? n * rsqrt(square) : 0;
    const float half_way = 0.5 * (1 + normal.z);
    return half_way > 0 ? float4(0.5 * normal.xy / sqrt(half_way), sqrt(half_way), 0) : float4(1, 0, 0, 0);
}

// What comes before the textures and the color: the joints, the world, the eye and the screen.
Between seen(MaterialIn v) {
    Corner c = {v.place.xyz, v.normal.xyz};
    if (is_on(kSeveralJoints)) c = by_several(c, v.joints.xyz, v.weights.xyz);
    if (is_on(kOneJoint)) c = by_joint(c, v.joints.x);
    if (is_on(kNoJoints)) c = by_joint(c, 0);
    const float4 to_eye = float4(by_rows(4, float4(by_rows(8, float4(c.place, 1)), 1)), 1);
    const float4 at = float4(by_rows(0, to_eye), dot(rows[3], to_eye));
    Between o;
    // Near to far is 0 to -1 on the console. By distance, z decides only what is cut away.
    const float to_depth = at.z * depth.y + at.w * depth.z;
    o.position = float4(at.xy, depth.w != 0 ? -at.z : to_depth, at.w);
    o.distance = depth.w != 0 ? to_depth : 0;
    o.turn = is_on(kWithNormals) ? turn_to(by_rows(4, float4(by_rows(8, float4(c.normal, 0)), 0))) : float4(1, 0, 0, 0);
    o.view = -to_eye.xyz;
    o.color = 0;
    o.uv0 = o.uv1 = o.uv2 = 0;
    return o;
}

// Row 95 says which of the mesh's three texture coordinates the first texture is on, rows 13 and 14 how it is moved.
float2 first_uv(MaterialIn v) {
    const float2 uv = rows[95].x == 1 ? v.uv1.xy : rows[95].x == 2 ? v.uv2.xy : v.uv0.xy;
    return is_on(kMovesTexture) ? float2(dot(rows[13], float4(uv, 1, 1)), dot(rows[14], float4(uv, 1, 1))) : uv;
}

// mp_texmtl00 and mp_texadditivemtl00: one texture, no color of the corners' own.
Between textured_vertex(MaterialIn v) {
    Between o = seen(v);
    o.color = float4(1, 1, 1, 0);
    o.uv0 = upward(first_uv(v));
    o.uv1 = v.uv1.xy;   // as the mesh has them
    o.uv2 = v.uv2.xy;
    return o;
}

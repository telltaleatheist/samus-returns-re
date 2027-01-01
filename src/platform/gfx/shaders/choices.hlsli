// What a pixel's program asks before it mixes. Today's one program asks the draw's numbers each time. A program of its own for one kind of surface (OWN) has
// the answers in it, so its compiler leaves out all that isn't used: tools/build_shaders.py writes own_choices.hlsli, docs/renderer.md, "Programs of their own".
#ifdef OWN
#include "own_choices.hlsli"
#define COLOR_FROM own_color_from
#define COLOR_PART own_color_part
#define ALPHA_FROM own_alpha_from
#define ALPHA_PART own_alpha_part
#define KEEPS_COLOR own_keeps_color
#define KEEPS_ALPHA own_keeps_alpha
#define STAGES own_stages
#define READS own_reads
#define HAS_BORDER(unit) own_borders[unit]
#define ALPHA_TESTED (own_alpha_test >= 0)
#define ALPHA_COMPARE own_alpha_test
#define FOG own_fog
#define LIGHTS own_lights
#define IS_LIT (own_lights >= 0)
#define TABLE_OFF(table) (own_tables[table] < 0)
#define TABLE_BY(table) own_tables[table]
#define IS_POINT(light) own_points[light]
#define FALLS_OFF(light) own_falls_off[light]
#define FRESNEL_FIRST own_fresnel[0]
#define FRESNEL_SECOND own_fresnel[1]
// Of a set length, as it has to be written out whole.
#define EACH_STAGE(i) [unroll] for (int i = 0; i < 6; ++i) if (i < STAGES)
#define EACH_LIGHT(i) [unroll] for (int i = 0; i < 8; ++i) if (i < LIGHTS)
#else
#define COLOR_FROM color_from
#define COLOR_PART color_part
#define ALPHA_FROM alpha_from
#define ALPHA_PART alpha_part
#define KEEPS_COLOR keeps_color
#define KEEPS_ALPHA keeps_alpha
#define STAGES alpha_test.w
#define READS linear_looks.w
#define HAS_BORDER(unit) true
#define ALPHA_TESTED alpha_test.x
#define ALPHA_COMPARE alpha_test.y
#define FOG fog_color.w
#define LIGHTS int(overall_light.w)
#define IS_LIT (light_uses.x != 0)
#define TABLE_OFF(table) (table_uses[table].x == 0)
#define TABLE_BY(table) table_uses[table].y
#define IS_POINT(light) light_places[light].w
#define FALLS_OFF(light) (light_diffuse[light].w != 0)
#define FRESNEL_FIRST (light_uses.y != 0)
#define FRESNEL_SECOND (light_uses.z != 0)
#define EACH_STAGE(i) for (int i = 0; i < STAGES; ++i)
#define EACH_LIGHT(i) for (int i = 0; i < LIGHTS; ++i)
#endif

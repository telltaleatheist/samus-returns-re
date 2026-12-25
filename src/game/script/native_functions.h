// The native functions that are the script host's own, for the lists (natives_*.cpp).
#pragma once
#include "game/script/natives.h"

namespace msr::script {

// For the many whose original only does this.
int does_nothing(lua_State* L);
int answers_no(lua_State* L);
int answers_yes(lua_State* L);

int do_file(lua_State* L);                  // @ 0x002216A4
int import_library(lua_State* L);           // @ 0x0022BBF0
int import_library_with_name(lua_State* L); // @ 0x0023A818
int release_library(lua_State* L);          // @ 0x0022CE68
int release_all_libraries(lua_State* L);    // @ 0x0023CEF8
int reload_scripts(lua_State* L);           // @ 0x0022FED4
int log_message(lua_State* L);              // @ 0x002471FC, and the same at 0x00222A0C and 0x00223998

int add_sf(lua_State* L);        // @ 0x00220250
int add_psf(lua_State* L);       // @ 0x00221678
int add_guisf(lua_State* L);     // @ 0x002237A8
int del_sf(lua_State* L);        // @ 0x00220284
int del_sf_by_id(lua_State* L);  // @ 0x00224B30

int call_at_slow_motion_end(lua_State* L);        // @ 0x00233B50
int call_at_slow_motion_end_with(lua_State* L);   // @ 0x0024296C

int add_camera_fx_preset(lua_State* L);              // @ 0x002311F4
int add_husk(lua_State* L);                          // @ 0x00222750
int set_default_path(lua_State* L);                  // @ 0x0022CFEC
int set_scenario_blackboard_section(lua_State* L);   // @ 0x00244840
int add_blackboard_package(lua_State* L);            // @ 0x0022EB64
int set_default_blackboard_package(lua_State* L);    // @ 0x0023D844

int fade_out(lua_State* L);                    // @ 0x002227D0
int fade_out_behind_menus(lua_State* L);       // @ 0x00224BD0
int fade_in(lua_State* L);                     // @ 0x0022179C
int set_scenario_fade_in_time(lua_State* L);   // @ 0x002458E8
int transition_fade_out(lua_State* L);         // @ 0x00233560
int transition_fade_in(lua_State* L);          // @ 0x0023055C
int step_first_fade(lua_State* L);             // @ 0x00234078
int is_in_fade_out(lua_State* L);              // @ 0x0022810C

int add_sprite_sheet(lua_State* L);             // @ 0x0022B52C
int add_sprite_sheet_item(lua_State* L);        // @ 0x00230D3C
int set_sprite_sheet_item_frame(lua_State* L);  // @ 0x00244CF8
int set_sprite_sheet_item_alias(lua_State* L);      // @ 0x0023C1E0
int destroy_sprite_sheet_item_alias(lua_State* L);  // @ 0x0023FA2C
int destroy_sprite_sheet(lua_State* L);          // @ 0x00230FC8
int sprite_sheet_item_props(lua_State* L);       // @ 0x0023BE8C
int create_shape(lua_State* L);                  // @ 0x00225E94
int load_shapes(lua_State* L);                   // @ 0x00224AA0
int add_symbol_table(lua_State* L);                 // @ 0x0022B5DC
int add_symbol_glyph_table(lua_State* L);           // @ 0x00233660

}  // namespace msr::script

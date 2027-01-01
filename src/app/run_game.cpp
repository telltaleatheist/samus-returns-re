#include "app/run_game.h"

#include <SDL3/SDL.h>

#include <memory>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/behavior_tree.h"
#include "game/combat/shots.h"
#include "game/engine/frame.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/main_loop.h"
#include "game/engine/system_steps.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/draw.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/picture_pool.h"
#include "game/graphics/player_light.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/surroundings.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/input/prompt.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_manager.h"
#include "game/resource/resource_manager.h"
#include "game/script/delayed_calls.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/text/fonts.h"
#include "game/text/language_of_copy.h"
#include "game/text/texts.h"
#include "game/world/level_loading_steps.h"
#include "game/world/level_music.h"
#include "game/world/shared_animations.h"
#include "game/world/sound_there.h"
#include "game/world/surrounding_sounds.h"
#include "platform/clock/step_wait.h"
#include "platform/gfx/texture_decoder.h"
#include "platform/system/close_request.h"
#include "upgrades/gift_bags.h"
#include "upgrades/gift_button.h"
#include "upgrades/gift_page.h"
#include "upgrades/loudness_page.h"
#include "upgrades/lower_screen_buttons.h"
#include "upgrades/map_view.h"
#include "upgrades/one_view.h"
#include "upgrades/sharp_letters.h"

namespace msr {

namespace {

void take_events(PcInput& input, OverGame* over, gfx::GameWindow* window) {
    for (SDL_Event event; SDL_PollEvent(&event);) {
        if (window && window->handle_event(event))
            continue;
        if (event.type == SDL_EVENT_QUIT)
            request_close();
        else if (over)
            over->handle_event(event);
        else
            input.handle_event(event);
    }
    if (over)
        over->step();
    input.step();
}

}  // namespace

RunResult run_game(uint32_t frames, PcInput& input, file::Files& packed_files, gfx::GameWindow* window, MadeUpInput* made_up, const MapSettings& map, const ViewSettings& view_wanted,
                   OverGame* over, audio::SoundDevice* sound_device, const SoundSettings& sound_settings, GiftSetting gift_setting, hud::NewHud* new_hud) {
    crt::set_game_float_mode();
    file::Registry& files = packed_files.devices;

    // From the original's start-up (0x001096C0): the scripts' Lua, which goes first here as the only part that can fail;
    // then, in the original's order, the input, the prompt, the clock, the game object with the first scripts, and the loop's callbacks.
    lua::g_state = lua::new_state();
    if (!lua::g_state)
        return {0, 0.0f};
    lua::open_libraries(lua::g_state);
    script::add_game_to_scripts(lua::g_state);
    const auto read_file = [&files](const std::string& path, std::string* data) {
        file::FilePtr file;
        if (!files.open_file(path, &file))
            return false;
        const file::Bytes bytes = file->bytes();
        data->assign(bytes.begin(), bytes.end());
        return true;
    };
    script::ScriptHost scripts(read_file);
    script::g_script_host = &scripts;
    auto menus = std::make_unique<game::MenuManager>(read_file);
    game::g_menus = menus.get();
    auto delayed = std::make_unique<script::DelayedCalls>();
    script::g_delayed_calls = delayed.get();
    game::g_input_source = &input;
    game::InputDevices devices;
    game::g_input_devices = &devices;
    devices.start();
    game::Prompt prompt;
    game::g_prompt = &prompt;
    const auto queue = std::make_unique<game::InputQueue>();
    game::g_input_queue = queue.get();
    game::connect_input_queue();
    game::GameClock clock;
    game::g_clock = &clock;
    clock.restart();
    const auto resources = resource::start_resources(&files);
    game::GameSound sound(files, *resources, sound_device, sound_settings.ahead);
    game::g_music->states().fight = game::fight_now;
    auto shared_animations = std::make_unique<game::SharedAnimations>(*resources);   // the original makes these two at their first use
    game::g_shared_animations = shared_animations.get();
    game::AnimationTreeFiles animation_trees(files);
    game::g_animation_tree_files = &animation_trees;
    game::BehaviorTreeFiles behavior_trees(files);
    game::g_renderer = window ? &window->renderer() : nullptr;
    auto drawing = std::make_unique<game::FrameDrawing>();
    game::g_frame_drawing = drawing.get();
    drawing->start(files, *resources);
    game::g_shader_list->read_materials();
    auto texts = std::make_unique<text::Texts>(&files);
    text::g_texts = texts.get();
    game::g_sound_files = &files;
    auto fonts = std::make_unique<text::Fonts>(resources.get());
    text::g_fonts = fonts.get();
    auto object = std::make_unique<game::GameObject>();
    game::g_game = object.get();
    game::begin_level_loading(packed_files);
    object->start();
    game::mount_player_pack();
    game::g_shots.start();   // in 0x0010F86C
    crt::seed_random(0);     // 0x001098FC: what was drawn so far changes nothing that comes
    object->ask_for_mode(String("MAINMENU"));
    game::Surroundings surroundings;
    game::g_surroundings = &surroundings;
    surroundings.start();
    menus->start();   // 0x00109928
    text::take_language_of_copy();
    game::set_home_refused(game::show_home_refused);
    game::set_before_sleep(game::wait_for_save);

    ViewSettings view_settings = view_wanted;
    view_settings.new_hud = view_settings.new_hud && new_hud;
    const auto keep_letters = [window](const hud::Letters& sheet) {
        return window->keep_texture({sheet.pixels(), sheet.width(), sheet.height(), sheet.width() * 4, sheet.serial()});
    };
    auto map_view = std::make_unique<MapView>(view_settings.new_hud ? new_hud->map_settings(map) : map);
    if (view_settings.new_hud) map_view->set_frame(new_hud->map_frame(keep_letters));
    auto one_view = std::make_unique<OneView>(view_settings);
    auto gift_bags = std::make_unique<GiftBags>(gift_setting);
    auto loudness = std::make_unique<LoudnessPage>(sound_settings, *gift_bags);
    auto gift_page = std::make_unique<GiftPage>(*gift_bags);
    auto gift_button = std::make_unique<GiftButton>(*gift_bags);
    auto sharp_letters = window && view_settings.sharp_letters ? std::make_unique<SharpLetters>(
        LettersWindow{[window] { return window->letter_times(); },
                      [](const game::Texture& its) {
                          const auto format = uint8_t(its.m_format);
                          return gfx::can_decode(format, its.m_width, its.m_height) ? gfx::decode_texture(format, its.m_width, its.m_height, its.m_texels) : std::vector<uint8_t>();
                      },
                      [window](const void* texels, const uint8_t* rgba, int width, int height, int sizes) { return window->lend_letters(texels, {rgba, width, height, sizes}); }},
        frames != 0) : nullptr;
    if (window)
        window->draw_over = [&map_view, &one_view, &loudness, &gift_page, window, over, new_hud, &view_settings, keep_letters](gfx::Renderer& renderer, const gfx::Rect& view, int height) {
            const ViewRect at{view.x, view.y, view.width, view.height};
            const auto draw_parts = [window](const std::vector<TouchPart>& parts) {
                for (const TouchPart& each : parts)
                    window->draw_touch({each.part.x, each.part.y, each.part.width, each.part.height}, {each.to.x, each.to.y, each.to.width, each.to.height}, each.seen);
            };
            one_view->draw(renderer, at, height);
            draw_parts(one_view->parts(at));
            if (view_settings.new_hud && one_view->shown() == OneView::Shown::kHud)
                new_hud->draw(renderer, {view.x, view.y, view.width, view.height}, height, keep_letters);
            map_view->draw(renderer, at, height);
            draw_parts(one_view->over_map(at));
            loudness->draw(renderer, at, height);
            gift_page->draw(renderer, at, height);
            if (over)
                over->draw(*window);
        };

    LowerScreenButtons lower_screen_buttons;
    StepPacer pacer;
    StepHost host = {.now_ns = SDL_GetTicksNS, .rest = SDL_DelayNS, .show = {}, .refresh_hz = {}};
    if (window) {
        host.show = [window, &sharp_letters] {
            if (sharp_letters) sharp_letters->step();
            window->show();
        };
        host.refresh_hz = [window] { return window->refreshes_a_second(); };
    }
    SDL_JoystickID playing = SDL_GetGamepadID(input.playing());   // 0: none
    const auto held = [&] { return map_view->is_open() || loudness->is_open() || gift_page->is_open() || (over && over->holds_game()); };
    if (over) game::g_open_controls_page = [over] { over->open(); };
    bool lay_over = false;           // at the step before: the game itself may open it since
    game::run_main_loop(game::run_frame, [&] {
        sound.step();
        gift_bags->step();
        if (view_settings.new_hud) new_hud->step();
        do {   // the whole map holds the game still, also as a Teleport Station is chosen on it, and so does what is over all: its next frame comes once they are closed
            one_view->step(*map_view);   // by what was just drawn, before it is shown
            wait_for_step(pacer, host);
            if (made_up)
                made_up->step(static_cast<uint32_t>(pacer.steps_taken()), input);
            const bool was_held = map_view->is_open() || loudness->is_open() || gift_page->is_open() || lay_over;
            take_events(input, over, window);
            game::PadSample pad;
            input.newest_pad(&pad);
            one_view->see_press(pad);
            if (!over || !over->holds_game()) {
                const bool cancelled = input.cancel_pressed();
                map_view->step(input.map_pressed(), cancelled, pad, {.samus = input.is_held(kMapToSamus), .smaller = input.is_held(kBall), .larger = input.is_held(kSuperMissile)});
                loudness->step(pad, cancelled);
                gift_page->step(pad, cancelled);
                if (gift_page->menu_changed())
                    game::draw_frame(1.0f / float(kStepsPerSecond));   // without time a text that is new isn't drawn yet
            }
            if (!was_held && held())
                input.game_waits();
            if (was_held && !held())
                input.game_goes_on();   // what closes them is no jump and no shot
            lay_over = over && over->holds_game();
            if ((loudness->is_open() || gift_page->is_open()) && !lay_over)
                sound.step_alone(1.0f / float(kStepsPerSecond));
            else if (held())
                sound.hold();
            if (pacer.steps_taken() == frames)
                request_close();
        } while (held() && !close_requested());
        if (const SDL_JoystickID now = SDL_GetGamepadID(input.playing()); (over && over->took_new_controls()) || now != playing) {
            playing = now;
            menus->buttons_changed();
        }
        lower_screen_buttons.step({.ball_pressed = input.is_pressed(kBall), .switch_beam_pressed = input.is_pressed(kSwitchBeam), .grapple_pressed = input.is_pressed(kGrapple),
                                   .super_missiles_held = input.is_held(kSuperMissile)});
    });
    const auto* const main_menu = static_cast<const game::MainMenuMode*>(object->find_mode(String("MAINMENU")));
    const auto* const menu = main_menu ? static_cast<const game::CLowerScreenMenu*>(main_menu->m_menu.get()) : nullptr;
    const int menu_state = menu ? menu->m_state : 0;
    game::g_open_controls_page = nullptr;
    if (window)
        window->draw_over = nullptr;
    sharp_letters.reset();
    gift_button.reset();
    gift_page.reset();
    loudness.reset();
    gift_bags.reset();
    map_view.reset();
    one_view.reset();
    game::wait_for_save();
    game::end_cutscenes();
    object->m_unload = 9;   // the end of the program (0x001091EC)
    game::unload_all(object->m_unload);
    game::end_level_loading();
    object->end();
    object.reset();
    game::g_game = nullptr;
    game::g_animation_tree_files = nullptr;
    game::g_shared_animations = nullptr;
    shared_animations.reset();
    text::g_fonts = nullptr;
    fonts.reset();   // while the resources are there
    text::g_texts = nullptr;
    game::g_sound_files = nullptr;
    game::forget_level_music();
    game::forget_surrounding_sounds();
    game::end_music_stream();
    game::g_clock = nullptr;
    game::g_input_queue = nullptr;
    game::g_prompt = nullptr;
    game::g_input_devices = nullptr;
    game::g_input_source = nullptr;
    scripts.unload_all();
    script::g_delayed_calls = nullptr;
    delayed.reset();   // while the state it has functions in is there
    script::g_script_host = nullptr;
    menus->m_sheets.remove_all();   // in 0x00126AFC
    menus.reset();
    game::g_menus = nullptr;
    game::delete_player_light(surroundings);   // while its pass is there
    game::g_surroundings = nullptr;
    game::g_shots.end();
    game::picture_pool().end();
    drawing.reset();   // after the stages, which take their cameras out of it
    game::g_frame_drawing = nullptr;
    game::g_renderer = nullptr;
    lua_close(lua::g_state);
    lua::g_state = nullptr;
    return {static_cast<uint32_t>(pacer.steps_taken()), clock.m_total, menu_state};
}

}  // namespace msr

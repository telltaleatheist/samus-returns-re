# The main loop: the clock, a frame, and how steps are paced

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. Names are ours unless they are
the game's. Why the steps are fixed is in docs/timing.md; this is how they run. The code is in `src/game/engine` (the game's side),
`src/platform/clock` (the pacing) and `src/app/run_game.cpp` (the PC's clock and the start).

Three parts, kept apart:

| part | knows | doesn't know |
|---|---|---|
| the game: `GameClock`, `run_frame`, `run_main_loop` | the system tick, and that something is called before each frame | the PC's time, the screen |
| the pacing: `StepPacer`, `wait_for_step` | the times it is given, and what it may call to rest or to show the last picture again | where they come from |
| the PC: `run_game` | SDL's clock and sleep | when a step is due |

So a test drives the pacing with a made-up clock, and nothing sleeps.

## Time

Everything the game knows of time comes from the system tick (svc 0x28), read at 0x0019E1E8. Ours is a count that `wait_for_step` moves
by exactly one step (1/30 s of ticks) before each frame, and that nothing else moves. It starts at 0 with the
program.

`GameClock::step` (0x0013C608) turns it into the step's length, `m_delta`:

1. A forced length (+0x2C) that is above 0 is taken as it is, once: no cap, no game speed. The loop sets it to 0.0333 s after the HOME menu.
2. Else the time since the last step, at most 0.1 s, or 1/30 s with `FixedStepTime` (+0x38), and then times the game's speed.
3. The original starts over until more than `m_shortest_ms` (+0x30, 0 at the start) has passed: at least 1 ms.

Ours differs in one place, marked FIX (A): the length before the speed is always 1/30 s, and step 3 never waits. The original's way is
still there as `StepLength::kMeasured`, for the test that compares the two; the game never asks for it.

The clock's other readers, elapsed time without the cap and the time since the start, follow the tick, so they follow the steps. They hold
whole microseconds, as in the original: a step's elapsed time reads 0.033333, not 1/30.

## A frame

`run_frame` (0x001099AC) is what the loop calls. The order is the original's:

1. the world's clear color goes back to black (0x0012A7C4), then the clock's step
2. sub-areas, then lights and fog
3. **While a scenario loads (0x001300C8), the frame ends here.**
4. the prompt's answer, then input
5. the scene begins, and unused resources are dropped
6. the game's step (0x0010C688)
7. the frame counter, and the player's position for the shaders
8. the draw (0x00112B80), unless the loading screen is up. When the game is paused it draws with a time of 0, unless the game's mode says
   otherwise
9. one step of Lua's garbage collector (`script_garbage.h`), then the gate on the menus' input

Steps 5 and 8 are in `frame_drawing` (docs/scene.md). What isn't ported yet is a function in `frame_steps.h`, or `game_steps.h` for what the game's own step calls, named after what it does, with its
address. It does nothing, or answers as the game
does at rest. Porting one means moving it to a file of its own; the frame doesn't change.

Left out: the calls that only make sure an object exists (0x00113EFC, 0x00113DF8, 0x00113E94 and the like), and three results that nothing uses
(`frame.cpp` and `count_frame` name them). Those objects are made at start-up in the port.

**The view test** runs in `draw_scene` (0x0012BA84), so once per step, after the logic, as docs/timing.md asks. Whoever ports the drawing keeps it
running in a step whose picture isn't shown.

## The loop

`run_main_loop` (0x00112FA4) runs the frame until the game is to close. After each frame it asks the system, in this order: close, sleep (the lid),
the HOME menu, a jump to another program. Those questions are in `system_steps.h`. On a PC only closing has an answer (`close_request.h`); the
rest keep their places and say no.

Its state (0x00704B00) has two callbacks that start-up sets: one that finishes a save being written, called before the loop sleeps and when it closes,
and one that draws the "no HOME menu now" sign, called by `answer_home_press` (0x00127ABC) when the game doesn't allow the HOME menu.

## Pacing

The original waits when it shows the picture (0x00156450): for the screen, then until 33 ms have passed. Ours waits **before each frame**
instead, in the loop, for both. In an ordinary frame that is the same moment, since nothing but the system's questions lies between. It is in the
loop because some frames show nothing (a loading scenario, the loading screen), and they need pacing too: the original only holds those
to the clock's 1 ms.

- **A step is due every 1/30 s**, counted in thirtieths of a nanosecond, so it never drifts.
- **At most 3 steps are owed** (100 ms). What a stall costs beyond that is dropped.
- **A step made up isn't shown**: of the steps that are due together only the last one's picture is for the screen (`step_is_shown`). On a machine too
  slow for the game, every third is shown all the same: the wait shows it before it takes the next step, though that one is due already.
- **A screen faster than 30 Hz shows the last picture again** until a step is due: twice each at 60 Hz, four times at 120, four or five times at
  144. Showing again never runs the game or its draw.
- **It is never shown more often than the screen refreshes in a step** (`most_shows`, by the refresh rate that the system names), then the wait rests until the
  step is due. So the loop doesn't depend on showing to wait: a hidden or covered window doesn't (120 times a second on a Mac with a 60 Hz screen).
  Without `vsync`, or without a window, it is once. Once would not do with `vsync`: the step would begin when the clock says, not at a refresh, and with a few ms of
  work a picture would come now before a refresh, now after it. In the made-up screens of `step_pacer` up to half the pictures then stay for one refresh or three at 60 Hz.
- **The first step comes 4 ms early.** Otherwise steps would be due at the very moment of a refresh, and at 60 Hz pictures would stay for one refresh or
  three by chance. With the head start a refresh may be up to 4 ms off. A 59.94 Hz screen still slips past a step every 17 seconds or so: one
  picture in about 500 stays for one refresh.

The loading screen's thread (0x0015660C) steps the same clock and waits 60 ms by itself. It isn't ported.

## Tests

- `loop_order`: every call the loop, the frame, the draw and the closing make, with its arguments and the loop's state at that moment, ours against the
  original's, over every combination of answers in a frame and 2,000 drawn runs of the loop.
- `step_pacer`: the pacing on 30, 60, 75, 120 and 144 Hz, screens a little off 60 Hz with rests that end late, showing that never waits, uneven refreshes, no screen, stalls, a slow machine.
- `open_dump_real`: `msr_native --frames 45` runs, takes 1.5 s of game time and ends.
- `tests/engine/test_game_clock.py`: the clock's functions and the frame counter, one by one, against the original's. The step is compared both ways:
  measured, and ours at 1/30 s against the original with a step that its 1/30 s cap cuts.

## Not checked

- What the shaders do with the player's position.
- Whether 0x00100D4C, the last call of the closing, ever returns on a console.

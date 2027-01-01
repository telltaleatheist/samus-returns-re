# Timing: how fast the game runs, and how ours should

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. Everything here was
read in the code, and some of it was then watched in an emulator (docs/emulator.md); nothing was measured on a console. Function names are ours unless they are the game's class names.

## Decision (2026-12-24)

1. **Logic runs in fixed steps of 1/30 s, and the game is handed exactly 1/30 as its `dt`.** Steps are owed from the
   display's clock, as in A Link Between Worlds (ALBW).
2. **On faster screens the finished picture is shown again**, at most once for each refresh (main-loop.md, "Pacing"). The game's draw pass is not run a second time.
3. **In-between drawing is a later upgrade, off by default.** It needs the work listed under "In-between drawing".
4. **Mark it FIX (A)**: a measured step becomes a fixed one, because the 3DS's timer and sleep are gone.

The code allows it. The game reads its time in one place, draws once per logic step, and already treats 1/30 s as its
nominal step: 0x1408F0 returns the constant 1/30, and the collision code uses it whatever the measured `dt` is.
Raising the logic rate is not recommended: results depend on the step size (see "Where a constant step differs").

After a stall, at most 100 ms (3 steps) is owed; the rest is dropped. ALBW allows 250 ms, but 100 ms is this game's own limit.

## What the original does

One main thread repeats: measure time, read input, logic, draw, present, wait (frame function 0x1099AC).

| what | where |
|---|---|
| measure `dt` | 0x13C608: `dt = min(elapsed, 0.1 s) * game speed` |
| the cap | 0.1 at 0x13C724; 1/30 at 0x13C720 instead if the "FixedStepTime" flag (clock+0x38) is on |
| one-shot override | clock+0x2C replaces `dt` once, not multiplied by the speed; used after HOME (0x112FA4) |
| wait | 0x156450: present and wait for the vblank (0x171DF8), then sleep until 33 whole ms after the last stamp |

"FixedStepTime" only lowers the cap; it does not make the step fixed. Its name occurs once in the card image, in a debug menu
script. `SetFramerate`, which could change the rate, does not occur in a raw byte search (compressed data would be missed).

**Is it really 33 ms in play?** The limiter is `if (d < 33) sleep(33 - d)`, on every normal frame, and no shipped script was
found that changes it. So 33 ms is the shortest frame, not a promise. A model of that code against the 3DS's 59.83 Hz screen gives:

| work per frame | frame | rate |
|---|---|---|
| under one refresh | 33.00 ms | 30.30 fps |
| one to two refreshes | 33.43 ms | 29.92 fps |
| two to three refreshes | 50.14 ms | 19.9 fps |

The emulator agrees with the first row. The game's own clock, sampled while it ran freely, gave a mean of 32.9 to 33.0 ms at the title
screen and in the first area with Samus running and shooting (243 to 652 ticks a sample). Frames alternate between about 32.4 and 33.4 ms:
standing still in play the mean was 33.001 ms over 600 steps, 43 % of them short, and the same with every frame drawn or one in 60; none skipped.

**The alternation is the original's own, not the emulator's.** `dt` is taken in whole microseconds (0x19E1E8), but the limiter works in whole
milliseconds: after the refresh it takes the time without its fraction (0x17AB90), sleeps the whole milliseconds that are missing to 33, and moves its stamp
on by them. So a frame ends at a multiple of 33 ms plus whatever fraction of a millisecond the refresh had. The model of that, with a refresh
of 16.7137 ms and any work below one refresh, gives steps of 32.4 ms (43 %), 33.4 ms (55 %) and a few of 32.7 and 33.7, with a mean of
33.000 ms: what the emulator showed. A console with light frames should do the same. With one to two refreshes of work the model has every
step at 33.427 ms, a little *longer* than 1/30. Which of the two a console has in a given scene was not measured.
In every sample `dt` was `min(elapsed, 0.1)`; with the game slowed by breakpoints the 0.1 s cap showed too. The FixedStepTime flag was
off, the minimum frame time 0 and the game speed 1. An emulator doesn't time a 3DS's processor and graphics, so this confirms the code path,
not the rate of heavy scenes. How often real scenes fall in the other rows is **not checked**: it needs a console.

**Float mode:** 0x142210 writes 0x03000000 to the FPSCR (the VMSR at 0x142214): denormals flush to zero, NaNs become the default NaN,
rounding is to nearest. It is the only VMSR FPSCR found, and it is reached from the thread wrapper (0x15B964). This is the same as ALBW.

## Where `dt` goes

### Order inside a step

1. Clock tick (0x13C608), then the fades (0x145D28) and the fog and light blends (0x14B698).
2. **Input** (0x1136C4): once per frame, before the logic. Buttons and touch take only the latest sample, and presses are found by
   comparing it with the previous read (0x5234B4, 0x5231C8). A tap shorter than a frame can be missed.
3. Game update (0x10C688), which in play is 0x2513FC: Lua's scheduler, the play-time clock, cutscenes, then the entities (0x26DBD4).
4. Entities: Samus first, then the camera, then the rest. The rest get `dt * factor`, a slow-motion factor per entity (0x5E315C).
5. Draw (0x112B80), with the same `dt`.

An entity (0x19B850) calls each component's `Update(dt)` (vtable +0x54). A component with a period (+0x10) is only called when at
least one period has built up, with a whole number of periods as its `dt`.

### Who uses it, and how

| part | use of `dt` | where |
|---|---|---|
| Samus's movement | seconds. `pos += v*dt + a*dt*dt/2`, then `v += a*dt`: exact under constant acceleration, at any step | 0x32A6BC, 0x345E24, 0x2C6478 |
| damping | `v -= v * min(k*dt, 1)`: depends on the step size | 0x344458 |
| collision | one swept move per step, no smaller time steps; a loop over contacts uses up the remaining time | 0x5432A8 |
| pushing out of walls | limited by the constant 1/30 from 0x1408F0, not by `dt` alone | 0x543E5C |
| enemy movement | `dt`, and the animation's root motion between t and t+dt | 0x2B9BAC, 0x2BACF0, 0x5B3938 |
| AI and attacks | timers in seconds | 0x25B630, 0x3AF0FC, 0x3BD9BC, 0x43498C |
| behavior trees | no `dt` argument (vtable +0x28); they choose once per update | |
| timer component | seconds; keeps the remainder and can fire more than once | 0x2E032C |
| Lua waits (`AddSF`, `AddPSF`, `AddGUISF`) | seconds of game time, slowed with slow motion; fire on the first step at or after the time; the remainder is dropped | 0x3E0F28 |
| animation | seconds, no snapping to whole frames | 0x2D0620 |
| cutscenes | seconds, but snap to 30 fps frames in a listed set; events fire on every frame number passed | 0x1BAB74, 0x1D7C70, 0x1EAFA0 |
| camera shake | seconds, with `dt` capped at 1/30 | 0x2D4968 |
| one amiibo screen | counts by 1/30 per call, ignoring `dt` | 0x49DFDC |

I looked for whole-frame counters in 193 update functions of components, attacks and states, by pattern. The increments in the
Omega, Queen roar, Ramulken rush, triple charge and vortex code (0x317BF0, 0x2F601C, 0x36D7D0, 0x370ED0, 0x447270) sit behind
conditions, so they appear to count shots or phases, not frames. Functions they call were not covered.

### Everything found that reads the clock or the game speed

The list follows literal loads of the clock pointer (0x76F368). A read through a pointer passed along could be missing.

**The measured `dt` (clock+0x28), read directly:**

| reader | what it is for |
|---|---|
| 0x1099AC | the frame function, which passes it on |
| 0x2C6478, 0x33CCE4, 0x2B9BAC, 0x2BACF0 | Samus, morph ball and enemy movement: a distance divided by `dt` to get a speed |
| 0x145920, 0x145D28, 0x15E008, 0x15F8F4 | sub-area changes |
| 0x2D4EE0, 0x336430, 0x419D38 | free, Metroid and Manic Miner Bot cameras |
| 0x5E1498 | an animation track, advanced in pieces of at most `dt` |
| 0x273858, 0x2D70F4, 0x27398C | blur fades (the last not identified) |
| 0x1B9958, 0x585974, 0x590140, 0x590E24 | the models of the pool of large things, a light or material value, post effects: **in the draw pass** |
| 0x114118, 0x13DE88, 0x15660C | loading |

**Raw elapsed time (0x12C7F8), without the cap or the game speed:** the frame function; slow motion's easing and length (0x10C688);
the play-time clock (0x2513FC, 0x2A68DC, at most 1 s per frame); 0x2729B4 (not read).

**Total game time (clock+0x24):** GUI repeat (0x1381B0), input event stamps (0x121FD8, 0x135BF4), minimum intervals (0x16C948, 0x1B1CA8),
0x1C86C4 and 0x1C87E0, a Lua getter (0x229834).

**Seconds since start (0x1BD4FC):** 0x116450, 0x130790 (result unused), 0x120964 (rain and fog), 0x14B090 and 0x33715C (Metroid camera),
0x1A62A8 and 0x1A63CC (not identified), 0x2B2D1C, 0x2B3178 and 0x2B348C (camera easing), 0x3AAE4C (when a model was last visible).
**Milliseconds (0x17AB90):** the limiter, and an overlay fade in the draw pass (0x58C820).

**The tick counter (0x7049FC):** 0x1B9958 and 0x1D3B78 (models' materials), 0x590E24 (post effects), 0x1EBF04 (collision transforms), 0x1F4978 (radar).

**Game speed (game+0x374):** 0x1099AC and 0x10C688 apply and ease it. 0x126DE4 (GUI), 0x1255F8, 0x2EB3B0 (camera) and 0x301174 (abilities) divide it
back out, so slow motion does not affect them. 0x2D4EE0 and 0x2D54F8 (free camera) store it. It is set from 0x10D6B8, 0x130790, 0x1809DC,
0x26C6BC and 0x26DB9C, and saved or restored at 0x26BEE0, 0x26CD94 and 0x15197C.

## Where a constant step differs

| place | original | ours at 1/30 | noticeable? |
|---|---|---|---|
| steps per second | 30.30 or 29.92 | 30 | No. Game time follows real time in both; the step differs by 1% or less |
| jump arc | exact at any step under constant acceleration | same | No. Letting go of jump and speed limits still take effect on step edges |
| damping, k = 5, after 0.25 s (0x344458) | 25.5% of the speed left | 25.5% | No |
| the same on slow frames | 23.7% at 50 ms steps, 17.7% at 100 ms | 25.5% | Hardly; it only happened during slowdown |
| a 0.5 s Lua wait (0x3E0F28) | 16 steps (0.528 s) or 15 (0.501 s) | 16 steps (0.533 s) | No, at most one step |
| slow frames, up to 100 ms | one long step: longer collision sweeps, input read less often | several normal steps, or none owed | **Yes**: smoother and quicker to respond in heavy scenes |
| frames over 100 ms | game time is lost | lost beyond our own stall limit | Only as a short hitch |
| pushing out of walls (0x543E5C) | limit fixed at 1/30, step varies | limit and step agree | No |
| an action that moves its creature times as much on single frames (Ridley's first swipe) | 525 units, seen in the emulator | 662 | **Hardly**: he comes a little farther. It is the step's length: see "Would 0.033 s be nearer?" |
| random rolls | one set per step, so the count varies with load | steady count | No. The original's sequence already varies from run to run on this point |

The 0.5 s row shows a trap: at exactly 1/30, waits that are whole numbers of steps land on the edge, and float rounding decides whether
they take one more step. In a simple float model, 226 of the 300 waits from 1 to 300 steps take the extra one. It is
deterministic and never more than one step, so it should be left alone, not "fixed".

## Would 0.033 s be nearer?

Asked on 2026-12-31, because Ridley's swipe reaches a quarter farther in ours. **No step was changed.** For the measuring only, the game was built with a
step that could be chosen, and all 200 test programs that play the game itself ran with six: ours (1/30 s), 0.033 s, 33.427 ms (the
original's heavier frames), and the original's light sequence of 32.4 and 33.4 ms, begun at three places. The original's columns are therefore
*our code with the original's step*, not the original itself; only the swipe was also seen in the emulator.

**The answer: 1/30 plays like the original's heavier frames, 0.033 like its light ones.** The programs print about 1500 step counts that can be
compared. About a third are alike in all. Of the rest, ours at 1/30 is nearer to 33.427 ms in 742, nearer to 0.033 in 158, equally near in 75. The light sequence is
nearer to 0.033 in 938 and to 33.427 ms in 32. (Many programs play the same thing from another random start, so these aren't independent.)

| place | ours, 1/30 | heavier, 33.427 ms | 0.033 s | light, 32.4 / 33.4 |
|---|---|---|---|---|
| Ridley's first swipe carries him (seen in the original in the emulator: 525, where ours was counted as 662) | 651 | 638 | 514 | 511 |
| Ridley's landing hits Samus as she stands | 100, at step 78 | 100, at step 77 | **50**, at step 79 | **50**, at step 79 |
| Ridley's landing, she runs: over after | 80 steps | 80 | 85 | 85 |
| a Gamma warns before it rams | 28 steps, 0.93 s | 28, 0.94 s | 31, 1.02 s | 31, 1.02 s |
| an Autrack opens, aims, shoots at step | 21, 37, 97 | 21, 37, 96 | 23, 40, 100 | 23, 40, 100 |
| a wall's flame opens, burns, burns again at step | 8, 48, 220 | 8, 48, 220 | 9, 51, 228 | 9, 51, 228 |
| a Gullugg shows its dive, dives, ends at step | 20, 31, 43 | 19, 30, 42 | 22, 34, 46 | 21, 33, 44 |
| a Zeta hangs exhausted for ten seconds | 300 steps | 300 | 304 | 304 |
| Samus's jump from the ship | 355.4 high | 355.8 | 354.0 | 354.4 |
| Samus on the grapple, to each side | 196 | 194 | 200 | 200 |
| the first of the arrival's four takes; all four | 730; 1460 steps | 728; 1458 | 738; 1477 | 738; 1477 |
| a script's wait of 0.5 s; of 1 s | 16; 30 steps | 15; 30 | 16; 31 | 16; 31 |

**Where a whole frame's edge decides.** Creatures act by chains of short actions, and one that lasts a whole number of 30ths ends at the first step at or after its
end. At 33.427 ms that is the frame itself, at 0.033 it is one step more, and at exactly 1/30 the rounding decides, mostly for the frame itself in the chains above. So the warnings of
attacks are up to a tenth of a second longer in light frames. In the swipe, few frames carry most of the way, and it counts which times the steps
fall on: his longest steps are 239 and 139 units at 1/30, 242 and 130 at 33.427 ms, 190 and 84 at 0.033. Why the landing takes 100 or 50 wasn't followed further than
the step on which it hits.

**What isn't shown by this.** Of the 200 programs 34 fail at 0.033, 24 at 33.427 ms and 34 to 39 with the light sequence. Not all were read. Of those that were, some hold a fixed count
of steps (cutscenes, the Zeta's ten seconds), and in others the buttons are pressed at fixed steps and the play takes another course (the melee, the
grapple's second point, the fight with the Queen). None that was read showed a fault in the game.

### What a change would touch

| | what | cost |
|---|---|---|
| the clock | `StepPacer` counts in thirtieths, `tick_after_steps` and `GameClock::step` make 1/30 | small |
| the screen | 33 ms isn't two refreshes of 60 Hz: about every 50 steps (1.65 s) a picture would stay one refresh instead of two. At 1/30 each stays two | **a small, regular judder for everybody with a 60 Hz screen** |
| the sound | mixed in the step: `game_sounds.cpp` and `run_game.cpp` take the length from the rate, which is a whole number of steps a second now | small |
| the music | runs by the sound device, not by the step; cutscenes hold to it as well as now, if the clock is paced by 33 ms too | none expected, not tried |
| `docs/fixes.md` | the clock's two rows; the end of the credits would no longer need its own | small |
| tests | 34 programs in play to be gone through one by one, and `step_pacer`, `game_clock`, `loop_order` | the largest part |

Handing the game 0.033 but keeping 30 steps a second would spare the screen, but the game would run 1 % slow against the clock and
its music, 0.6 s in a minute. The light sequence itself brings nothing over 0.033: the two agree nearly everywhere.

### Recommendation

**Stay at 1/30 s.** It is not a third way beside the original's two, but close to one of them, and it is the one that fits a 60 Hz screen. A change
would make Ridley's swipe and the warnings right for light frames and wrong for heavier ones, and cost the even picture. No single place
should be bent to 525 either: with heavier frames the original's own rule gives what ours has.

What could turn this is a console: whether its frames in play take less than one refresh or more. Without tools it shows in play: Ridley's
landing takes twice as much from a Samus who stands in one case as in the other (100 or 50 in our test; her suit there wasn't looked at), and a filmed Gamma warns for 28 or 31 steps. If a console turns out to have light
frames in most fights, 0.033 s with a pace of 33 ms is the better one, and the judder is what has to be weighed against it.

## Does ALBW's clock fit?

**Clock at the game's own wait: yes.** 0x156450 is the only frame limiter, once per loop, after the draw. Our wait replaces both
the vblank wait and the 33 ms sleep; it stands at the head of the loop, so that frames that draw nothing are paced too (docs/main-loop.md). The 33 ms itself must go: a 33 ms rule and 33.33 ms steps would drift apart. The loading thread has
its own wait (60 ms) and needs separate handling.

**Time counted from steps, never wall time: yes.** All game time comes through 0x19E1E8, one of a few places that read the system
tick; the others found are sound, NFC and SDK code. Three details:

- That function returns whole microseconds, so a counted tick would give 0.033333, not 1/30. Set the step to exactly 1/30 inside 0x13C608,
  before the game speed is applied. Do not use the clock's own override for this: it skips the game speed and would break slow motion.
- 0x13C608 repeats until a whole millisecond has passed, so the counted tick must move before it is called, or it never returns.
- The readers of raw and total seconds then follow the steps too, which is what we want.

**Threads (compare ALBW #870).** Lower priority numbers run first.

| thread | priority, core | can it affect game state? |
|---|---|---|
| main (0x108E1C) | 0x30, 0 | yes: all the logic |
| pack loader (0x13B8CC) | 0x22, 0 | yes: when a load finishes, and a callback it runs itself (0x151674) |
| loading screen (0x15660C) | 0x22, 0 | yes: it ticks the **same clock** and turns the FixedStep flag off and on around it |
| save data (0x11FB38) | 0x22, 0 | when a save finishes |
| NFC (0x16DE44) | 0x30, default core | amiibo results only |
| 4 sound streams (0x59BA84) | 0x24, 0 | not checked: only if the game asks whether a sound is still playing |
| sound (0x59B9F8, 0x59BB00) | 0x22 and 0x28, 1 | same |
| GPU interrupts (0x1E2CE8) | 0x1A, default core | releases the vblank wait |
| three SDK threads (0x1264A4, 0x100BA0, 0x105D8C) | 0x18, 0x2F, 0x2A, default core | service notifications; applet events; the second stick's input (docs/startup.md) |

The priorities and cores were read in the emulator at each `svcCreateThread` (0x15B934) between boot and the first frame: 13 threads.
NFC's thread is only created on demand, so its row is from the code. Main's 0x30 is the exheader's. Main, the pack loader and the loading screen
need a fixed order for repeatable runs. ALBW's one-core, strict-priority scheme fits those on core 0. A scenario load resets the clock
(0x1D08EC), so loading time does not leak into the first step.

## In-between drawing

Running the game's draw pass twice per step is not safe:

- The models of the pool of large things move on while they are drawn (0x1B9958). They and 0x1D3B78 are guarded by the tick counter, so a second draw does not move them.
  Particles don't: they move with the game's step ([effects.md](effects.md)).
- Other things are not guarded: the light or material value (0x585974) and the post-effect timer (0x590E24) advance on every draw.
- Drawing also flips buffers and frees objects (0x156450, 0x13FE40).
- **Logic depends on the draw pass's view test.** See below.

### The view test belongs to the logic step

While rendering, 0x5827F4 tests each model against the camera's view and calls vtable +0x30 (0x57E228) on the model's render part, which stores
"not visible" at the part's +0xDC (0x57E25C). The part starts 16 bytes into the model: the model's constructor 0x154C14 writes a 16-byte
header and builds the part right after it (0x154C20 to 0x154C30). So this is the same byte as the +0xEC that logic reads from the model
(0x19B8C4). In the emulator, a write watchpoint on that byte in four models hit once per frame for each (24 hits, all there), inside the render
pass (0x112B80 -> 0x12BA84 -> 0x1740C4 -> 0x582C3C). The next step's logic reads the flag:

| reader | what it does with it |
|---|---|
| 0x25B630 (AI) | puts some entities to sleep (entity+0x1C5) while they are not visible |
| 0x19B850 (entity update) | wakes a sleeping entity once it is visible; counts the updates spent out of view (+0x1C0) |
| 0x1BE718 (on-screen test, 22 calls) | decides for attacks, aiming, drops and AI |
| 0x28ADD4, 0x28B1C4, 0x3817B0, 0x381898, 0x5AEE28 | Gamma valves and the Queen |

So in ours:

1. The view test runs **once per logic step**, at the same point (after the logic), even when a step isn't drawn, as in a catch-up after a stall.
2. A picture shown again, or an in-between one, never writes the flag.
3. It uses the **original's camera and screen shape**. A wider picture has its own test for drawing; if it wrote the flag, enemies would wake
   earlier than in the original.

An optional interpolated mode would need:

1. The previous and current step's transforms for entities, bones, attached objects and the camera.
2. The same for particles, texture scrolling, material and light values, fog, and moving GUI parts.
3. Shader constants that logic writes straight to the renderer (0x13D93C) held per step.
4. The draw's own time advanced once per step, apart from rendering.
5. No blending across teleports, camera cuts, sub-area changes, spawns or cutscene cuts.
6. One more step of delay, about 33 ms, since it shows the time between two finished steps.

## Not checked

- Frame times on real hardware, and which scenes slow down (the emulator can't show this). "Would 0.033 s be nearer?" rests on it.
- Which components set an update period, and the values.
- Whether the draw pass uses the random generator outside effects. (It is seeded with 0 at the start and again at the end of set-up, [drops.md](drops.md); no script seeds it.)
- Whether game logic waits on sound playback.
- Whole-frame counters outside the 193 functions scanned.

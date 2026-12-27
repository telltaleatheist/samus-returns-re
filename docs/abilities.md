# Samus's Aeion abilities

There are four: the Scan Pulse, the Lightning Armor, the Beam Burst and the Phase Drift, in the code `ScanningPulse`, `EnergyShield`, `EnergyWave` and `PhaseDisplacement`. Each is a class of its own on `CAbility` (record 0x77A5CC, vtable 0x6E07D8, 0x13C bytes),
and her part "ABILITY" holds them (`CAbilityComponent`; its other half is [melee.md](melee.md)). In ours: `ability`, `scanning_pulse` and `ability_component` in `src/game/world/`. **Only the Scan Pulse is ported.** Her Aeion itself is in [drops.md](drops.md), "Aeion: what Samus has".

A script gives the part each ability by name ("AddAbility", 0x3004B8), with arguments that the ability reads itself (its +0x30). She has it once its item is hers.

## The states

`CAbility` has six (`numbered_states.h`; 0x5942B4), and each change is told to the scripts (0x5943F8), which paint the cross anew ([menus.md](menus.md)).

| | | |
|---|---|---|
| 1 | locked | she lacks the item |
| 2 | unavailable | she can't use any now (below). What was on is turned off |
| 3 | too little Aeion | less than it costs |
| 4 | ready | |
| 5 | charging | until the ability's wait is over. One without a wait passes over it |
| 6 | active | as it begins, the Aeion is taken |

Which it should be is found anew (0x5946A4) when she gets or loses the item, and when that changes whether she can use any. Her Aeion moves it between 3 and 4, and turns off one that is on and needs more (0x59458C).

**She can use none** (0x308514) while her action has the tag "Ignore Ability Activation", while the input is ignored (but for a smooth crossing between two sub-areas), while a level loads or one is asked for, and in a cutscene (0x3054FC, 0x305BB0).

## The buttons

- **Choosing** (0x301174): up is the Scan Pulse, down the Phase Drift, left the Lightning Armor, right the Beam Burst. One that she lacks can't be chosen (0x307364). With none in use the first that she has is taken as she gets an item (0x308ED4), in the order right, left, down, up.
- **The ability button** counts as it is let go (0x3092A0), and only if it was held for less than `hold_to_start_deactivating_all`. It turns the chosen one on, or off if it is on. If it can't, that is a refusal: for a tenth of a second nothing is heard. With too little Aeion nothing happens at all.
- **Held** until `hold_to_complete_deactivating_all`, it turns all off, if she has two or more (0x307A68).
- All go off when she dies or is set up anew (0x3080C0, 0x30771C), and when a script forbids abilities (the game's +0x13CC).

## The Scan Pulse

`CAbilityScanningPulse` (record 0x77B198, vtable 0x6D57F4, 0x260 bytes).

1. **It charges** for `charging_time`, with an effect about her that grows to its size (0x38DCFC, 0x38DBD8), half as large for the ball. It can be broken off by the button. The wave on the map begins here ([minimap.md](minimap.md), "The Scan Pulse").
2. **It goes off** (0x38D850): the Aeion is taken, an effect begins where she is and another goes along with her, and the hidden blocks are shown. The wave lasts as long as the script said; the one on her stops giving birth to particles while she is further than `discovered_tiles_distance` from where it began (0x38EE3C).
3. **The blocks stay shown** for `discovered_tiles_time` from the start, over all that is in front of them, and come and go in 0.3 seconds.

**Which blocks** (0x5B959C): of the sub-area's group those that something still covers, but not those that break by weight; and in the whole level those that hide an item, covered or not. All within the distance to each side of where she was, not as the crow flies (0x1D8564). A block that breaks or is uncovered meanwhile goes out.
With another group of blocks or actors on, they are looked for again; blocks that are turned on by themselves are added, and ones that are turned off are taken out (0x1AACA0).

**What is seen of one** is a picture of 4 by 4 frames on all sides of a box ([pictures.md](pictures.md), "Boxes"). There is room for 40 blocks, and the drawing leaves the last one out if all are taken.

## Left out

- **The sounds:** charging, breaking off, going off, and a Metroid's scream in the distance, now and then while the blocks are shown (0x4A48E0). The scream draws a random number, which ours doesn't.
- Samus's scripts `OnAbilitySPBegin` and `OnAbilityTypeChanged` (0x20F0F0), which sound.
- What a refusal looks and sounds like (0x309044, 0x4F7804).
- That a hold ends her abilities (0x3084C0, 0x308480, 0x306054, 0x307340), and that her guns and her aim hear of a choice (0x2BE470, 0x33DD6C, 0x2BFD5C, 0x2BFD6C, 0x2BF110).
- A tutorial's lock on them (the part's +0x9C) and the ball's effect "sedebuf".
- The other three abilities.

## How it was compared

- **`abilities`:** her part with the Scan Pulse and a plain ability, given drawn buttons, Aeion, items and interruptions, against the original's whole step: which is chosen, each one's state and time, the refusals, her Aeion, and how long the pulse and its blocks last. Without effects, pictures, a map or blocks.
- **`minimap_wave`:** the wave on made-up maps, square by square.
- **`shot_picture_boxes`:** the corners of the boxes, bit by bit.
- **`pulse_in_first_level`:** she takes the pulse from its statue in the first level and uses it: squares light up, hidden blocks are shown and then no more.
- **Not compared:** which blocks are found, and the effects' places.

# Sound

What plays the game's sound on a PC, and how the original does it. The menus are heard, what stands in a level and sounds, what an entity's actions and scripts ask for, and Samus. Music plays: the menus', a level's own by its areas, that of a fight, and what messages and scripts ask for. So do a level's surroundings. So do the cutscenes' music and long files ([cutscenes.md](cutscenes.md#what-is-heard)).

| file | what |
|---|---|
| `src/platform/audio/adpcm` | one sample of DSP-ADPCM, the 3DS's 4-bit format |
| `src/platform/audio/mixer` | the 3DS's sound processor (the DSP) done on the CPU: 24 voices, filters, the main mix, two aux buses |
| `src/platform/audio/step_sound` | how much of it is mixed in each step of the game |
| `src/platform/audio/sound_output` | the computer's sound device, through SDL |
| `src/game/sound/wave_file` | the game's sound files, and what a voice plays of one |
| `src/game/sound/sound_player` | the game's effects: what is asked for, refused, and heard by which voice |
| `src/game/sound/stream_player` | the long files, four at once: music, voices, a level's surroundings |
| `src/game/sound/voice_settings` | what an effect and a stream tell their voices alike |
| `src/game/sound/music_keeper` | which piece of music plays and which waits |
| `src/game/sound/music_states` | what goes on, which chooses the music of fights |
| `src/game/world/surrounding_sounds` | what a level's places sound like by themselves |
| `src/game/world/level_music` | the music that a level has by itself, and whom the music is told that Samus fights |
| `src/game/sound/game_sounds`, `game_music` | the game's one player and one keeper, and how the rest of the game asks them |
| `tools/sound_to_wav.py` | one sound of your own dump, by our mixer, into a WAV file outside the repository |

**Where it comes from:** the A Link Between Worlds rebuild, by the same author, MIT. The mixer's interface, the order of a frame's steps
and several rules go back to [albw-native](https://github.com/spacestate1/albw-native)'s mixer, from when that was MIT (THIRD-PARTY.md).
The rebuild's docs give each rule's source, as the table repeats; the rows that name albw-native were compared with its code. Whether each
holds for this game is in the table's last column: "the same" was read in this game's nn::snd, at that address.

## The rules

"That game" is A Link Between Worlds' own code, as that rebuild's docs say; it wasn't looked at again for this.
"albw-native" is a choice that its mixer made and ours follows: how the 3DS does it isn't in the game.

| rule | value | from | this game |
|---|---|---|---|
| the rate | 268,111,856 / 8192 = 32,728.498 stereo samples a second | the 3DS's clock | not in its code, which counts with 32,728 |
| a frame | 160 stereo samples | the 3DS's sound processor, as albw-native and the emulator Azahar have it | not in its code: it waits for the DSP to say so (0x427A90) |
| voices | 24; a new one takes the lowest priority's place, the oldest of its equals, unless that is above it or the highest | that game | the same (0x1ADE98) |
| formats | PCM8, PCM16, ADPCM as 0, 1, 2 | that game | the same (0x1C935C, 0x1C9444). The cartridge has ADPCM alone |
| ADPCM | `((code << (11 + scale)) + 0x400 + c1 y1 + c2 y2) >> 11`, wrapping in 32 bits, then held to 16 | that game | its code has no decoder. By this rule the two samples before a loop are those that the file names, in all 93 channels that loop |
| a loop | the whole buffer again, from the ADPCM state given with it | that game | the same: a second buffer from the loop's start (0x1ADEF4) |
| gains | 12: front left, front right, rear left, rear right, for the main mix, aux A and aux B | that game | the same (0x1E2AF8, as 0x1BA1E8 and 0x5989C4 fill it) |
| the one-pole filter | `y = b0 x + a1 y1`, Q15 | that game | the same numbers (0x428644): a low-pass, with b0 + a1 = 1 |
| the biquad | `y = b0 x + b1 x1 + b2 x2 + a1 y1 + a2 y2`, Q14 | that game | never used: its one user (0x59A758, 0x597A60) turns on the one-pole alone |
| the order | between samples, the one-pole filter, the biquad, the volume | albw-native. Azahar has the biquad first since December 2026: not checked on a 3DS | no matter: never both |
| speed | pitch x rate / 32,728 | 0x42A55C, 0x42A7F0 | was / 32,728.498 here; now music goes sample by sample |
| the fastest | 64 | albw-native | it has no limit |
| a voice's queue | at most 64 buffers; one more, or an empty one, is done at once | albw-native | an empty one is (0x1C94F4); no limit, but it never gives a voice more than 4 |
| stereo | a PCM voice plays the average of each pair; ADPCM is silent | albw-native; that rebuild's choice | never used: each voice is given one channel |
| Play and Done | when the place played reaches a buffer's first sample, and when it has passed the last | that rebuild's choice | it looks once a frame of the DSP's |
| between samples | none, linear, or a Catmull-Rom cubic in place of the DSP's own filter | albw-native | **differs:** see below |
| arithmetic | floating point; whole numbers on the buses and at the end | albw-native | not in its code |
| the rear | joins its side of the stereo output in full | albw-native | **not settled:** see below |
| past 16 bits | bent below the limit, softly | nn::snd's setting 1, which the public libctru calls soft | asked for as its sound begins (0x427D68 in 0x59ACA8), and nn::snd's own default (0x42805C). The curve is ours: see below |
| a bus | its callback, then back into the main mix at its volume; without one it carries nothing | albw-native | it has the reverb on one, which ours doesn't have |

**Between samples.** This game never chooses how: every voice stays with the DSP's own filter (0x1E2A0C), of which nn::snd takes one of
three, for a speed up to 1, up to 4/3, and above (0x42A55C). What they hold is in the DSP's program, which wasn't read. Ours has the cubic. For
music it is no matter, as at speed 1 both should give the samples as they are. Nearly every effect is at 16,000 a second, though, so
there it may sound a little brighter or duller than on a 3DS.

**The rear.** An effect is given to the front and the rear alike, 0.99 each (0x19C06C, 0x598C94); music to the front alone (0x5989C4).
So how much of the rear is heard in stereo decides how loud effects are beside music. In full, an effect at the loudest that the game
allows goes past 16 bits: two that I tried were cut off at 20 samples each. A door of the Charge Beam that opens three steps beside Samus
goes past them for a second, 1,003 samples in all: four sounds at once, all to one side. That speaks against "in full", but proves nothing.
The game leaves the rear's share at nn::snd's default, 0x8000 (0x428A04 in 0x42805C), which speaks for "in full" again; whether the DSP looks at it in stereo is for its program to say, which wasn't read.
A recording from a 3DS would settle both.

**What is too loud.** The DSP's program is in the game (0x6F1B20, 49,772 bytes, for another processor), but it wasn't read, so how it bends a sum isn't known. Ours leaves it as it is up to 0.7 of the limit; from there on it
gets flatter without a corner, `0.7 + 0.3 u / sqrt(1 + u^2)`, where u is how far it is past that, in parts of the rest. In 138 seconds from a new game to the first
Alpha's death, 7,713 samples of nine million were at the limit when it was cut off there, nearly all in the fight; now none is, and one in 200 is made softer.

A volume that isn't a finite number counts as 0. A sum that is no number is silence.

A callback runs inside the call that caused it. It may queue a buffer; it may not make, stop or free a voice.

## The way of an effect

| step | where |
|---|---|
| The game asks: at a place, with a near and a far distance | 0x1B1CA8 (896 bytes, 37 callers, most of them Samus's) |
| or the same everywhere | 0x16C948 (604, 208 callers, nearly all menus) |
| or by an entity, through its `CAudioComponent` | 0x593220, 0x5929B8, 0x593378; stopped by 0x5933E0 |
| Refused: no volume, too many of that name (`.blsnd`), too soon for its group, or its file isn't loaded | 0x1BD3EC, 0x1B1CA8 |
| One of 24 handles, and one of 150 sounds in turn | 0x1B212C, 0x19BCF0 |
| One of 16 voices, priority 0x80. None free: it isn't heard | 0x1B2250, 0x19C06C |
| nn::snd: one or two buffers in a voice | 0x1ADEF4 |
| Each step of the game: volume, place, fades, and what has ended is cleared away | 0x51D620, with 0x598C94 and 0x599D74 |

All of it is in `SoundPlayer`. What it does that one wouldn't expect, each compared with the original:

- **It begins a step late.** A new effect is silent until the sound processor has begun it, and then until the game's next step gives it its volume.
- **Without a free voice**, one that is the same everywhere keeps its handle and its sound until the level's sounds end. No more than
  eight can be lost: then there are as few handles as voices, and the next is refused before that. One at a place gives both back, and takes one off its name's count, where it never was.
- **A file that loops, asked for once, isn't heard:** nn::snd turns it down. A file that doesn't loop, asked to go on, is played whole again and again.
- **One with a length that is to come in slowly** is over at once.
- **Where the ear is itself** there is no side, and it counts as all the way to one.
- **How many of a name** may be heard at once stands in `system/snd/soundlimits.blsnd`: ten names, and 8 for any other. Most of what the code itself
  asks for goes by "DEFAULT", of which there may be 18, more than there are voices.

**Heard from where.** Nearer than the near distance an effect is whole; from there to the far distance it falls in a straight line;
farther away it ends. The side it is on takes up to 0.6 from the other ear (0x598C94). Where the ear is: [placed-sounds.md](placed-sounds.md).

**Loading** (0x1B1A7C): a class's or a level's effects, by name: `.wav` becomes `.bcwav`. Unloading is 0x51C578; the file of one that is still heard stays until
0x1511E0. That one has two flags: end every effect, and forget every file too. As a level or its files change it only does the first, so what is loaded stays loaded.

## An entity's sounds

`CAudioComponent` (`src/game/world/audio_component`, record 0x78D9C8, table 0x6CDF28) keeps a list of the sounds that its entity began. Actions ask it (kinds 0 and 45, [animation-trees.md](animation-trees.md)), scripts, and code.

- **Where:** at a joint of the model, and it goes along with it in each step (0x2D1D34); else with the entity. A sound can also stay where it began (0x2D184C). A joint that is still at 0, 0, 0 is taken for one that wasn't
  placed yet: then the sound starts at the entity and follows the model's second joint.
- **One that loops** isn't begun again while it is heard. Refused, or without a voice, it stays in the list and is tried again in each step.
- **Out of its far distance it ends,** and its voice is free for another. One that loops begins again as the ear comes back, from its start, but with the volume and pitch it had. One that doesn't loop is gone. With a far distance below the near one it is heard everywhere and never ends for that.
- **Refused:** while the entity is off or waits for its group; the player's while the screen goes dark on the way to another area (0x19DBB0); everyone else's while the player's death goes on (0x5A4244); and when an actor's file says how many of a sound there may be (+0x110) and as many are heard.
- **The end:** each says whether it ends with its action, or only as its entity goes. Another action begins (0x2D10BC), it is turned off, or is no longer the player's: the first kind (0x181B78). Deleted: both. Those with neither are heard to their end.
- **A stop after some seconds** (0x5933E0) without a fade is a stop at once: the original looks at the seconds only when there is a fade.

## Samus's sounds

- **A shot and a bomb** are sounded by her script: each gun has the name of a function in it (+0x3C), which is called after the shot (0x20F0F0) and told whether it was a charged one. A bomb's own script hears that it goes off.
- **Missiles readied and put away**, and the ball's Power Bombs (the end of 0x2AB228), in the step that reads the button, also with none left: her script hears `OnMissileOpen` or `OnMissileClose` and plays one of three or two sounds at 0.2, the ball's hears `OnBombWeaponChanged` and plays one at 0.3, for both. Nothing is heard while the picture fades. When the ball used them, her own gun tells of its change only as she stands again, so the closing is heard once then. Through a scene her gun doesn't step: with R held it closes as the scene ends, and opens two steps later.
- **The charge** has a file of its own (+0x159C of the gun), which begins low and quiet as she starts to charge. It rises to half its loudness and to its own pitch within about a second, and then stays at a quarter (0x2AC8D4).
- **The ball** has four that go on: rolling, held by the Spider Ball, sliding on oil, and moving there against it. Each is louder and higher as it goes on rolling, up to 0.4 and 1.1, and goes again within a quarter of a second once it is slower than half its speed (0x33F990, 0x1F2EC4).
- **By chance:** where there are two or more of a sound, one is drawn from the game's shared random sequence.

## Shots that hit

The gun that fired a shot is told where it ends, by one of four functions of its table (`src/game/combat/gun_sounds.cpp`): at a wall or a block (+0x74), on someone whom it hurts (+0x78), on someone who keeps it off (+0x7C), and on what
can't be hurt (+0x80). Each begins one sound of a few, drawn by chance, at that place. The last of three is a little higher.

| | a wall | it hurts | it does no harm |
|---|---|---|---|
| the power beam | the wall's | the creature's | the shield's |
| the ice beam | ice | ice | ice |
| the wave beam | none | flesh, whatever it is | the shield's |
| the plasma and the spazer beam | none | the creature's | the shield's |
| missiles | a burst | a burst | a dull knock, heard from farther off |

- **The three beams that go through walls** are silent there, as long as the rule for blocks is the usual one, by which beams don't uncover them ([blocks.md](blocks.md)).
- **The creature's** and **the shield's** are named by the creature's settings (+0x48, +0x4C of their table), which are given the shot's kinds. All 46 classes of creatures have one of four pairs: most have flesh (0x5BA5E8, 0x5BA7B0); the machines,
  the gunzoo and the wallfires have metal (0x5C28D0); the blob thrower (0x5C89BC, 0x5C8AD4) and the blocking plant (0x5CA5CC, 0x5CA6F4) have flesh as well, and another sound for shots of the Beam Burst that their shield
  keeps off. A door and a door's shield sound as shields do (0x5B00E0, 0x5BF49C); other things don't.
- **After a hit that hurt,** what is kept off within the next 0.7 seconds is heard at a fifth (`fTimeHitMissedModifierDuration`, `fVolumeHitMissedModifier`). Only beams note the time.
- **The Beam Burst's shots** have five sounds of their own for walls and for whom they hurt (0x254360).
- **A missile that is kept off** knocks twice in the same step: as it begins to bounce (0x2F43F0) and as the gun hears of it (0x36C5AC).

## What the code asks for besides

Most of what creatures and things sound like is in their actions. These ask in their code:

- **Who is hurt:** by spikes, one of two sounds of pain (0x2C19B8). The same function tells the scripts of a hit, of fire at most once a second.
- **An alarm on Samus** while a tsumuri's gas hurts her: as loud everywhere, and gone a tenth of a second after the next hit should have come (0x3BD0D0, 0x3BCF58). The gas itself hums, with numbers that its script may give (0x2E09AC).
- **Ice:** a loop in a creature's last second in it, and one of two as it breaks (0x2EFB20, [freezing.md](freezing.md)); on an Alpha a loop for as long as it is frozen, while its own goes slower (0x30A1B4, 0x309F34).
- **A boss that a missile hits** cries out a tenth of a second later: by a chance of its settings, one of two (0x2E97EC, in 0x2E941C; [alpha.md](alpha.md)).
- **Blocks,** as they break, one of four, and as they come back, one of two (0x180FC4). Every second one is a little higher.
- **Doors** with fire about them, open and shut each their own; a shot that opens nothing; a shield's hum, by its color (0x32EDA0, 0x32F580, 0x3C6664).
- **What she uses:** the ship, a save station, the places that fill her up, a Teleport Station as it is found, the seal and its pool ([smart-objects.md](smart-objects.md), [seal.md](seal.md)). A sound that goes on begins only if it isn't heard yet, and ends with the use.
- **What lies there to take:** an item hums (0x346F48). A drop is heard as it is taken, unless one before it still is (0x14DADC), and all that fly to her share one hum. Its loudness is 0.2, or how long her beam has charged, and it is higher by as much (0x14DC4C).
- **The Scan Pulse:** charging, breaking off, and a hum while the blocks are shown, which goes quiet with them (0x38DCFC, 0x38E030, 0x38EE3C).
- **Her laser,** as it finds someone, and again every 0.43 seconds while it does (0x29F608).

## The wallfires' sounds

- **By their actions:** opening, closing, the start of the flame, the flame itself, and two for the end.
- **By code:** one of two when someone runs into one (0x320AC0). A shield hums while it is hot, louder with its heat, and another sound is heard as it is hot through (0x396750, 0x396A24).

## Groups

Every sound is of one of six groups. What each may do is set in 0x1275C8:

| group | what | loudest | seconds between two | streams at once |
|---|---|---|---|---|
| 0 | effects | 0.6 | 0 | 1 |
| 1 | music | 1 | 0 | 4 |
| 2 | the voice of a caption, where it isn't a stream (0x37FB14) | 1 | 0 | 1 |
| 3 | nobody found | 0.6 | 10 | 0 |
| 4 | the menus' and the lower screen's | 1 | 0 | 0 |
| 5 | a level's surroundings | 1 | 0 | 2 |

A group's volume moves to another over time (0x597A60); so that music can hold back the surroundings, each piece says how loud group 5 is
under it. A group can be paused, made silent, or put behind a low-pass (0x51D388, 0x19BC80, 0x51D560). The master volume is at most
0.95 (0x59ACA8, 0x51D37C).

### Under water

The low-pass (0x51D560) is over the effects and a level's surroundings, groups 0 and 5 (+0x1EF4, set in 0x51CE14); not over the music, the menus or a caption's voice. It is one filter of one pole, the same for each of their voices, and has one frequency: 16,000 hertz and above is none.

- **Water and lava** ask for it ([triggers.md](triggers.md), "How it sounds"): down to 1,550 and 1,900 hertz, and up again, in even steps within 0.2 seconds, which are six of the game's.
- **It ends** as Samus comes out, also by going to another level, whose end has her leave every trigger; and at once as all but her goes in her death (0x250164). A pause leaves it as it is.
- **Nothing else asks.** The scripts' `SetLowPassFilterCutOff` (0x23D0BC) is called only by a menu for developers.

### How loud the player wants it

**The original has no such option.** Neither of its options screens has one: the pause menu's has four buttons, and a file's at the title two to four others ([menus.md](menus.md)), and none of the game's texts has the word. There is a rest of one: 0x27179C takes a volume from 1 to 10 out of the settings
in the profile, 10 without one, and makes (it - 1) / 10 the master volume. Nothing was found that writes that number, and only a script's function that begins a demo, which nothing was found to call, asks for it. A script can set the master volume as well (0x22E67C).

**Ours has three numbers** ([loudness_page.h](../src/upgrades/loudness_page.h)), from 0 to 100: for all, for the music, which is group 1, and for the effects, which are the five other groups, the voice and the surroundings with them. They are factors on top of what the game sets: the one for
all on the master volume, the two others on the volume of the groups. So 100 is the game's own sound to the bit, 50 is half of a sample's height, and nothing that the game reads back changes.

Y, to which the original's pause menu doesn't answer (its vtable 0x6E4C98 has the empty function there), opens a small page in the pause menu's options, and a line under the four buttons says so: up and down choose, left and right change by 5, B closes. Its last line is how the gift bags are had ([gift-bags.md](gift-bags.md), "The setting"). What is set counts at once and is heard, though the game stands still: the music goes on, and each
change of a number makes a menu's sound. As the page closes, the three go into `settings.toml` ([config.md](config.md)). At the title it is the same in the options of a file
([menus.md](menus.md), "The options of a file").

## Streams and music

A stream is a loose `.bcwav`, read from the cartridge while it plays: four at once (0x59C bytes each in the sound object), each with two
voices of the highest priority, one for each side, and for each side four buffers of 0x4000 bytes (0x598F84, 0x599A90). What the game asks of one is
queued: open, start, stop, pause, go on (0x597A60). It fades by itself in the same function, and one that has faded out ends.

**In ours** (`stream_player`) all of that is done on the frame it is asked for, before the frame is mixed, by the game's one thread:

- **No thread reads.** The file is there as a whole when it begins, and a buffer is given to a voice as it gets free, four at once. The original asks its threads for the next one after each that is over.
- **Asking** takes effect at the next frame of the DSP's, in the order asked; while its group has none free, one more begins only in the place of the softest that is fading to silence.
- **A loop** goes back to the file's loop point behind the last whole 32 samples (0x599A90 cuts each buffer to them): up to 31 samples before the end are never heard, 15 of them with the title's music.
  The decoder goes on with its last two samples there, not with those that the file names. Both are the original's.
- **Measured** (`music_loop`), on the title's music as it is mixed, 152.7 seconds and 4 more behind the seam: what is heard behind it is what was heard behind the loop point the first time, each sample the same;
  the largest step at the seam is 3,608, and 4,572 within a second of it; no sample is silent. All 47 pieces that repeat were measured: at most 629 off in the first 0.06 seconds, less than 1 on average, no gap, no step above the music's own.
- **When the level's sounds are held or let go on** (0x16CBF4) nothing happens in ours: that opens and closes the 3DS's four streams, which are always open here.

## The music's keeper

An object of 0x4F0 bytes (0x15454C), which has two places, for the music and for the surroundings:

- `.bmdefs` (0x129034) names the pieces: for each a file, volume, where it loops, fades in and out, and how loud group 5 is under it. A second list has
  the pieces of fights, below.
- **What comes next** is a list for each place, by importance, 0 to 9 (0x1E7F4C, 0x1B57D4): a piece that matters less waits until the other is over, and may go on where it was (0x1E8140).
  An area's music is 4, a new ability's and a script's 8, a loading screen's 9.
- **Stopping** goes by importance (0x172CA4).
- **While a level loads** (0x156524) only a piece of importance 9 begins, or one that isn't held by that; the others wait for it. What was asked for meanwhile begins once loading is over.
- A level's surroundings have files of their own: `.bmsev`, `.bmses` (0x1644F4, 0x1657E0); its music has `.bmsem`, below.

### What goes on

Two machines, one inside the other, both parts of the keeper (`MusicStates`). The outer one has the game's mode, which each mode sets as it begins (0x57AEF4, 0x159934). Play sets it again as a menu closes (0x251778). In play the inner one is at one of three (0x17CE24): RELAX, COMBAT and DEATH, the scripts' names. The death is a boss's, not Samus's.

- **Asking** (0x57A988) takes effect after half a second of play, if nothing else is asked for before. Outside of play it is refused. So it is while what goes on is kept (+0x44), as after a boss's death until Samus has its DNA and the camera is back. What was asked for is forgotten once another state is there (0x5E3B90).
- **COMBAT** is asked for as a boss's camera comes (0x2D2D9C). RELAX is, if a fight's music is on, as that camera goes or ends (0x2D2ED4); after the DNA; at a checkpoint; and as a level begins (0x1544DC). DEATH as a boss dies (0x2E9274). The machine that chases Samus in Area 4 has no such camera and asks by itself (0x418A48, 0x4188DC; 0x4187F4 is the same beginning, which nobody calls): [area4.md](area4.md), "How the chase works". The Diggernaut of Area 7 is a boss like the others, but its music comes with its scene already, by that action ([diggernaut.md](diggernaut.md)). Scripts can ask for each (`SetInGameMusicState`), and so can an action (232).
- **Which piece** (0x5DFF10): each row of the second list in `.bmdefs` names a kind of boss, a level, the group that made the boss, and the state. One row for just this level or group counts before one for any. The kinds of Gammas count as one kind, and so do those of Zetas and Omegas (0x26DAE0). A row without a piece leaves the level's own playing.
- **It plays by importance 7** (0x57C028), and the level's own waits under it. As the state goes, the piece fades by the time that its row has for the state that follows (0x57C184), and what waited goes on where it was.
- **When the piece of a death or a fight is over** RELAX comes half a second later. COMBAT without anyone to fight goes to RELAX at once (0x57C52C).
- While Samus's own end goes on, the time until what was asked for stands still.

### A level's own music

A level's `.bmsem` (0x164B60) has it by kind, setup and sub-area; only the kind "default" is ever asked for. The level is told each time that Samus is in another sub-area or that this one gets another setup ([sub-areas.md](sub-areas.md)).

- **Chosen** (0x1646B0) is the row of the setup, else of "Default", and in it that of the sub-area, else "default". Then its piece is asked for by importance 3. When that plays already it goes on without a break. A row without a piece ends the music.
- **On the dark way** to another area the level's own ends at once, unless it is the same there (in 0x15E008).
- **Begun again** (0x365CF4): at the end of an elevator's ride and of a save station's use after Continue, and by the action 236. That ends a stream that something else began.
- **Held** (0x365BCC): what is chosen then waits until it is let go. An action (233) and a script (`SetSubAreaEnvironmentLocked`) do that. Both have a switch each for the look and the sounds of the surroundings too; that for the look ours doesn't have.

### The tune of her arrival

After "Continue" at the title a tune plays as Samus comes out of the save station or the ship (`OnLevelChangeUse` in the scripts of both, by `PlayMusicStream`). As long as it does, all effects are silent (`Game.SetSFXMuted`, 0x2283CC). At its end, or
after ten seconds at most, `OnLevelChangeUseEnd` lets them be heard again. The pause menu can't be opened meanwhile. The loading of a level has all groups heard again as well, so nothing stays silent when the save is loaded in the middle of the tune or the
game is left for the title and gone on with. After a death or a loaded checkpoint there is no tune. Tests: `music_functions` against the original, `arrival_tune_in_play` in the game itself.

### The surroundings

Wind, water, bugs, machines: one long file for each place, over and over, in group 5. A level's `.bmses` (0x1657E0) has a list of them. Each has a name, a file or none, how long it takes to come and to go, a wait before it, how loud it is, and
which reverb the place has. It may say some of that otherwise for when it comes after a certain other one; a number below 0 there is its usual one.

- **Chosen** (0x16477C) is the one that the sub-area's setup names, each time that Samus is in another sub-area or that this one gets another setup. For a name that isn't in the list there is none.
- **It changes** (0x186C64) while both are heard: the one before goes in its own time, the new one comes in its own. With the same file it goes on, and only moves to its new loudness.
- **How loud it is under music** each piece of music says: the volume of group 5, as above.
- **Begun again** (0x1BCEF0) by the action 237, by a script, and as a file is chosen in the menu, where it may be the level of the game before.
- **Ended** (0x1BCF10) with Samus: her end lets all streams go, and the questions after it stop this one at once. A script can end it, too. It stays the chosen one.
- **Held** (0x365BCC), as the level's music is. **Off** (0x365CA4): it ends, and none begins until they are on again; then the chosen one does.
- As another level is read it goes within a second (in 0x14B4CC).

| function of the scripts | native | what it does |
|---|---|---|
| `PlayCurrentEnvironmentSound`, `StopEnvironmentSound` | 0x240DC4, 0x2379C4 | begins again; ends, in its own time |
| `EnableEnvironmentSounds`, `IsEnvironmentSoundEnabled` | 0x23D9C4, 0x23F3C0 | off and on |
| `PauseEnvironment`, `SetEnvironmentVolume` | 0x22FCC0, 0x23784C | group 5 stands still or goes on; goes to a share of its loudness in a quarter of a second |

**Left out:** the reverb of a place (0x1B1A58), and the scripts' switch for it (`EnableEnvironmentSoundEffects`, 0x243C04). On the cartridge every place of every level says that it has none.

### Who asks

**In ours:** what goes on and the level itself, as above; the title, the files and the staff's list; the scripts' functions (below); a level's areas; the messages about what is new, and the arrival at a save station; Samus's end; the seal that has all its DNA.
It ends as a game is begun, copied, left or begun again, as a level loads, and as she leaves by an elevator or a Teleport Station.
A cutscene's are 67, 68, 82, 244 and 245: [cutscenes.md](cutscenes.md#what-is-heard).

| function of the scripts | native | what it does |
|---|---|---|
| `PlayMusic`, `PlayMusicFromLoopStart`, `PlayMusicFromSecond` | 0x224E10, 0x23CDEC, 0x235F40 | a piece by its name: whether the one before may go on later, whether they cross, whether it plays while music is held, how much it matters (8) |
| `PlayLoadingMusic`, `PlayCustomMusic` | 0x22FDDC, 0x22DC04 | a piece for loading, by 9; one with its own fades |
| `PlayMusicStream`, `PlayStream`, `PlayLoadingStream` | 0x22DF04, 0x226BDC, 0x232CD0 | a file |
| `StopMusic`, `StopMusicWithFade` | 0x224FAC, 0x233350 | what is of an importance, or all. The second always stops all, as its slip has it |
| `StopStream`, `StopStreamSound`, `FadeOutStream`, `FadeOutStreamSound` | 0x226E28, 0x22B988 | all streams of music |
| `SetMusicVolume`, `EnableMusic`, `IsMusicEnabled`, `IsMusicPlaying` | 0x22D1B4, 0x227958, 0x22C7A4, 0x22C7F0 | |
| `PlayMusicStreamOnSaveStation` | 0x2431F4 | a file; as it is over Samus can be steered again (0x23DEF0) |
| `SetInGameMusicState` | 0x23630C | RELAX, DEATH or COMBAT, and whether that is kept |
| `SetCameraEnemy` | 0x22CF94 | which kind of boss is fought (0x26DAE0). Its name says otherwise, but only the music was found to ask for it |
| `SetSubAreaEnvironmentLocked`, `PlayCurrentEnvironmentMusic` | 0x242588, 0x240D84 | the level's own is held; it begins again |
| `SetLoadingScreen` | 0x23036C | music is held as while a level loads. Left out: the menus are told (0x449BE8) |

**How loud music and effects are together.** A minute of the first level with Samus's shots, a missile and a bomb: alone, 1 sample goes past 16 bits. Under the first level's piece 4 do, under three louder ones 60 to 96 of nearly four million,
nearly all as a charged shot or a bomb goes off (`MSR_MUSIC=<piece>`, below). What keeps them low in the original is there: effects are at most 0.6 and most pieces 0.6 to 0.9 as loud as their files, everything at most 0.95 of that.
What still goes past is bent below the limit, by the DSP and by ours (above); those counts are from before ours did. Whether it does so on a 3DS as often depends on the rear, above.

## The files

| kind | how many | read by |
|---|---|---|
| `.bcwav`, effects in packs | 1,054 different ones, 13 MB, 23 minutes; some in several packs | 0x1ADEF4 |
| `.bcwav`, loose, for streams | 148, 220 MB, 98 minutes, all stereo | 0x59A350, 0x599A90 |
| `.bmsnd` | 20 | 0x168444, ported |
| `.bmsev`, `.bmses`, `.bmsem` | 19, 18, 17 | above |
| `.bmdefs`, `.blsnd` | 1 each | 0x129034, 0x51D8DC |

**A `.bcwav`** starts with "CWAV". The word at 0x18 leads to its INFO and that at 0x24 to its DATA. Behind INFO's first 8 bytes (0x1C93D0): the
format, whether it loops (a byte each), at 4 the rate, at 8 the loop's first sample, at 0xC the end, at 0x14 the number of channels and from
0x18 eight bytes for each, whose second word leads to the channel from 0x14. There, at 4, is where in DATA its samples start (0x1C93F4), and at 0xC
where its ADPCM numbers are (0x1E29BC): 16 coefficients, then the state (header, two samples) before the first sample and before the
loop's. All on the cartridge are ADPCM. 46 streams loop but just one effect: other effects that go on are begun again.

## What the original does at the same time

Six threads, with two locks: one keeps nn::snd's beat (0x59B9F8), one steps the streams on each frame of the DSP's (0x59BB00), four read the
streams' files (0x59BA84). Ours needs none of them.

## Mixing in the step

After each step of the game, 30 in a second, ours mixes as many of the DSP's frames as it takes to have **70 ms ready** (`[sound] ahead` in the
settings), and never more. Without a device, as in tests, it mixes as much as a step lasts, so tests hear the same every time.

- **Why 70:** a step comes every 33 ms, the device takes about 11 ms at a time, and what is left, 26 ms, is how late a step may be: more than one picture of a 60 Hz screen. With a made-up device it runs dry when every step lasts 31 ms longer, not at 30.
- **What it costs:** 16 voices, all with ADPCM and the filter, take 0.35 ms of a step's 33 on an M-series Mac (`step_sound` prints it).
- **A step that takes longer,** as when a level loads: what was ready is heard to its end, then the last sample goes down to silence in 5 ms, so it doesn't click. The step after
  it mixes 70 ms again and no more. So nothing piles up, and each sound goes on where it stopped.
- **While the game stands still** under the whole map or the page of the controls, the sound goes in 5 ms and comes back in 5 ms, where it was. Music too, as those pages are ours; under the game's own pause menu it plays on.
- **While a level loads** nothing is mixed. Measured on an M-series Mac with other work on it, without a window and with the files in memory already: at the longest 35 ms for the first level of a new game, 28 for Area 1 by the elevator or
  a Teleport Station, 21 after Continue. That is less than the 70 ms that are ready, so music doesn't stop. The longest single piece of loading took 13 ms. Not measured: a slower machine or disk, and the first picture of a level, whose textures go to the graphics card.
- **The device** is SDL's for playing, and SDL follows when the player chooses another. Only the game in its window opens one. Without any the log says so once and the game goes on.

## How much there is

Bytes of the original's functions that aren't ported, each counted once, at the first row that reaches it. Reached means called directly; calls through
tables aren't followed, and what all of the game shares is in it where nobody ported it yet.

| part | bytes |
|---|---|
| effects: asking, handles, voices, their step | 10,836 |
| effects' files and limits | 6,116 |
| starting, ending, output mode, threads | 16,628, much of it the 3DS's own and not needed |
| streams | 7,936 |
| the music's keeper | 20,134 |
| `.bmdefs`, and scripts that change it | 7,180 |
| a level's surroundings | 14,552 |
| `CAudioComponent` | 9,628 |
| the reverb's settings | 3,112 |
| nn::snd and the DSP's service, whose place the mixer takes | 27,152 |

## Not here yet

- **The delay and the reverb.** A bus has no effects, only its callback. The game has four presets of a reverb (0x1F3F28, 0x5978E0), which triggers, a level's surroundings and scripts can choose (0x1B1A58, 0x1E9D1C), each for the effects alone. But no trigger and none of the surroundings on the cartridge asks for one: each that changes them turns it off (0x1CFED0),
  as does the end after Samus's death (0x250170). Of the scripts only a menu for developers chooses one. So none is ever heard, not even before the first level: what could turn the first preset on by itself (0x5994D8) is called only as one of the 11 numbers of the class `Reverb` is set (0x5E8998 and its neighbors), and does nothing until the class is marked as ready (+0x08).
  The game's start gives the numbers their defaults before that mark (0x133C60, 0x133CF0), and the cartridge's file, read after it, has none of the 11. What is left are the developers' settings file and menu. What a reverb does to the samples is the DSP's.
- The voice with its text that a cutscene ends with. Nothing begins one.

## Tests

- `mixer`: the rules, on samples worked out by hand.
- `step_sound`: by a made-up device, how much each step mixes, the long step and the standing still; and how long mixing takes.
- `sound_output`: SDL's dummy device, which plays nothing, and no device at all.
- `pause_in_play` sets how loud all, music and effects are on the page for it: what the groups have then, that it is heard meanwhile, and silence at 0. That 100 changes nothing is in `sound_player` and `music`, which compare with the original.
- `heard_in_play`: the game from its start, without a device: the music of the title and of the files, and the buttons in the mixed samples, for which the music is turned off. With `MSR_WAV=<file>` they are written there. It takes what is pressed and how
  many steps, too: `heard_in_play_probe 40:a,70:a 120`.
- `samus_heard_in_play`: the first level, without a device: Samus's shot and the door that keeps it off, a missile that bursts, her jump, the ball as it rolls and jumps, and a bomb. The music and the surroundings are turned off for it. With `MSR_WAV=<file>` a minute of it is written there, and with `MSR_MUSIC=<piece>` that one plays meanwhile.
- `missiles_heard_in_play`: her missiles readied and put away, also with none left, the ball's Power Bombs, a scene with R held and another level loaded: each sound's name, loudness and step, and that none is asked for twice.
- `under_water_in_play`: the first two levels, without a device: Samus in a pool, the ball in shallow water, lava, the pause menu, another level and her end, and which voices have the low-pass in each. With `MSR_TRACE=1` each step is told.
- `music`: 14,000 drawn calls to the original's streams and keeper and to ours: drawn files and a drawn `.bmdefs`; begun, faded, paused, held, ended, frames and steps. After each, all that either keeps is
  compared, and of each buffer its samples and what the decoder begins with. So is what goes on: modes, states, drawn bosses, groups and levels, and loading. Left out: the threads, which are woken by hand.
- `level_music`: 7,000 more on both with a drawn `.bmsem`: chosen, held, begun again, ended on the dark way, fights, levels loaded. In between the surroundings, from a drawn `.bmses`: chosen, one after another, held, begun again, ended, off and on.
- `surroundings_in_play`, `surroundings_of_area1_in_play`, `surroundings_of_area2_in_play`: those levels, without a device. Samus is put at 13 places one after another; at each the file that the level names for it is open, alone after both were. With `MSR_TRACE=1` each change is told.
- `level_music_in_play`: a new game's first level, without a device: which files are open there, across an area's border, as the first Alpha is shown, fought and dies, and after it.
- `music_loop`: the title's music from the player's dump past its loop, as measured above; `music_loop_probe <piece> ...` for others.
- `music_functions`: what the scripts' functions tell the keeper, the streams and the level's music, 700 drawn scripts.
- `gun_sounds`: 6,000 drawn hits of the seven guns, on nobody, on creatures of each class, on doors and other things: what each side asks for. That the gun hears of each hit, and where, is in `shots`, `shots_hurt`, `shots_into_blocks`, `missiles_among_shapes`, `missiles_hurt` and `missiles_into_blocks`.
- What the rest asks for is compared by the test of each: file, loudness, distances, pitch and whether it goes on (`tests/world/sounds_noted.py`). So for Samus and the ball in `ball_rolls`, `spider_ball`, `moves_in_water` and those of `samus_walks.py`, where the four that go on as it rolls aren't.
- `audio_component`: 10,000 drawn calls of an entity's part, on the original's whole player.
- `sound_player`: 6,000 drawn calls to the original's whole player and to ours: effects loaded, begun, moved, faded, ended and unloaded, groups, the ear, steps.
  After each, all that either keeps is compared, and what each voice was told: its state, volume, sides, pitch and filter. How far a voice has played, the
  original is told as our mixer has it.
- `wave_files`: drawn files are read by the original's nn::snd and by ours. Compared are every number, and the buffers that a voice is given.
  Then our mixer plays them, and each sample is compared with the format's rule. Damaged files are given to ours only.
- `wave_files_real`: the same reading for all 1,202 files of the player's dump, and the loops' check of the decoder.

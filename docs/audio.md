# Sound

What plays the game's sound on a PC. So far that is the mixer alone: it makes samples in a buffer, and nothing calls it yet. No
sound device is opened.

| file | what |
|---|---|
| `src/platform/audio/adpcm` | one sample of DSP-ADPCM, the 3DS's 4-bit format |
| `src/platform/audio/mixer` | the 3DS's sound processor (the DSP) done on the CPU: 24 voices, filters, the main mix, two aux buses |

**Where it comes from:** the A Link Between Worlds rebuild, by the same author, MIT. The mixer's interface, the order of a frame's steps
and several rules go back to [albw-native](https://github.com/spacestate1/albw-native)'s mixer, from when that was MIT (THIRD-PARTY.md).
The rebuild's docs give each rule's source, as the table repeats; the rows that name albw-native were compared with its code. **Whether Samus Returns' code says the same isn't checked yet**; that belongs to the port of its nn::snd calls.

## The rules

"That game" is A Link Between Worlds' own code, as that rebuild's docs say; it wasn't looked at again for this.
"albw-native" is a choice that its mixer made and ours follows: how the 3DS does it isn't in the game.

| rule | value | from |
|---|---|---|
| the rate | 268,111,856 / 8192 = 32,728.498 stereo samples a second | the 3DS's clock |
| a frame | 160 stereo samples | the 3DS's sound processor, as albw-native and the emulator Azahar have it |
| voices | 24; a new one takes the lowest priority's place, the oldest of its equals, unless that is above it or the highest | that game |
| ADPCM | `((code << (11 + scale)) + 0x400 + c1 y1 + c2 y2) >> 11`, wrapping in 32 bits, then held to 16 | that game |
| gains | 12: front left, front right, rear left, rear right, for the main mix, aux A and aux B | that game |
| the one-pole filter | `y = b0 x + a1 y1`, Q15 | that game |
| the biquad | `y = b0 x + b1 x1 + b2 x2 + a1 y1 + a2 y2`, Q14 | that game |
| the order | between samples, the one-pole filter, the biquad, the volume | albw-native. Azahar has the biquad first since December 2026: not checked on a 3DS |
| speed | rate / 32,728.498 x pitch, at most 64 | albw-native |
| a voice's queue | at most 64 buffers; one more, or an empty one, is done at once | albw-native |
| stereo | a PCM voice plays the average of each pair | albw-native |
| stereo ADPCM | silent | that rebuild's choice |
| Play and Done | when the place played reaches a buffer's first sample, and when it has passed the last | that rebuild's choice |
| between samples | none, linear, or a Catmull-Rom cubic for the DSP's own filter, which isn't used here | albw-native |
| arithmetic | floating point; whole numbers on the buses and at the end | albw-native |
| the rear | joins its side of the stereo output in full | albw-native |
| a bus | its callback, then back into the main mix at its volume; without one it carries nothing | albw-native |

A volume that isn't a finite number counts as 0. A sum past 16 bits is held there, and one that is no number is silence.

A callback runs inside the call that caused it. It may queue a buffer; it may not make, stop or free a voice.

## Not here yet

- **The delay and the reverb.** A bus has no effects, only its callback.
- The game's own calls that feed the voices, its sound files, and the output to a device.

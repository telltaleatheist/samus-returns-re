# Sound

What plays the game's sound on a PC. So far that is the mixer alone: it makes samples in a buffer, and nothing calls it yet. No
sound device is opened.

| file | what |
|---|---|
| `src/platform/audio/adpcm` | one sample of DSP-ADPCM, the 3DS's 4-bit format |
| `src/platform/audio/mixer` | the 3DS's sound processor (the DSP) done on the CPU: 24 voices, filters, the main mix, two aux buses |

**Where it comes from:** the A Link Between Worlds rebuild, by the same author, MIT (THIRD-PARTY.md). Its docs give each rule's source, as the
table repeats. **Whether Samus Returns' code says the same isn't checked yet**; that belongs to the port of its nn::snd calls.

## The rules

"That game" is A Link Between Worlds' own code, as that rebuild's docs say; it wasn't looked at again for this.

| rule | value | from |
|---|---|---|
| the rate | 268,111,856 / 8192 = 32,728.498 stereo samples a second | the 3DS's clock |
| a frame | 160 stereo samples | source not checked |
| voices | 24; a new one takes the lowest priority's place, the oldest of its equals, unless that is above it or the highest | that game |
| ADPCM | `((code << (11 + scale)) + 0x400 + c1 y1 + c2 y2) >> 11`, wrapping in 32 bits, then held to 16 | that game |
| gains | 12: front left, front right, rear left, rear right, for the main mix, aux A and aux B | that game |
| the one-pole filter | `y = b0 x + a1 y1`, Q15 | that game |
| the biquad | `y = b0 x + b1 x1 + b2 x2 + a1 y1 + a2 y2`, Q14 | that game |
| speed | rate / 32,728.498 x pitch, at most 64 | the mixer's choice |
| between samples | none, linear, or a Catmull-Rom cubic for the DSP's own filter, which isn't known | the mixer's choice |
| arithmetic | floating point; whole numbers on the buses and at the end | the mixer's choice |
| the rear | joins its side of the stereo output in full | the mixer's choice |
| a bus | its callback, then back into the main mix at its volume; without one it carries nothing | the mixer's choice |

A volume that isn't a finite number counts as 0. A sum past 16 bits is held there, and one that is no number is silence.

A callback runs inside the call that caused it. It may queue a buffer; it may not make, stop or free a voice.

## Not here yet

- **The delay and the reverb.** A bus has no effects, only its callback.
- The game's own calls that feed the voices, its sound files, and the output to a device.

# The whole game in one go

From "New game" at the title to the credits and back to the title, by a gamepad's buttons alone, with nothing given and nothing set on the way. Each area has a page of its own, [area1.md](area1.md) to [area10.md](area10.md); the Queen's is [queen.md](queen.md), Ridley's [ridley.md](ridley.md).

**Played** (2026-12-31): it can be done. No place was found where the game stops. Samus beat all 50 Metroids, the Diggernaut, the Queen and Ridley, and the Baby came along. The credits give 4:39:11 as her time.

## How it was played

- **In 54 pieces**, 624,340 steps together. Each after the first begins at the title with "Continue", goes on from the save that the piece before it left, and ends at a save station; the last one ends at the title. So the game was left and begun again 53 times. The number 49 isn't used.
- **The buttons are known, step by step.** Every piece was played once more from its save with the same buttons, and ended with the same items, energy and time. In piece 3 only the order of the gift bags differed, which is drawn by chance. Piece 14 ended 32 steps earlier than first noted, and has done so each time since.
- **A program looked for the way.** It tried steps, jumps and fights from kept moments of the game and went on from those that went well. In the long fights simple rules chose the buttons. What was lost in the search isn't in the pieces, so they say **nothing about how hard the game is for a person**.
- **The program changed meanwhile.** The pieces were played on four states of it: 1 to 29, 30 to 42, 43 to 50 and 51 to 55. An older piece may end differently on a newer state.

## What she had, and when

Only the saves after which something is new. Percent is what the title shows for the file: it went up with each tank and with no ability. The last column counts the gift bags that had come by then.

| piece | what it brought | time | Metroids | DNA carried | energy at most | missiles at most | percent | bags |
|---|---|---|---|---|---|---|---|---|
| 1 | the surface and Area 1, down to Area 2 | 0:24:11 | 5 | 0 | 199 | 30 | 2.0 | 0 |
| 13 | the seal; Area 3 | 1:02:41 | 13 | 0 | 199 | 30 | 2.0 | 2 |
| 15 | a missile tank | 1:23:34 | 16 | 3 | 199 | 33 | 2.7 | 2 |
| 23 | the seal; Area 4 | 2:12:20 | 23 | 0 | 199 | 33 | 2.7 | 4 |
| 24 | the Spazer Beam | 2:20:53 | 24 | 1 | 199 | 33 | 2.7 | 4 |
| 25 | an energy tank | 2:24:51 | 24 | 0 | 299 | 33 | 3.3 | 4 |
| 26 | the chase, the Space Jump | 2:28:53 | 24 | 0 | 299 | 33 | 3.3 | 4 |
| 27 | the Super Missile | 2:35:03 | 25 | 1 | 299 | 33 | 3.3 | 5 |
| 29 | down to Area 6 | 2:44:00 | 27 | 0 | 299 | 33 | 3.3 | 5 |
| 30 | the Phase Drift | 2:48:09 | 28 | 1 | 299 | 33 | 3.3 | 5 |
| 31 | the Plasma Beam | 2:53:16 | 28 | 1 | 299 | 33 | 3.3 | 5 |
| 33 | the Gravity Suit | 3:05:39 | 31 | 4 | 299 | 33 | 3.3 | 6 |
| 34 | the Screw Attack | 3:11:32 | 32 | 5 | 299 | 33 | 3.3 | 6 |
| 36 | a missile tank | 3:18:49 | 33 | 6 | 299 | 36 | 4.0 | 6 |
| 38 | the seal; Area 7 | 3:26:48 | 34 | 0 | 299 | 36 | 4.0 | 6 |
| 41 | a missile tank, the first Omega, the seal | 3:43:28 | 36 | 0 | 299 | 39 | 4.7 | 7 |
| 43 | the Diggernaut, the Power Bomb; Area 9 | 3:57:51 | 36 | 0 | 299 | 39 | 4.7 | 7 |
| 48 | the seal; Area 10 | 4:17:27 | 39 | 0 | 299 | 39 | 4.7 | 8 |
| 52 | the ten larvae | 4:26:05 | 49 | 0 | 299 | 39 | 4.7 | 8 |
| 53 | the Queen, the Baby | 4:30:56 | 50 | 0 | 299 | 39 | 4.7 | 9 |
| 54 | the way to the surface | 4:34:10 | 50 | 0 | 299 | 39 | 4.7 | 9 |
| 55 | Ridley, the credits, the title | 4:39:12 | 50 | 0 | 299 | 39 | 4.7 | 9 |

She took seven tanks on the whole way, two of energy and five of missiles. It was enough for every fight.

## How long each part took

By the game's own clock, from the first save in one area to the first in the next.

| part | minutes |
|---|---|
| the surface and Area 1 | 24 |
| Area 2 | 38 |
| Area 3 | 70 |
| Area 4 | 32 |
| Area 6 | 43 |
| Area 7, with the Diggernaut | 31 |
| Area 9 | 20 |
| Area 10, with the Queen and the Baby | 13 |
| back to the surface | 3 |
| Ridley and the end | 5 |
| **all** | **279** |

Area 4 is the two levels `s040_area4` and `s050_area5`.

## The fights at the end

- **The Queen** was lost to a few times while the way was looked for, partly because of a badly built program. With that put right she died at the first try, with the rules of `tests/world/queen_player.h`, a little changed: the Ice Beam is in hand from the start, and she hangs elsewhere for the slow arc along the floor. Samus had 299 energy before and after.
- **Ridley** died at the first try with the rules of `tests/world/ridley_player.h`, which did without the Lightning Armor then. He hit her nine times for 50 each, and she had 249 of 299 energy and all her 39 missiles left.

## After the credits

The file at the title is one whose game was finished, with no Metroid left. Its time is that of the last save and not that of the credits, as the end itself isn't saved ([saves.md](saves.md)). "Continue" puts her at the last save station.

## The gift bags

They were won by playing (`play`), one for every half hour: nine in the whole game. The message about them comes on the surface, after the first Metroid.

## Not checked

- A person's hands on a real controller, and how hard it is.
- The whole game with one and the same state of the program.
- A hundred percent, and the corners that this way leaves out.
- Hard Mode and Fusion Mode.

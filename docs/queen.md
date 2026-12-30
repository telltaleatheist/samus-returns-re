# The Metroid Queen

The last Metroid, in `s100_area10` ([area10.md](area10.md), "The Queen"). `src/game/world/queen_ai.h`, over what bosses share ([alpha.md](alpha.md)).

So far there are her settings, her attacks as far as when each may come, and the order in which they follow each other. **Nothing of it shows in the game:** she still stands there and does nothing, as the game makes no AI for her while her states aren't ported. Nobody has played against her, so all below is read from the code and her files, and compared with the original only where "Tests" says so.

## Three stages

Which one she is in goes by the share of her life that is left. The two borders are tunable numbers, `stage_2_life_share` and `stage_3_life_share`, and the balance file sets them. A stage changes only which attacks can come, and how they follow each other.

## What hurts her

By her settings (0x5C2644) only these count at all: the Ice Beam, missiles, Super Missiles, the Beam Burst, and what the Spider Ball sets off, the last only on her head and her mouth. How much each counts is a tunable number of its own (0x31BA20), another one while she staggers and another while she is stunned. Bombs and Power Bombs have one each that is always the same. The rest is in [area10.md](area10.md) and isn't ported.

## Her attacks

She has fifteen, some of them in several kinds, so 25 in her settings (0x3EEFD4). Her file gives no list of them; the code makes them all.

She is either **at the back** of the room or **a step ahead**. Walking forward and the short assault bring her ahead, walking back brings her home, and she never goes two steps.

| | when it may come |
|---|---|
| crushing | Samus is below her, and not holding on with the Spider Ball under a ceiling or to a wall some way up. At the back only at some distance; once ahead, at any |
| the short assault | only from the back |
| walking forward | not right after she walked back. If Samus is as high as she is, only while the Spider Ball holds on to a wall or a ceiling |
| walking back | only from ahead |
| the shaking jump | while the Spider Ball holds on to something other than a floor, or in a Spin Jump; the kind for the ceiling only for the Spider Ball, and not at the far end of the room |
| the balls of plasma | while none of the last ones are there |
| the roar | while an arc is there, at any distance; else only if Samus is near |
| the arcs of plasma | only from the back |
| nothing | she waits for some seconds; it is over early if Samus was hit |

**An arc that comes alone goes to where Samus is.** Along the floor: not while the Spider Ball holds on to anything steeper. Along the ceiling: only to someone high up. Up or down the wall: only to a Spider Ball at the far wall, down for one low on it, up for one higher. From the ceiling to the wall: only to someone who has been in a Spin Jump for more than a second. The arcs that come as a part of something longer don't ask.

## How they follow each other

Unlike other creatures, she doesn't take the best of her attacks but **plays combos**, and those are written in a script of her own on the cartridge. As she is made the game calls `Queen.CreateComboTree` with her AI (0x319CC0), and the script makes a list of combos for each stage by `CreateCombo` (0x31965C) and `AddComboAttack` (0x319E48). A combo is a tree: a first attack, and after each one those that can follow, each with a chance.

**A new combo is drawn** (0x31BE2C) from those of her stage, each by its chance beside the others':

1. Its first attack has to be able to come now, by the table above and all that every attack asks. One that is marked for it needs a Power Bomb in Samus's store.
2. The same combo doesn't come twice in a row, unless it is marked as one that may, or nothing else is left. A combo or an attack can also name others that may not come after it; her script doesn't use that.
3. Combos that begin with the same kind of attack as one of her last ones are left out, from the latest back, as long as others are left. **That has a slip:** the original looks for each of the alike ones only at its own number among them, in the list of all. So one is left out only if all before it in the list are alike too; the others may come again. Those with "Abuse" in their names are never left out.

**Within a combo** the next is drawn in the same way from those that may follow and can come now. If none can, the combo is over, and she draws a new one the next time. A follow-up that only waits for no time at all is the same as none.

**"Over when Samus is hit":** many follow-ups are marked so. As one of those hits Samus, the combo ends with that attack and she draws anew, and waiting ends at once. If the script gives an attack a shortest and a longest pause, she waits for a time between them after it (0x3197DC); hers has none.

**What her script makes of that**, in words; the numbers are on the cartridge:

- **Whoever stands too near is hit.** The two "Abuse" combos, the assault and the crushing for someone nearer than those begin at, have a chance so much larger than all others that one of them nearly always comes.
- **After walking forward she nearly always crushes**, if Samus is where that can hit; otherwise she may jump and then crush.
- **In the first stage** the arcs come one at a time, now and then two after each other.
- **In the second** the balls come too, with an arc after them and then a jump or a second arc, and an arc down the wall with the roar after it. That last one has the largest chance of them.
- **In the third** the balls come most of the time, and one of four things after them: an arc down the wall and the roar, an arc that takes the floor away and one along the ceiling, an arc that takes the ceiling away and a slow one along the floor, or the jump that shakes someone off the ceiling. The third of those only if Samus has a Power Bomb.

## The camera

It looks further ahead of her while arcs are there and comes back when they are gone, at the same speed both ways (in 0x31DF5C). Her settings have a speed of its own for the way back, which nothing reads. The box of the fight is from her place at the top of her to so far ahead (0x5C2700).

## Not ported

Her states and all that hangs on them, what the attacks do, and `ResetTileGroup` (0x31A518), by which her script puts blocks of the room back. The pieces with their sizes are in [area10.md](area10.md), "What is missing".

## Tests

- `queen_combos`: her script and 60 made up on the spot run in the original and in ours, and make the same trees; then drawn requests choose, end, give up, hit Samus and pass time, and both have to be at the same attack with the same time left and have drawn as many random numbers.
- `queen_attacks`: the list of attacks, when each may come and what it does as it begins, by drawn places, movements and touches; the camera, the stages, what hurts her.
- `actor_files`: her settings from the player's file. `shipped_values`: her tunable numbers.

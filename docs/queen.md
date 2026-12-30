# The Metroid Queen

The last Metroid, in `s100_area10` ([area10.md](area10.md), "The Queen"). `src/game/world/queen_ai.h`, over what bosses share ([alpha.md](alpha.md)).

**In the game** she comes with her scene, walks, plays her combos, is hurt, staggers and goes from stage to stage. **Two things are missing, and a player notices both:** her attacks only move her, so that nothing but her body harms Samus, and she can't die; at no life she just stands there. The game says so once in its log. Nobody has played against her by hand; what follows is read from the code and her files, and what "Tests" names was compared with the original or seen in play.

## Three stages

Which one she is in goes by the share of her life that is left. The two borders are tunable numbers, `stage_2_life_share` and `stage_3_life_share`, and the balance file sets them. A stage changes only which attacks can come, and how they follow each other.

## What hurts her

By her settings (0x5C2644) only these count at all: the Ice Beam, missiles, Super Missiles, the Beam Burst, and what the Spider Ball sets off, the last only on her head and her mouth.

- **Only while her mouth is open** (0x31E0C8). Nothing that hits her head harms her, and while an action has "Queen Ignore Mouth Damage" nothing harms her anywhere. The action in which she rests between two attacks has it, so she can be hurt only while she attacks, walks or staggers (tried).
- **How much** each counts is a tunable number of its own (0x31BA20), another one while she staggers and another while she is stunned; for a boost one more while Samus slows the time. A Screw Attack counts only with the Ice Beam and in the mouth. Bombs and Power Bombs have one number each that is always the same, but her settings let neither harm her.
- **A Power Bomb after her last stagger** takes all the life that she has left. It is the one way in which it harms her (tried).
- **The Spider Boost** has her stagger while an action says "Can Be Staggered By Spider Impulse".

## Her staggers

**A new stage begins with one** (0x2E8CCC, 0x2E6A78, 0x5AEE28). If what she does can't be broken off ("Can Be Staggered"), or she staggers already, she tries again at each step. Her combo is over and forgotten with it, and she is put at once to where the stagger was drawn for: the back of the room, or 350 ahead of it if she was 300 away or more (0x31B904). Which of three it is goes by whether a hit did it and by where she is. Both forms of the Omega get angry by the same code.

**The last stagger** comes once her life is at `final_stagger_life` or below (0x31B444), and only once. Whether it began or not, the game remembers it from then on.

**She may bite in it.** Event 16 (0x31B5D8) lets her do so if Samus is before her, no more than 1,575 ahead and not higher than she is. After the last stagger event 61 has her stagger again after such a bite, up to `final_stagger_max_bites` times.

**Struck back,** she fails for `m_fTimeToFail` seconds (0x3198BC); event 34 ends that once they are over.

**At rest** she stands exactly at the back of the room or 700 ahead of it: event 17 puts her there if she is off by more than 0.1.

## Her touch

Her body throws Samus back even while nothing can hurt her, as right after a hit or in the Lightning Armor (0x39C810), unless Samus can't be steered just then. After any hit of hers Samus looks to the left, away from her (0x39C760). An arc of plasma that is a part of her has a damage of its own.

**That she hit Samus** counts for her combos only if it was an arc, without the Lightning Armor and not in an action that says "Queen Ignore Plasma Arc Damage" (0x31A56C; for the arcs that are actors 0x31D518, which nothing calls yet).

## How she comes

The level's script begins the scene `introqueen` ([cutscenes.md](cutscenes.md)) as Samus comes into her room after the ten Metroids. While it plays the script has her made, unseen until it is over, and puts three groups of blocks back by `ResetTileGroup` (0x31A518). As she begins she notes her place (0x31E2A8) and makes an actor for what is seen inside her, and from then on no weapon does anything to a block of the level. After a death Samus begins again before the room, the scene comes again, and the Queen is as at first (tried).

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

What the attacks do; the Grapple Beam at her mouth, the stun and the ball inside her; her flash (0x319DEC); her death. Of the roar only its ending is there (in 0x2F601C): it lasts as long as the combo says, or half a second more once Samus was hit. The pieces with their sizes are in [area10.md](area10.md), "What is missing".

## Tests

- `queen_combos`: her script and 60 made up on the spot run in the original and in ours, and make the same trees; then drawn requests choose, end, give up, hit Samus and pass time, and both have to be at the same attack with the same time left and have drawn as many random numbers.
- `queen_attacks`: the list of attacks, when each may come and what it does as it begins, by drawn places, movements and touches; the camera, the stages, what hurts her.
- `queen_ai`: some 14,000 drawn hits, stages, events, touches and ends of the roar, each with her place, her action's tags and her life drawn too. What her parents do is stood in for.
- `queen_in_play`, for three random starts: the scene, three stages of combos, what hurts her and what doesn't, all staggers, the Power Bomb at the end, and a death of Samus. Its hits are made up but for those of one part, in which Samus shoots at her mouth by the buttons.
- `blocks` and `scenery` have the blocks that are put back and whether a group of the scenery is on, which her level's script asks.
- `actor_files`: her settings

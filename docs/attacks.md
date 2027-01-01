# Attacks: how a creature hurts who touches it

A creature hurts Samus by touching her. Two parts are needed for that. Hers finds who touches her (`CDamageComponent`, `damage_component.h`) and asks the toucher's attack part. That one, `CAttackComponent`
(`attack_component.h`), knows how much it hurts, makes a [hit](life.md) of it, and gives that to her life part. The entity keeps the attack part at +0x180.

| class | made from | where it is |
|---|---|---|
| `CAttackComponent` | `CComponent` | `attack_component.h` (0x79A9BC, vtable 0x6CEF98, 0xA0 bytes) |
| `CAIAttackComponent` | `CAttackComponent` | `ai_attack_component.h` (0x79A930, vtable 0x6D110C, 0x1EC bytes; the entity keeps it at +0x190 as well): creatures with an AI, which choose among attacks |
| `CDamageComponent` | `CComponent` | `damage_component.h` (0x78EA70, vtable 0x6CF2BC, 0x50 bytes): of one who can be hurt by a touch |
| `CAttack` | `CTypedObject` | `attack.h` (0x77B898, vtable 0x6E0704, 0x10 bytes): one of those attacks. The base says when it may begin, and does nothing in it |
| `CCharClassAttack` | `CTypedObject` | `attack_settings.h` (0x77BAC8, vtable 0x6CF294, 0x84 bytes): the settings of one attack |
| `CAttackPreset_Default` | `CAttackPreset`, `CTypedObject` | `attack_settings.h` (0x77C4A0, vtable 0x6D59E0, 0xA0 bytes): one of the presets in them |
| `CGulluggDiveAttack` | `CAttack` | `gullugg_ai.h` (0x7864E4, vtable 0x6D1AF8, 0x44 bytes): the gullugg's one attack. Its settings are a `CCharClassGulluggDiveAttack` (0x786458, vtable 0x6DC1F4) |
| `CTsumuriAttackComponent` | `CAIAttackComponent` | `tsumuri_trail.h` (0x78BAE4, vtable 0x6D8BD8, 0x20C bytes): of the trail that a tsumuri leaves |
| `CSwarmAttackComponent` | `CAttackComponent` | `swarm_attack.h` (0x78E0B8, vtable 0x6D6844, 0xA8 bytes): of a swarm, [swarms.md](swarms.md). Its settings are a `CCharClassSwarmAttackComponent` (0x78DE28, vtable 0x6DE45C, 0xBC bytes) |
| eight of bosses and others | `CAttackComponent` or `CAIAttackComponent` | not ported |

Their settings are a `CCharClassAttackComponent` (0x78E48C, vtable 0x6DA070, 0xB8 bytes), apart from the tsumuri's trail and the swarm's, which have more. A creature whose attack part isn't ported has its settings, but hurts nobody.

## Who touches her (0x2EDFC8)

At each step her part takes her colliders on its own layers (+0x34, "HITTABLE_PLAYER") that their file marks, and looks in the level's space for others on the layers of who may hurt her (+0x36, "DAMAGE"). An actor file can name
other layers ("DamageValues", 0x2EDE54). For each of her colliders up to 10 contacts count: of each other collider the one nearest to the place of hers, and any that is just as near (0x6BA084).

The attack part of whose collider it is hears of each contact, until it has hurt her; then it isn't asked again in that step. One who is being deleted hurts nobody. Neither does one who is dead, unless she only reacts to hits.

## What a touch does (0x2E63F8)

Nothing, when the toucher's action has the tag "Melee Hit Reaction" and the other's "Ignore Melee Hit Reaction Damage", or when the other has no life or is dead. Else a hit is made:

- **The damage** is a tunable number (`CTunableCharClassAttackComponent`), by its name: `m_sDefaultDamageID` of the settings, or what the action says.
- **What kind of hit it is** comes from the settings: `m_sDamageSource` (the kinds, as of weapons), `m_eDamageType` (electric, fire, blood, steam: what is seen of it), whether she reacts (`m_bIgnoreReaction`,
  `m_bForceReaction`) and whether she turns to it (`m_bIgnoreRotateToInstigator`, `m_bRotateToInstigatorHitCollider`).
- **From where:** as the touch says, or, when it has no direction, from the one's place to the other's.

An action says more with the tag "Modify Damage" (0x2E4D80): "Damage ID" names another tunable number, "DamageStrength" (from 1 to 4) how hard it hits, and "Colliders" which of the creature's colliders do it, names with "," between
them. If the one that touched isn't among them, nothing of the tag counts, and it hurts as the settings say.

Then the life part says what comes of the hit (0x2E58C4). An AI may say that its creature hurts nobody now (its vtable +0x144); the ones that are ported never do.

## After it has hurt someone (0x2E46A0)

The creature plays an action, if the one at play has the tag "Attack". Which one goes by where its target is, which is the player, whoever was hurt:

1. One that is "Crazy" plays its AI settings' `m_sCrazyEndAnim`, or the action that the tag "Allow Crazy End" names.
2. If the target is over or below it, no farther to a side than the entity's +0xC0: the one for up or down.
3. If that has no name, or the target is at a side: the one for the front or the back. For creatures whose AI's settings have +0x8C on, as the gullugg's, front is left and back is right, whichever way they look.

The names are in the settings (`m_sSuccessUpDefaultAnim` and so on), and the tag "Modify Bumped Action" can name others; an empty name there counts, too. If the action that was at play has the tag "Turn", the creature then
looks to its target's side. With `m_bRotateToDamagedEntity` it leans toward it, within the two angles.

## An attack's begin and end

`start_attack` (0x2E674C) plays an action unless the one at play has the tag "Ignore Add Attack", and the part is at an attack until `end_attack` (0x2E6820). Scripts may ask whether the attack has hurt anyone,
"AnyEntityHittedOnCurrentCombo"; nothing that is ported sets that.

## A creature with an AI

Its part (`CAIAttackComponent`) is at one of its AI's attacks (+0xD0), each a `CAttack`, from `begin` (0x325124) to `end_attack` (0x326660). The attack says which action it plays (its vtable +0x3C), and hears of its begin
(+0x18), each step (+0x1C), its end (+0x20), the events 148 and 142 of its action (+0x28, +0x2C), that it hurt someone (+0x30), and what its creature's movement runs into (+0x34).

- **It can't begin** while the action may not start, nor while a creature that goes along the ground is in the air. If the attack has no action, nothing begins, though the answer is yes.
- **It ends** in the step (0x326470) in which the action at play has no tag "Attack", or such a creature leaves the ground. The attack then says how long its AI pauses (+0x38, the AI's +0x1A4).
- **A wall:** if the movement is stopped from the side in an action with the tag "Damage On Bump", the creature plays what that names, "On Success (Wall Override)" or else "On Success", from "On Success Frame" (0x325DD8).

In 0x325DD8 the same tag was meant to hurt someone who is bumped into (+0x188), once each: who was hurt is kept in a list. But the test is the wrong way round. It goes on only for one who is in the list already, and nothing else
puts anyone there. Nothing found sets +0x188 either, nor +0x18B, for an AI that was stopped. Both are left out.

## Whether an attack may begin (0x5E19D4)

An AI has a list of attacks (+0x818), and each attack its settings, with a list of presets. Settings and presets are written in code, one function per creature, not in a file. A script chooses which preset counts, by its number (the
AI's +0x1C0). The attack is asked with how far off the target is, from middle to middle. It may begin only if all of this holds:

- **The AI:** it is not told to do without attacks, not after its target (+0x8C8), and its action has no tag "Ignore Attack". If a script names one attack (`m_sForcedAttack`), only that one may, with the preset that goes with it.
- **Time:** the pause after the last attack is over (+0x50), the creature was on the screen for a while (+0x29, 0.4 seconds), and it lived for some seconds before its first attack (+0x48). Three more times (+0x54, +0x5C, +0x60) count
  from something that nothing ported tells yet. A target near enough (+0x58) makes up for the first two.
- **The creature:** in the air or not (+0x28), and able to reach its target, if that is asked (+0x51).
- **The distance** is between +0x78 and +0x7C, each made longer by the target's own size (its +0xC0), and the target is no more than +0x74 above. An attack that the AI chose already, and whose creature was stopped on its
  way, may begin from farther off as well.
- **The path,** for one that goes along the ground (0x5A04F4, 0x5A0714): the target is no farther past the end ahead of it than the attack reaches. And when the end behind it is too near for it to go back to the least distance, a target
  nearer than what it lacks is let alone.
- **The target** (+0x4C): in the air or on the ground, not hanging, not crouched, not a ball.
- **The preset** (0x5B9784): it is enabled; the creature looks to its target (`m_bCheckViewDirection`), or away from it while an action plays that has a note of kind 0x93 for when it is cut short (0x354068); the same attack wasn't made in the last `m_fRepeatAttackTime` seconds; the player is on the floor or in the air (+0x44); and with +0x4C the distance counts once more, now with the depth
  as well, and with no exception. A list of places that the level names (+0x74) keeps an attack within them: from where the creature would stand to make it, one of them has to lie ahead. Another list (+0x5C) names planes: each point's place, and the way that the point is turned. From where the creature would stand it has to be in front of all of them, or right on one. For a boss
  it also counts for how long it has been at an end of its arena with its target on that side (its AI's +0x948, in 0x2E941C): at least +0x50, or less than +0x54.

After an attack its AI pauses for a time between `m_fMinNextAttackTime` and `m_fMaxNextAttackTime` by chance (0x5BA3EC). It remembers its last ten attacks and when they ended (0x25794C).

In a behavior tree `CCanAttackCondition` (0x283610) asks for one attack by its name, or for the one that the AI chose. It says no as well while the creature turns (the tag "Turn"). `CAttackAction` (0x27AA68) begins it, and runs until the
attack is over. When it is aborted, `m_bWaitOnAbort` has it wait for that too. `CCheckCancelAttackOrderAction` (0x298AA4) asks all of this again in each step for the attack that the AI chose ahead, while none is at play, and lets it go
when the answer is no; with `m_bCheckRotation` off it doesn't mind where the creature looks.

## Which attack comes next (0x256CC4)

When several attacks may begin, chance decides (`CAIComponent::choose_attack`). First come all that may begin with the AI's preset (0x257BE4), and then they are put in order (0x258794), of which the first is the one:

1. **The last attack isn't drawn.** It goes to the end if its preset has a chance at all, so it comes again only when there is no other.
2. **One is drawn** by how likely each is, and goes to the front. Those before it that have no chance are gone.
3. **What it did before goes back:** each of its last ten attacks, from the oldest on, goes to the end every second time, also the one just drawn.
4. If asked for, those whose distance is wrong go behind the others, from middle to middle with both sizes. `CCanAttackCondition` doesn't ask for that, nor does a tree that chooses ahead (0x371BEC); an AI that has waited too long does (0x256930, below).

**How likely a preset is** (0x5BA428) goes by how far off the target is: near, medium or far, by the AI settings' `m_fShortDistance` and `m_fLongDistance`; with neither of the two it is 0. There are three numbers for that, and three more for when the
creature "abuses" an attack, which is when it waits too long to make the one it chose (`m_fAbuseTime`, 0x256930). The distance isn't the one now, but the one that was last taken by the object at `*0x76F228`
(`AttackTurns`), where all who may attack are (0x274AB8, 0x180B24); for one that isn't there it is the most there is.

**One that varies** (0x5A1DA8) is asked instead by a Gamma (0x312BE8). With fewer than two that may begin nothing changes. Else one is drawn as above, then the attack made last is taken out for good, and the first in the list that wasn't among
the last 4 goes to the front; an attack's settings may have another number than 4 (+0x6C), and those with the same name at +0x70 count as one. So the one that was drawn comes only when it hasn't been made lately, or when they all have.

Three bosses put their attacks in an order of their own ([omega.md](omega.md), [diggernaut.md](diggernaut.md), [queen.md](queen.md)).

The gullugg has one attack, which its tree names, so nothing is chosen in play. `CCanAttackCondition` with `m_bUseSuitableAttack` asks for the choice when there is no attack of its name.

## Taking turns (`*0x76F228`)

`AttackTurns` has all who may attack. A creature joins when its AI is turned on (0x25C318; a class of AI can say no, +0x68), and leaves when that is turned off, when it dies, and when it is deleted. Every 0.2 seconds (0x27498C), not while a cutscene plays, and also when a
creature comes, a level is loaded or the player is put somewhere else, this happens (0x15CF18):

1. **Who has no attack at play** lets go of the attack that it had chosen (0x15CE68), unless it goes by a behavior tree (0x371DB0), which keeps it.
2. **How far off** each one's target is is measured again (0x15CFA4).
3. **They are put in order** (0x15D048), the nearest first, those that are off or not in play left out. For a time (the AI's +0x1D4) the distance may count more or less (+0x1D8); nothing ported asks for that.
4. **One after the other they choose** an attack to come (0x15CBC8), if they have none and none is at play. Only an AI with a behavior tree and +0x11C in its settings chooses then (0x371BEC); a gullugg's hasn't. `CCanAttackCondition` and `CAttackAction` take that one when they name none.

So the order says who chooses first, and that is all: nobody is kept from an attack because another is at one. A creature gives up its turn, and with it the attack that it chose, when that couldn't begin, and each time an attack of its own is over (0x2744D4, 0x274428, 0x256B58). Without that last one a creature with several attacks that goes by a tree could be left with one that its next stage doesn't have.

**All choose at once as a tree begins** if the settings ask for it (+0x11D, in 0x371E48). Of all creatures only an Omega does (0x3EBF84). So it has its first attack chosen in the very step in which its tree begins, and not up to 0.2 seconds later.

**Behind after a scene.** While a cutscene plays the time goes on and nobody chooses. Afterward they choose in every step until all of it is made up for (0x27498C): after Ridley's scene for the second stage that lasted eight seconds (seen in ours).

## When it waits too long for its attack (0x256930, 0x259B00)

What is chosen can't always begin: she is too far off, or the tree isn't there yet. In each step of its AI (`CAIComponent::wait_for_attack`) a creature counts for how long it has had an attack chosen. When that is as long as the attack's preset says (`m_fAbuseTime`) and none is at play, it chooses again.

- **The time** is that of its own steps, so less of it passes while Phase Drift slows it. It goes on while an attack plays, while it staggers, while an action has the tag "Ignore AI", and under ice, which stops only its movement. It stops only with its AI: when that is off, or the creature sleeps.
- **Only a step that finds nothing chosen sets it back to 0.** Neither choosing does, nor beginning an attack, nor changing the state. Usually there is such a step between two attacks. But while all choose in every step (above) there is none, so the second attack after such a scene may be given up at once. Seen with Ridley: four swipes in a row, each given up in the step in which it was chosen, and each time his ball of fire came.
- **It chooses among all that may begin now.** The one that it waited for isn't shut out and may come again, if it can begin. How likely each is goes by the three numbers for that (`m_fAbuseShortDistanceProb` and the two like it). Its target counts as far off as it is to the side alone, without one as 0. Those with a wrong distance go behind the others.
- **The one it takes may wait as long as it likes:** it chooses anew only once, until that one is made or let go.
- **If none may begin** it lets go of the one it had and gives up its turn. With the next choosing, within 0.2 seconds, all begins anew.
- **Random numbers** are drawn as for every choice: one, and one more for each of its last ten that may begin. Without any that may begin none is drawn.

**Who has such a time:** the Omega, the Zeta and Ridley, whose presets are set in code. No file of the game names it. For all others it is -1, which is never.

| | seconds |
|---|---|
| Omega | leap 0.5; stream, blast and arc 1; claws, bite, tail, beating the floor and pool 3; slap 5 |
| Zeta | bite, leap, "CLOSEFIRE", "GROUNDFIREBURST" 3; none for those of the wall and the ceiling |
| Ridley | tail pricks (both) and stomp 1; all others 2 |

Of the Zeta's four only the bite and "CLOSEFIRE" have a chance at all once it has waited, and only from near by and the middle. Without one of those two it takes none.

**How often it comes** (ours, in the tests' fights): four times in each of three fights with the first Omega; eight times in one with Ridley; once in four short ones with a Zeta. Of these 21 times another attack was taken 12 times, the same twice, and none 7 times.

**The Omegas of the whole game can be won so.** A program that plays by what is seen ([whole-game.md](whole-game.md)) looks ahead in many tries, each a few steps long, and goes on with the best. It won all four:

| piece | now: tries | energy left of 299 | missiles left | how often the waiting came | before: tries | energy left | missiles left |
|---|---|---|---|---|---|---|---|
| 41 | 30,353 | 149 | 1 | 1 | 33,871 | 274 | 8 |
| 45 | 22,271 | 149 | 4 | 2 | 28,540 | 299 | 21 |
| 46 | 35,001 | 99 | 14 | 3 | not noted | 149 | 4 |
| 47 | 22,128 | 209 | 17 | 1 | 17,478 | 299 | 20 |

- The tries are those of the search that won. Others were lost. Piece 41: now two fights that a clock cut short (88,749 tries), before one of 25,875 and one of 45,088. Piece 47: now three (135,150 tries), all with the Ice Beam in hand, with which the Beam Burst doesn't fire. With the Plasma Beam and the burst, as it was won before, the first search won.
- Pieces 41 and 47 were played with the same weapons before and now, and so was 45. In 46 she had the Ice Beam now and the Plasma Beam before.
- 45, 46 and 47 were won before on an older version, where luck was another one.
- **What this says:** each of these fights can be won. It doesn't say how hard they are for a person, nor whether they are harder than before. One won fight each is too few for that, and the program sees more than a person does.

## The gullugg's dive (0x7864E4)

A gullugg has one attack, `GULLUGG_DIVE_ATTACK`, with one preset (0x412364). It may dive while it flies, when it has been on the screen for 0.4 seconds, Samus is between 50 and 550 units away, and its last attack was 1.5 to 2 seconds ago.
More must hold (0x5B0408): it goes to a place of its path just then (its AI's +0x920, 0x3685A4), so not on its way back to it; and a circle as wide as Samus gets along the way of the dive without touching a wall.

1. **It begins** (0x330B9C): where Samus is now is where it will dive to, less half of its own size; she may go away meanwhile. It stays, and plays `attackleftinit` or another, by where she is (0x5B05E4): `top` when she is above, from about 24
   degrees up, `down` only when she is within 26 degrees of straight below, else `left` or `right`.
2. **It dives** (0x330914) once that is over and an action with "attack" but not "init" in its name plays: its navigation is told to go there at full speed, and its movement turns it that very way (+0x3F4), not only left or right.
3. **It is over** when it is within 10 units of the place, or when something stops its movement (0x330520, which hears how each step of that went). Then it plays `attackleftend` or the like by what plays (0x330604), or `relax`.
   When it runs into something it plays the action with the name of the one at play and "end" after it (0x330544), which is the same one, without a look at how far it came.
4. **At its end** (0x33079C) it looks left or right again, and stands until its tree sends it back to its path.

It hurts by its touch, as at any other time, but more: the action of the dive names another number for it (`fDamageGulluggDive`). None of the checks that are left out below counts for it: its settings and its preset ask for none of them, and its AI's
+0xD9 is 0, so it takes no turns with others.

## The hornoad's jump (0x786D20)

A hornoad has one attack, `RABIDJUMP`, with one preset (0x41270C), and its AI chooses it ahead ("Taking turns"). It may jump while it stands on its path, when it has been on the screen for half a second, can reach Samus, looks to her, and she is no
more than 509 units away and half of her own size. Between two jumps it waits for 0.2 to 0.3 seconds. More must hold:

- **It looks straight to the left or the right** (0x5BCED8), to within 0.001 of that angle: not while it turns.
- **The jump ends on its path** (0x5BADA0), or no more than 100 units past the end.

**How far it jumps** is chosen as it begins (0x5C8D7C). There are three actions: `attackchargesmall` carries it 255 units, `attackchargemedium` 356, and `attackcharge` 509 (settings of its AI). For the Morph Ball it takes the shortest that reaches past
the ball. While Samus isn't a ball it doesn't matter how near she is: it takes the longest for which its path has room. So it jumps over or past her when she is near.

While it jumps its navigation is told in each step to go on to where it looks (0x396CD4), and the action itself moves it. It hurts more than its touch does at other times: 20 against 10 in the first level.

The class between, `CFinishInLimitsAttack` (0x77C158), is that of all attacks that must end on the path; other creatures have such too.

## The moheek's ram (0x77C2FC)

The moheek of the walls has one attack that it uses, `RAM`, with one preset (0x3FF15C): it runs along its path at Samus, by the action "attackram", which moves it. It may (0x59F5C0) when what holds for all attacks does, and:

- she is within reach ([ai.md](ai.md), "Along walls"), and nothing is between them;
- she is ahead of it along the path, and no farther off than the action carries it (0x59FA60);
- it isn't within 37 of a corner where its path turns by more than about 53 degrees.

It waits for 0.3 seconds between two, and the first comes no sooner than 0.33 seconds after it came to life. While it rams its navigation is told in each step to go on to where it looks (0x24ACBC). It doesn't stop at her, but at its path's end.

Its settings have a second attack, by electricity along its path (`ELECTRIFYING`), which its tree never asks for. The moheek of level ground does.

## The moheek's electricity (0x77C0CC)

A moheek of Area 1 goes round its platform or along its ledge, and at times its ground is electric, as far as its path goes. The attack is `ELECTRIFYING`, with one preset (0x3FF15C):

- **It may** (0x5BACF0) when what holds for all attacks does, she is no farther off than 600, nothing is between her and its front and back, and **no other creature is at it**: only one at a time electrifies its ground.
- **It begins** with the action "attackspecialinit" and stops where it is. At first nothing happens, for about half a second.
- **The next action** sets off the event 148 (0x395E80): sparks stand along the ground ([effects.md](effects.md), "Electrified ground"), and the collider named "electrify", which lies there all along, hurts who is in it.
- **It ends** with the action, or when anything stops it (0x395FF0): the sparks are gone and the collider does nothing. Then it waits for 3 to 4 seconds.

**Where it hurts** (0x5A3060, `src/game/world/electric_area.h`): from the path up to 65 above it, turned at corners as the path is. A path with ends is longer at each by half of what the creature is wide. It is made as the creature finds its path (0x2590FC), if its settings say `m_bElectricArea`.
They can also ask for a shorter piece of the path around the creature, which counts only where that piece closes on itself.

**The hit** is marked as one that the Screw Attack doesn't stop (0x3ABEDC), as only few are.

`electric_ground` compares the area, the sparks and the attack's steps with the original's code, `moheek_ram` its settings and when it may. `moheek_electric_in_play`: the game itself with the first one of Area 1 that goes round a platform.

## The stronger hornoad's spit (0x786DAC)

`CHornoadStrongerAIComponent` (0x786FDC, `hornoad_stronger_ai.h`), from Area 3 on, is a hornoad with a second attack beside its jump: `SPIT`, with one preset (0x4464EC). It may (0x5B1060) when what holds for all attacks does, and:

- she is from 350 to 800 off to a side, and half of what she is wide more;
- it has been on the screen for 0.6 seconds, and 3.5 have gone by since a blow of hers pushed it;
- nothing is in the way along a high bow in three pieces, from its head to where she stands (0x5A39D4);
- it can turn its mouth that way: no higher than 85 degrees, and no lower than 10 below where it looks.

**How it aims** (0x5B150C): the spit leaves at 700 a second and falls by 1100 a second in each, and of the two angles that hit her place it takes the lower. If that is lower than it may aim, it takes the higher one, so it spits in a high bow. The lowest angle, 10 degrees, is put in degrees where the code wants a part of a turn. It comes out as 3.7 degrees below, so the high bow begins earlier than meant.

**The action** (0x5B138C) goes by the angle: "attackspitup" above 45 degrees, "attackspitfrontup" above 0, else "attackspitfront". At the action's event 148 (0x334408) it aims anew, but only as far as its action goes. If she is behind it by then it spits where its mouth points. What flies is the actor `hornoadspit`, a `CHornoadSpit` ([shots.md](shots.md), "What a hornoad spits"), as the drivel's drop.

**Which attack comes first** (0x3686D8, for both hornoads) is chance alone, whatever it did before. But while Samus stands on another piece of ground than it does, by the polygons of the level, jumps come after the spit.

Compared by `hornoad_spit`: the settings, when it may spit, the action, the order, and how a spit begins, on drawn places, walls and ground. A place on the very edge of a wall or in it, and an aim without a number, aren't compared, nor is the way by its mouth's turn. In the game itself: `stronger_in_play`.

## The gravitt's claws (0x786228)

A gravitt has one attack, `CLAW`, with one preset (0x4120BC): it leaps along the ground at Samus by the action "attack", which moves it. It may (0x5B0390) when what holds for all attacks does, and:

- she is no farther off along x than `m_fAttackDistance`, 280 if the file says nothing, and half of what she is wide;
- she is on the ground, within reach, ahead of it, and nothing is between them;
- it isn't turning.

It waits for 0.2 seconds between two, and the first comes no sooner than 0.33 seconds after it came to life.

**Its shell** (0x368310). A hit while it lies in the ground hurts it, whatever it is. Any other sends it into its shell, by the action "block". There missiles, bombs, the Plasma Beam and what is stronger than these still hurt it, and the Wave Beam does from below. All else does it no harm.

## The drivel's acid (0x783C24)

A drivel has one attack, `ACIDBOMB`, with one preset (0x3FD0AC): by the action "attackacidbombing" it lets a drop fall. It may (0x5BAC58) when what holds for all attacks does, it flies, and she is less than 100 to its left or right; how high it is above her isn't asked. It waits 0.7 to 1.4 seconds between two, and 3.5 seconds after a blow of hers
pushed it.

**The drop** (0x395AC4) is made by the action's event 148, if the drivel is at least partly on the screen: an actor of its own, `drivelacidbomb`, at the joint "DC_Shot". It falls straight down, or as the joint points if the action has the tag "Use DC_Shot Orientation". One that would begin inside something is gone at once.
It flies by `CHornoadSpit` ([shots.md](shots.md), "What a hornoad spits"), at 1800 a second and with a gravity of 1400.

`drivel_bomb` compares all that with the original's code. A drop along the joint isn't in it.

## The tsumuri's trail

`trail_attack.h` (the attack, as any creature could have it), `trail_collision.h` (the line on the ground), `tsumuri_trail.h` (what the tsumuri does with them).

- **Two attacks, one trail.** One is for a target that it looks at; when it is hit it comes to this one, too. The other is for a target that it looks away from (in 0x5B9784) and that has been within its reach for 1.5 seconds. Both begin with the action "scared", and their trails are as long and last as long as its settings say: 400 and 3 seconds in Area 1.
- **When it may** (0x5BD59C): it has no trail, isn't turning, has seen its target for 0.1 to 0.5 seconds (drawn anew each time), and its path goes on for the trail's whole length, away from its target (0x5BD758). A closed path always does.
- **How it begins** (0x3BC684): number 148 of the action "scared" starts "attackaciddrool", or "turntoacid" and a turn if its target is ahead. So the trail always leads away from her. The same number of "attackaciddrool" makes the trail's own actor, at its foot.
- **How it grows** (0x27533C): the line's end goes with the creature, and gets one more corner in each step in which the creature turned. After its length, or when something stops it, the creature walks on (0x3BC46C) and the line stays.
- **How it goes** (0x2E1004): 3 seconds after it began, it gets shorter from its beginning on, 100 a second in Area 1, over all its corners. When nothing is left and its effect is over, the actor is deleted, and the tsumuri may leave another.
- **What it does to her** (0x3BD50C): it hurts when she touches it, then not again for as long as its settings say, 0.5 seconds in Area 1. That time only goes on while she touches it. She doesn't react to the hit, and isn't thrown back.
- **Steady harm** (0x3BD0D0, 0x3BCF58): the scripts hear when it begins to hurt her and when she is out of it, but not the second while lava or heat goes on hurting her. By a slip heat counts only for one with the Gravity Suit and without the Varia Suit. The scripts' functions show nothing.
- **It belongs to the group** that made its tsumuri (0x386B64), and goes when she leaves the group's area.

`tsumuri_trail` compares the line, the room on the path, the hurting and what the scripts hear with the original's. That the attack begins, grows with the creature and ends is seen in `tsumuri_in_play` only.

## The stronger drivel's bombs (0x7839F4)

`CDrivelStrongerAcidBombAttack`, `src/game/world/drivel_stronger.h`. As long as Samus is under its path the drivel flies along it and drops one bomb of acid after another. It doesn't aim: it goes on to the path's end and back, wherever she is below.

- **When it may** (0x5C5E08): she is between the two ends of its path, by left and right (0x5C5F5C), and not above its highest point (0x5C5E90). Once it has begun, she may be above that for 2 seconds before it lets go of her.
- **How far apart** (0x4206AC): from one bomb to the next it flies 250 to 300 on, drawn each time (0x420028), and only then begins to swing. While it swings it flies on, so in the game some 500 to 650 lie between two. The first one falls at once if nothing of it is there, and so does the next as soon as its last cloud is gone.
- **Not beside the ground** (0x4203BC): it looks 68 ahead and straight down for up to 1,800. When the next end of that ground is nearer than 65, it waits for another 131 before it swings.
- **Five at a time** (0x5C2AA4) of bombs and clouds together. It has seldom more than one or two: a cloud is gone in under a second. One whose bomb comes down while there are five leaves no cloud, and is counted for ever: [discoveries.md](discoveries.md).
- **What a bomb does** is in [shots.md](shots.md), "What a hornoad spits".
- **What it leaves** (0x41F468) is an actor of its own, `drivelaciddrool`, turned as the ground is, or upright where that is steeper than 60 degrees. It has the tsumuri's attack part, and hurts her as that one's trail does. As it goes (0x3BCEE0) its drivel is told.

`drivel_stronger` compares all of this but the bomb's flight with the original's, `acid_bombs` how the bomb hits. `drivel_stronger_in_play`: the game itself in Area 6's `s065_area6b`. It flies to and fro and drops nothing beside Samus; when she is under it, bombs fall and leave clouds on the ground; both hurt her; it lets go of her, and missiles kill it.

Left out: a bomb that falls the way in which its joint points is written, but was seen neither in a test nor in the game.

## The acid tsumuri's trail (0x78B9B8)

`src/game/world/continuous_drool.h`. The tsumuri of Area 4 needs no attack for its acid: a part of its own, `CContinuousDroolComponent`, leaves it all the time, on floors, walls and ceilings. What lies there is the line of the other tsumuri's trail, and hurts in the same way.

- **When** (0x3D762C): as long as its action has the tag "Tsumuri Activate Acid", from 0.15 seconds after it came into play. The tag says how long the trail lies (`WaitTime`) and how fast it then goes from its beginning on (`DissolveSpeed`). When it runs, the acid goes faster.
- **While it turns** it leaves none, and begins a new trail when it walks on.
- **Every five seconds** (`m_fResetTime`) it begins another one, and the old one goes. So the line never gets too long.
- **How it grows** (0x3D7338): the line's end goes with the tsumuri, and gets one more corner in each step in which it turned or its speed for going changed. While the tsumuri is frozen or far off and asleep, nothing grows.
- **When it is hit** it runs until it went 400, and then walks on. It does so only if its path goes on for so far (0x291148), and that is counted wrongly for one that goes back: [discoveries.md](discoveries.md).

`acid_tsumuri` compares the trail step by step, whether the path goes on that far, and the waiting for a distance with the original's, on drawn places, angles, paths and times. `acid_tsumuri_in_play`: the game itself in Area 4's second level. One leaves its acid round the edges of its rock, the acid hurts Samus far behind it and goes, and when it is hit it runs.

## The moto's charge (0x77C040)

`CHARGE`, `src/game/world/charge_attack.h`: it runs along the ground at Samus. It begins (0x5A8564) with the action "attackchargeinit", when the moto is seen from the side and she is within its reach. While "attackcharge" plays, each step (0x2A5D1C) sees whether it is over:

- **She is near,** less than 150 to the left or right: "attackchargehit". Without room for that, 100 ahead and 60 up, "attackchargesecondaryhit".
- **She is behind it,** more than 250 away, or it is no longer seen from the side: "attackchargeend".
- **It is near the end of its path,** within 128 units, with a wall in front of its collider "bump": "attackchargewall", and it turns round. In the other actions of the attack, too.
- **Something stops its step:** "attackchargeend" (0x2A64B4). The attack part hears that from [its movement](enemy-movement.md) (0x3253D0, 0x325560).

## The stronger moto's charge (0x77C644)

`CTripleChargeAttack`, `src/game/world/charge_attack.h`. It begins as the moto's does (0x5B70B0), and has the same wall and the same room for its hit. What is different (0x370ED0):

- **Once she is behind it,** more than 250 away, it turns round ("attackchargeturn") and charges on at her. It does that twice. The third time it lets go and walks on ("attackchargetowalk").
- **More than 450 behind it,** she has got away: "attackchargeend".
- **It hits only when it touches her** (0x370BE0): "attackchargehit", or "attackchargesecondaryhit" without room for that. The moto begins its hit as soon as she is near.
- **Something stops its step:** "attackchargeend", also while it is ending in another way (0x3714E4).

`motos` compares it with the original's, on the same drawn places, paths and settings as the moto's. `acid_tsumuri_in_play` has it charge and hurt Samus; and turn round twice as she is put behind it.

## One with several beginnings (0x77BD84)

Arachnus's wave and fire have a list of actions that they can begin with (`CCharClassInitSelectorAttack`), each with the room that it needs before and behind him, and with how long Samus must have been in a spin jump.

- **She is far enough off:** its usual action, whatever room there is (0x5C4F0C).
- **She isn't:** the first of the list that there is room for, up to a wall or the end of his path (0x5C50D4). With none it can't be chosen (0x5B6B88).

| what there is, in this order | the wave | the fire |
|---|---|---|
| more than 600 between them | where he stands | where he stands |
| 800, 700 or 600 behind him | after three, two or one jump back | the same |
| less | where he stands | where he stands, if she has been spinning for a second |

The code sets these up (0x41D714, 0x41DAC8, 0x41DCB0), not his file.

## The wallfire's flame (0x78BF44)

`FLAME`, `src/game/world/wallfire_ai.h`. It asks for no target: a wallfire burns by its times, whether Samus is there or not. Its AI is told of under ["The machines"](ai.md#the-machines).

| phase | action | how long |
|---|---|---|
| it opens | "attackflameopen", then "attackflamepreparation" | the action's own time |
| it prepares, with smoke | "attackflamepreparation" | half a second |
| it lights | "attackflameinit", whose event 142 begins the flame (0x38BE30) | the action's own time |
| it burns | "attackflame", or "attackflameshort" | `m_fDuration`, 3 seconds |
| it closes | "attackflameend", "attackflameclose" | |

- **The flame hurts** by a collider of its own, "Flame" or "ShortFlame". It is met only from `m_fFlameDelay` after the event on until the time is up (0x38BEA0). How it is seen is said by the actions' tag "FX Control" ([effects.md](effects.md), "By the action").
- **The short one** is for a wallfire with a wall closer than `m_fShortFlameDistance`, 450, before it. That is looked at once, as it begins to play (0x3E4C0C).
- **The next** comes by the node `CSetWallfireFrequency` of its tree (0x28BE74): so many seconds from one beginning to the next, here 7, less what the actions, the preparation and the flame take.
- **Two numbers of its file do nothing:** `m_fTimeBetweenAttacks` is read by nobody, and `m_fPreparationTime` never gets to the attack, which prepares for the half second that the code gives it.
- Her Screw Attack is no help against a flame: the hit is given the kind for that (0x4220FC).

## The wallfire's ball of fire (0x78BEB8)

`FIREBALL`, `src/game/world/wallfire_ball_ai.h`, of the wallfires that spit. It goes by its times as the flame does. While its tree has it on, it opens once and stays open.

- **It prepares**, with smoke, for `m_fPreparationTime` (0x3BD9BC): "attackshotpreparation". Then comes "attackshot", whose event 142 makes the ball, the actor `wallfirefireballprojectile`.
- **The ball** (0x3BD658) begins at the joint `DC_Shot` and flies the way that the joint points, by `m_fFireBallSpeed`, and doesn't fall. What it takes has its name in `m_sFireballDamageName`. Where something is right before the mouth it is gone at once.
- **The next** comes by `CSetWallfireFrequency`: from one beginning to the next the time that the tree says, less the preparation and the action. In Area 3 that is a ball each second.
- **One number of its file does nothing:** `m_fMaxProjectileDistance` never gets to the attack. A ball flies until it meets something.

How the ball flies and bursts is told in [shots.md](shots.md#a-wallfires-ball-of-fire).

## The ramulken's rush (0x78A0F0)

`ROLLING_RUSH`, `src/game/world/ramulken_ai.h`, over the moheek's ram, whose conditions hold here too. But:

- **How far she may be** is as far as it rushes, `m_fAttackDistance`, and not what an action carries it (0x5B7054). Corners don't matter.
- **Behind it** she counts too, once she has been within its reach for longer than `m_fMinTimeReachableBehind` (0x5B6E2C).
- **After a blow** that threw it back it doesn't rush for `m_fTimeSinceLastMeleeCrazy` seconds, unless she is nearer than `m_fDistanceToOverrideMeleeTime`.

It rolls up by the action "attackinit". As it begins (0x36DAA8) it looks for the place that far along its path (0x5E293C) and tells its navigation to go there. **It is over** (0x36D7D0) once it has gone that far or is within 25 of the place, or when something stops its movement (0x36D0F8); then it plays "attackend". It doesn't stop at her. If its path ends sooner, the place is where it stands: so the rush would be over at the next step.

**Several in one attack:** the code can have it turn and rush again, `m_iMaxAttacks` times. It turns (0x36D178, the action "attackturn") when it has gone `m_fMinDistanceAttacking` and is `m_fMinDistanceToTarget` past her, or when something stops it. The ramulken's file doesn't set the number, and by itself it is 1; its stronger kind's file, of later areas, does.

**While it is rolled up** it freezes by other actions ([freezing.md](freezing.md), "How long").

## The halzyn's stomps (0x786A64)

`STOMP_DOWN` and `STOMP_UP`, `src/game/world/halzyn_ai.h`: one class, with two sets of settings that the AI's fill (0x3FE47C). The tags of their actions carry it.

- **Down** (0x5B0CF0) it goes when she is below it and no farther to the side than `m_fMinDistanceInPath`. Or, farther off, when she sticks out past an end of its path, and she and it are over one another by their widths (0x333CE0).
- **Up** it goes only when she is above it and hangs from an edge, or holds on as the Spider Ball. At a point for the Grapple Beam she is left alone. She has to be as near to the side; or she comes toward it, and will be no farther than `m_fMinEstimatedDistance` short of it when the stomp comes there. For that its AI finds out at the start how long and how high the action before the stomp is, and how fast the stomp goes (0x333A64, 0x333C58).
- In both cases it has to see her.
- **It is over** when it hits the ground, or the ceiling: the camera shakes, and the action "attackfallend" or "attacktopend" plays (0x334038). Or once it has gone 1000: then it is told to go back to where it began (0x3340F4). `m_fMaxDistanceStomp` and `m_fMinVerticalDistance` stand in its settings, but nothing found reads them.
- The next stomp upward may come after 0 to 0.4 seconds, the next one downward after 0.7 to 1.

**What its AI reckons for that is too much.** The action before the stomp upward plays faster or slower by its tag, and the time goes by that. But how far it goes in that time is asked without it, and so runs on into the stomp: in the game 81 instead of 25 (tried).

## The autrack's shot (0x782C90)

`ENERGYSHOT`, `src/game/world/autrack_ai.h`. It begins (0x5BEF80) when three of the middles of the creature's four sides are on the screen (0x1BE718 with 3) and **a line to her** is free: from the joint "DC_Shot" to her place, or else to the top of what can be hit of her, or else to its bottom (0x5BF00C).

- **Its head** is turned by its action "analogrelax", which goes once round: each step puts that at the time that stands for where she is, by at most `m_fMaxAngularSpeed` seconds of it in a second, or `m_fMaxAngularSpeedWhenPhaseDisplacement` while Phase Drift slows it (0x3C4868).
- **It charges** from `m_fTimeToStartCharge` after its last shot on, while it sees her and a corner of its box is on the screen: with the effect "charge", a hum that gets higher, and "maxcharge" in the last 0.666 seconds. Without her it keeps the charge that it has.
- **The thin line** "lasertarget" goes from the muzzle the way that points, as far as a wall, at most 300 (0x3C43F8). It is there only while it charges.
- **It fires** (0x3C3DA0) once it has charged for `m_fTimeCharging`, which is two seconds in its file, and its head is within half a step of her. Nothing flies: she is hit at once (0x3C45D0), with the tunable `fDamageAutrackShot`, by a hit that also counts while nothing can hurt her. What is seen, "laser" and a burst, goes to where it saw her.
- **It gives up** after `m_fTimeAbortingWhenNotInLOS` without a free line, or `m_fTimeAbortingWhenNotInFustrum` off the screen. Both add to one clock, so out of sight and off the screen it goes twice as fast. Its head goes back to 0.33 seconds of the action, with a sound, and it closes. Seen again on the way, it goes on.
- **Its file** has a number for the shot's damage, which the tunable goes over, and `fTimeAborting`, which no field has.

## The gunzoo's laser (0x7867A8)

`GUNZOO_LASER`, `src/game/world/gunzoo.h`. A gunzoo flies along a rail that lies or stands ([ai.md](ai.md), "The machines") and fires straight across it: up or down from one that lies, to the left or right from one that stands. The five of Area 6 all lie.

- **When it may** (0x5B074C): she is inside the shape that the level gives its spawn point, and a corner of its box is on the screen. It looks to her side of the rail at once (0x3327CC).
- **It opens** (0x3326B8) for at least `m_fAttackPreparationTime`, with the effect "charge", a hum that gets higher, and "maxcharge" in the last 0.666 seconds. The rail lights up in 3 seconds and goes dark again in half of one (0x331270).
- **The laser** is on from the event 148 of an action on (0x333118), which the file has near the beginning of "attackopen": so it is seen, and hurts, while the gunzoo still opens and turns. It goes from the joint "DC_Shot" the way that points, as far as `m_fLaserMaxRange` or to what is in its way (0x5B07B8, 0x5B0920), where a burst is seen. At another creature it ends as well, but does it nothing and has no burst.
- **It hits** each step whoever is there and has a life (0x332394), with the tunable `fDamageGunzooLaserWall`. The Lightning Armor takes that without her doing anything (0x5C39E8).
- **It flies** meanwhile to the end of the rail that is on her side of it (0x331B30, 0x332880), `m_fAttackMovementSpeed` times as fast as else. It doesn't follow her: it goes past her and on to the end. There it cools for `m_fAttackCooldownTime`, closes, and may begin again at once. The laser is on for `m_fMinAttackTime` at least.
- **When she changes the side** and stays there for longer than `m_fTurnDelay`, it stops, and the laser goes off until it is seen to have turned (0x3324F0). Then it goes on.
- **When she leaves** that shape it closes where it is.
- **Off the screen** it is stepped on as long as the laser's end can be seen.
- **Never seen:** a state in which it would fly to the rail's other end and fire on (0x332A60), [discoveries.md](discoveries.md). Two numbers of its file do nothing: `m_fRailLength` and `m_fWaitToShotTime`.

`gunzoo` compares all of this with the original's, and also its beginning, its rail, its turning and its tree's node; the path, what is in the laser's way, and places, times and states are drawn. `gunzoo_in_play`: the game itself in Area 6's `s067_area6c`. It flies to and fro and doesn't fire while Samus isn't near; when she is under it, it opens, fires down, hurts her, cools and closes; as she gets above it, it turns and fires up; missiles kill it.

Left out: a gunzoo on a rail that stands, or without the parts that the original reads through null, was seen only in the test.

## The gawron's ram (0x785A78)

`KAMIKAZE`, `src/game/world/gawron_ai.h`. A gawron lies in the rock, and smoke shows where. When Samus comes into the shape that the level gives its spawn point it rises, as far as the level's script says with `vOutOffset`, and begins at once. It always looks to where she is.

- **It charges** for `m_fTimeCharging`, some 30 frames of the game, and follows her with its look (0x402344). Shortly before the end the action's event 148 fixes the way (0x402264), and from then on nothing that she does changes it.
- **It flies** to a place 3,000 units past her along that way (0x401E48), at six times the speed of its settings, up to 100 units in a frame, and is moved in every step, in view or not.
- **It bursts** when it touches something or has hurt her (0x3301C4, 0x3302B0): it stays there and plays "deathbutnotdrop". After `m_fTimeToEndAttack` without either it plays "explode".
- **The explosion** is the action's event 32 (0x402068): it strikes the gawron itself, and then all that can be hit as a player within `m_fExplosionRadius`. But the action's event 35 has killed the gawron in its first frame, and a player's life lets no hit through of one that is dead (0x384F74). So only its body hurts her.
- Its spawn point makes a new one about a second later.
- **What a blow does** (0x5C3990): nothing of it can be countered, and one that is struck dies by a death of its own.

`m_fTimeToStartCharge` and the four numbers with "AcidDrool" do nothing: the settings are those of an attack with a trail, but it leaves none.

`gawron` compares the ram, its orders and its hits with the original's code, on drawn places, times and settings. `gawron_in_play`: the game itself in Area 4. One stays in its ledge while she is far; one rams her; one misses her and bursts near her without harm; one dies by a missile as it charges.

## The autoad's shock wave (0x782920)

`SHOCKWAVE`, `src/game/world/autoad_ai.h`. The action's event 148 (0x3A3568) sends a wave from where the autoad is out to all sides, as far as `m_fDamageRadius`; what it is made of is told in the next section. Between two strikes are three seconds at least, and none begins while it gets angry.

What the wave does stands in three tunable numbers, whose names the autoad's file gives:

- **Energy** (`fDamageAutoadShockwave`): the code has 50, the game's own list 0. So the wave doesn't hurt.
- **Aeion** (`fDamageSEAutoadShockwave`): the code has none, the list 200.
- **Seconds in which she can use no ability** (`fDamageAutoadDisableTime`): the code has 5, the list some 6.7 ([abilities.md](abilities.md), "The states").

Whoever touches the autoad itself is hurt as by others.

**The black one's wave** has numbers of its own, with `AutoadBlack` in their names: twice the Aeion, and 10 seconds. It doesn't hurt either.

`autoad` compares its settings, its look, its nodes, the attack and the wave that it asks for with the original's code, on drawn paths, places and times. `autoad_in_play`: the game itself in Area 4. It walks, sees her, gets angry, runs and strikes; she loses the Aeion and her abilities, which is seen on her and on the ball, and no energy; behind a rock she is let go, and has her abilities again; a hit makes it run once more, and it dies. `autoad_black_in_play`: the same with a black one in Area 7, whose shield keeps a missile off until hits that heat it get through.

## A shock wave (0x791E7C)

`src/game/world/shock_wave.h`. An actor of its own that whoever sends it makes (0x36F4A0) and tells what it is to be, a `ShockWave` (0x2CF2F4): from where, how far, in how many seconds, how long it stays then, how much it hurts and whom.

- **It grows** evenly from nothing to its full reach (0x370108). Then it stays as long as it is told, and goes. With less than no time it stays for good. One with a speed then runs along to its side until it is past an end.
- **Whom it reaches** (0x36FFCC): whose upright box its circle touches, and, unless it goes all around, who is within its angle, turned up by its tilt, on the side that the sender looks to. The sender is spared.
- **Each is hurt once** (0x36FBBC): who was hit, or can't be hurt, isn't asked again. One whose life answers that nothing happened is asked in the next step again. One that reaches all sides hits the others without harm.
- **Along the floor**, `CFloorShockWaveComponent` 0x78F14C: it is put on the ground up to 1500 below where it is sent. It reaches only who isn't in the air and whose foot is at most 50 above or below it (0x3C7ED8), so a jump gets over it.
  Its tilt's sign says to which side alone it goes.
- **It can take Aeion** of Samus, once (+0x10C), and with it her abilities for some seconds (+0x114). Only one that takes Aeion can take the abilities, though she needn't have any left. Both come before its harm is looked at, so a wave without harm does them too.
- **As it takes Aeion** a glow runs over her and sparks fly off ([abilities.md](abilities.md), "What is seen of that blow").
- **Left out:** that it follows a joint of its sender (+0xE0), as nothing ported asks for it.

Arachnus's stomp sends one ([area2.md](area2.md), "As a ball"), and the autoad.

## What Samus does in a spin

`src/game/world/samus_gun_component.cpp`. If she has the Charge Beam and jumps in a spin with a full charge, she strikes the creatures that she touches, before they hurt her.

- **It begins** (0x34BD28, after each step of the charge) when the charge is full, within a thousandth, and she plays an action with the tag "Spin Jump". It doesn't matter which was first. With the Screw Attack in her inventory it never begins.
- **What is seen:** the effect "spinattack" of her actor file. It takes the color of the gun in use, which stands in the call that gives her the gun; how clear it is stays its own. It has no sound of its own: what is heard is the charge's.
- **It ends** with the action: as she lands, holds on to a ledge, fires or is hurt. The charge stays then, and can be fired. When she is made new it ends too (0x34C0AC).
- **Whom she meets** (0x34D41C): in each step all that touch her collider of the kind "spinattack" on the two layers of enemies that can be hit. Each is asked by its own attack part, as if it had touched her. So one that never hurts by touch isn't struck.
  While she spins so, her own part for being touched leaves out what lies on those layers (0x2EDFC8).
- **The blow** (0x2E58C4, 0x34BF3C, 0x34C200): as the creature is about to hurt her, she strikes first. The damage is the gun's own times its factor for a full charge. The hit has the gun's kinds, a charged shot's (0x400) and the spin's own (0x1000000), and each creature's settings may multiply by a factor for each of those.
- **One blow takes the whole charge**, and the glow goes. What comes then:

| the creature | she |
|---|---|
| dies of it | isn't hurt and spins on, without a charge |
| lives on | is hurt by it as by any touch, and her spin is over: she falls, or stands if she is on the ground |
| takes no harm (a shield) | isn't hurt, and her spin is over |
| isn't to be met by such a hit | isn't hurt, and keeps her charge |

- **A second creature in the same step** finds her without a charge, and hurts her.
- **An attack may say that it can't be stopped so** (the kind 0x8000000 in its hit). Then it hurts her as if she didn't spin, and isn't struck.

**The Screw Attack** takes the place of all that, once she has it: any spin strikes, without a charge.

- **It is on** (0x34D41C, +0x150) from the first step of a spin to its last. Its effect is "screwattack", and "actors/samus/screwattack_loop.wav" is heard all the time. It rises: its pitch begins at 0.8 and goes up by 2 in a second, to 1.2 at most.
  At the end it fades over 0.4 seconds. A spin that begins before it is silent doesn't begin it anew: that one goes on fading, and the next step after its end has a new one.
- **The blow** has a damage of its own, `m_fScrewAttackDamage`, and the kind 0x40 alone. But whether the creature is to be met is asked with the kinds of the gun in use.
- **Nobody is struck twice within a fifth of a second**; each group of a swarm counts for itself (+0x158). The end of the spin forgets all of them.
- **Blocks** that it breaks: [blocks.md](blocks.md), "The Screw Attack". A cutscene that takes her input ends it (0x34C198).
- **Whom she touches doesn't hurt her** while it is on, but for attacks that can't be stopped so. Only what lies on the two layers of enemies is struck, though: a collider that is there only to hurt does nothing, and has nothing done to it.
- **Who lives on** (0x34CAF8) throws her back, 1300 to the side and 1500 up, and for 0.2 seconds the stick doesn't move her. She keeps spinning, and strikes on. Its attack is told that it hurt her, though it didn't; an autrack is told that she bumped into it, and is heard.
- **Three end it** though she still turns in the air: a boss, one with an energy shield, and one that takes no harm. It begins anew in the next step, as she still spins. A shot that is one of them hits her instead, and goes.

While a Metroid drains her she strikes nobody ([larva.md](larva.md)).

`spin_attack` compares all of it on drawn creatures: how it begins and ends, whom she strikes, with which damage and kinds for each of her nine guns, what the creature's attack does then, and the effect's colors; and with the Screw Attack the sound, step by step, whom she strikes again and when, how she is thrown back and what ends it. `spin_attack_in_play` jumps from her ship with a full charge and lands with it, strikes a hornoad that lives on and one that dies, and a swarm in Area 2; then the same with the Screw Attack.

## Not ported yet

- In 0x5E19D4, at 0x5E2530, the AI is asked too (its vtable +0x88). For all but one that is its +0x1A0 again (0x2560C8), which is checked already; one boss has its own answer (0x311020, in the vtable at 0x6D0468, with its +0xD8C and
  +0xD88).

- Who else is told that it hurt someone (+0x48, with 0x2E53B4 and 0x2E55BC). The one found is the creature's navigation (0x3A1840), whose ported modes do nothing with it. Who is told how much life it took (+0x94) is ported: the AI, and the Queen's balls of plasma (`HearsLifeTaken`).
- That a wall ends the charge of a moto, or a stronger one, that doesn't keep to its path (in 0x5A9018).
- Of taking turns: the pause for all after the attack of one whose AI asks for it (its settings' +0xD9, with 0x255EA8, 0x27491C and the list's +0x94, and in 0x5E19D4); the switch at the list's +0x84, with which 0x5E19D4 asks for less; that a script (0x23E20C) and a cutscene (0x1BA3F4) have all choose; and that a creature gives up its turn when its preset changes (0x257F68, 0x2570F0).
- In 0x5B9784: planes that the target must be in front of (+0x8C) and room behind (+0x48, 0x5DE3A4).
- Of `CFinishInLimitsAttack`: how far an action carries whose length isn't in
  the settings (0x5BAF10).
- Every other creature's own attacks but an Alpha's ([alpha.md](alpha.md)), a Gamma's ([gamma.md](gamma.md)), an Omega's ([omega.md](omega.md)), the moheek's ram, the gravitt's claws, the drivel's acid, the tsumuri's trail, the charges of both motos, the gawron's ram, the autoad's shock wave, the wallfire's flame and its ball of fire, the ramulken's rush, the halzyn's stomps, the autrack's shot, the stronger drivel's bombs and the gunzoo's laser: its list is empty, and no attack begins.

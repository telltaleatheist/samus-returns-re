# What creatures do: the AI part

A creature's AI is a part of it, a `CAIComponent` (`ai_component.h`, vtable 0x6CC11C). It knows how things are around the creature, and has a state that says what it does. Most creatures' state goes
through a behavior tree. Ported are the part's life, its step, the states, what scripts give it, and the tree with the nodes that the gullugg's, the hornoad's and the moheek's have. So are the
attacks of these two; no other creature has one. How it moves when it is told: [enemy-movement.md](enemy-movement.md). How it hurts who touches it: [attacks.md](attacks.md).
Of the 3DS's classes with an AI of their own, ours has the gullugg's (`CGulluggAIComponent`), a flying creature, and the hornoad's (`CHornoadAIComponent`, `hornoad_ai.h`), which goes along the ground.

## A step (0x25B630)

It does nothing unless the part, its entity and the level are on. Then, in this order:

1. The clocks go on. There are two kinds: seconds left, which end at 0, and seconds since something, which are below 0 while it hasn't happened. How long it has been on the screen, and how long off it.
2. Is it ignored? Its action has the tag "Ignore AI", or it was told so for some seconds (+0x21E, +0x220).
3. Is there a target (0x259580)? It is whoever is the player (0x19E80C). Without a path to keep to, a target that is there can always be reached.
   For one that goes along the ground (`m_follows` 1) the target must be above one of the lines of [its path](enemy-movement.md), or beside it by no more than half of the creature's width and half of Samus's. Then it is there (+0x38),
   and it can be reached (+0x2E) if it is no higher above the nearest such line than the creature is tall and half of Samus. The last such line's number is kept (+0x3C).
4. The state steps.
5. The values `bImpacted`, `bDamaged` and `bEntityImpacted` are off again: what happened to it holds for one step.
6. **A creature that was made out of view falls asleep** (0x5927A4), once, at its first step after the entity's second, unless `m_bSuspendIfNotInFrustum` is off. The entity's own rules wake it
   ([entities.md](entities.md)).

## The states (0x2CFC80)

A machine has states of different classes, and one of them is on. It begins with `INITIAL`, whose only purpose is to be followed by the other at once: `IDLE`, or for one with a tree `BEHAVIORTREE`.
In a step the state steps and then says what follows; that one steps too, with all of the step's time, and so on, at most ten in a step.

A state may be followed by another when the AI is ignored, when the target is dead or when the creature is dead; of these the last that holds counts. No settings that are ported name such a state.
When a creature comes out of the store its machine begins again with `INITIAL` (0x256560).

## The behavior tree

The settings name a file (`m_sBehaviorTreePath`, "BTRE"; 0x289588). It has the values that the tree works with, which a creature gets when a spawn point makes it (0x5C9614), and then the nodes: each its
class, its fields by name, and its children. It is read once for all creatures of a kind, and each gets a copy of its own (0x5A5000, 0x275974). `behavior_tree.h`, `composites.h`, `behaviors.h`.

**A step** (0x27B414) goes through a queue of the nodes that are on, each with how it is with it: new, running, aborting, or waiting for its children. A node runs once and answers. One that is over tells
its parent, which goes to the front of the queue, and so does each child that begins: so all that follows from the end of a node happens in the same step. What goes on comes back at the next. When more than
401 nodes have had their turn, the rest waits for the next step.

| Node | What it does |
|---|---|
| `CSequence` | its children one after the other, until one fails |
| `CSelector` | the same, until one succeeds |
| `CParallel` | all side by side; the first that ends decides, and the others are aborted |
| `CRepeat` | its child again and again; with `m_bWait` from the next step on |
| `CRepeatIfFailed` | the same for as long as its child fails; when that succeeds, so does this |
| `CBaseCondition` | asks, and answers yes and no with the statuses that it is given; "Running" asks again. `CIsMarkedToDelete`, `CIsPlayerInWater`, `CIsEntityInFrustum`, `CIsDead`, `CIsElectrified`, `CIsFrozen`, `CIsAIIgnored`, `CHasTrackAtCondition` (a tag of its action) |
| `CWaitAction` | waits some seconds, given as a number or as the name of a value or a setting |
| `CParticleEnableEmission` | has particles of one of its effects born again, or no more, and may wait for the last (`swarm_behaviors.h`) |
| `CStorePosInBlcAction` | keeps where the creature is among its AI's values, as three numbers under the name `m_sPropName`; or where another one is, whose name is in the value `m_sEntityNameBlc` |
| `CWasImpacted` | asks whether the last hit was less than `m_fTime` seconds ago; with `m_bCheckTargetInTheBack` also whether its target is behind it, and it may turn ([hits](#hits)) |
| `CTurnWhenImpacted` | when it was hit less than `m_fTimeSinceLastImpact` seconds ago and its target is behind it, turns it round |
| `CCheckDamageAndTurnAction` | the same once hits have taken so much energy, or its target could be reached for so long |
| `CCheckCancelAttackOrderAction` | goes on for good; lets the attack go that the AI chose ahead, once it may not begin any more ([attacks.md](attacks.md), "Taking turns") |
| `CSetCrazyEndAnimAction` | once its action has the tag "Allow Crazy End", starts the one that ends being crazy |
| `CSetAnimAction` | starts an action, with `m_iMinRandSuffix` and `m_iMaxRandSuffix` one of several by a drawn number behind its name. With `m_bWaitAnimEnd` it goes on until that is over, and with `m_bWaitIfFrozen` for as long as the creature is [frozen](freezing.md). `CSetCrazyEndAnimAction` waits the same way |
| `CIdleAction` | goes on until it is aborted; in each step it orders the creature to stand where it is, and to look at its target, or with `m_bUpdateViewDirection` off to where it was last told to look |

`CCanAttackCondition` and `CAttackAction`: [attacks.md](attacks.md). `CFollowPathAction`: "Along a path" below.

**`CPatrolBlcPosAction`** has a creature that walks go to and fro on [its path along the ground](enemy-movement.md) (0x2876E0). It goes the way that it looks, to a place some way before the path's end: as far as a value or a
setting says, whose name is in `m_sLeftPathOffset` or `m_sRightPathOffset`. If there is none, or it is below 0, it takes `m_vLeftOffset` or `m_vRightOffset`, or the place that the value named beside it has: how much farther or less far
than the path was to go (the AI's +0x2BC, +0x2B8) that is. The numbers `m_fLeftPathOffset` and `m_fRightPathOffset` do nothing; that is so in the original.

- **Its target goes first,** when it can be reached and is on the way before the path's end: the creature goes to it.
- **Past that place it turns round,** and then goes the way that it looks. While its action has the tag "Turn" no new order is given.
- **When something stops it** it goes back the other way (0x287AFC). It hears that from [its movement](enemy-movement.md).
- **When the node ends,** the creature is told to stand and look to its target (0x287E84).

**What a hornoad does** by its tree: it goes to and fro on its path, and turns before each end once it has gone past the place 175 units from there. It turns to Samus behind it after a hit, or when it could have reached her for half a second,
and [jumps at her](attacks.md) when that may begin. A hornoad that was made out of view sleeps until it is in the picture.

## Where it goes

The part `CAINavigationComponent` (`ai_navigation.h`, vtable 0x6D6A5C) is between the AI and [the movement](enemy-movement.md). The AI gives it orders (0x1E2360): of what kind, where to look, how much of its speed to
use, to which place. An order takes the place of the one before, or changes only what it says. From its first order on it tells the movement in each step (0x3A1C68) the way to the place, in the plane, the look and
how much.

There is one mode for each kind of order. Ported are the third, [within a path](#within-a-path), the second, [along a path](#along-a-path), and the first, to stand: it goes to the place and stays there. Only those whose AI goes by the settings' speed (the gullugg's does, and the drivel's while it flies, 0x5B0320) slow down for the last bit, so that
they get there exactly (0x3FC430). In a step that would take it past the place it ends there (0x3FC2E0).

It stands while it is dead or its action has the tag "Ignore AI Navigation". That tag can name a joint ("SpeedSampleNode"): when the action lets the creature go, how fast the joint went on average is told to the
mode (0x3A1C68), and one that follows a path goes on that fast. Orders to stand come from `CIdleAction`, from the state `IDLE` (0x25CB30), and when the creature is turned off (0x255894). One that is turned
round by someone else is told to look to that side (in 0x1D7200).

## Hits

The [life part](life.md) tells the AI of a hit.

- **Of every hit** the value `bImpacted` becomes true. Unless the AI's settings say otherwise (their vtable +0x30, 0x5BABA4: not of the Screw Attack), the AI hears of it before it hurts (0x25BC1C): a creature that sleeps wakes,
  and the seconds since the last hit (+0x1AC) begin again. The AI may answer in place of the life part; the gullugg and both hornoads don't.
- **Of one that hurt** it hears after that (0x25BBA0): the seconds since then (+0x1A8) begin again, `bDamaged` becomes true, and the damage is added to `fAccumulatedDamage`.
- `bImpacted` and `bDamaged` are false again after the AI's next step. The damage stays, until the creature is taken into use anew or a node sets it to 0.

Two nodes turn a creature round to its target behind it, by its action for that or, if it has none, at once. **`CTurnWhenImpacted`** (0x281240) does it after a hit; once the action plays, the hit counts as never. **`CCheckDamageAndTurnAction`** (0x293BA0) does it when the damage so
far has come to `m_fDamage`, looked at only in a step in which it was hurt, or when its target could be reached for `m_fTimeToTurn` seconds; both can be the name of a value or a setting. On a path along the ground it doesn't for a target past the path's ends. Once the action plays the damage is 0 again.
Neither turns a creature whose action keeps its angles. No creature whose tree has them is ported yet, so nothing in play does this.

## Along walls

A creature whose settings' +0x99 is 2 goes along walls and ceilings as well as floors: in the first level the moheek (`moheekwall`). How it stands and walks there is in [enemy-movement.md](enemy-movement.md). Its AI differs in these:

- **Its target is there** (0x259580) if the nearest place of its path is neither end of it and the target is on the open side of the wall there. It is within reach if that place is no farther from it than the creature is high and half of what the target is.
- **How far off the target is** (0x5A23B8, 0x5A1714) is measured along the path, from the nearest place to the creature to the nearest place to the target; behind it, the number is below 0. Round a closed path the shorter way counts.
  At a corner the creature is on the line that it looks along. Samus counts by what she touches, if she touches something.
- **Whether it sees the target** (0x5A39D4) is a line from its middle to the target's place that no wall is in, or two, from half its width before and behind it.
- **The path is cut** (0x2590C4) by the node `CSetPathLimitAction`: so far to either side of the place where the creature is then. The first level's script takes the limit off for those whose spawn point names it, so they go to the ends of their paths; the others have the lengths of the tree.

The nodes of the moheek's tree are in `path_behaviors.h` and `value_behaviors.h`. It walks to the end of its path, turns (`CTurnAction`, the action "turn180") and walks back. If Samus has been within reach for 0.8 seconds, no more than 550 off along the path, and nothing is between them, it turns to her
and comes. When it can it rams her: [attacks.md](attacks.md), "The moheek's ram". A hit makes it look to her, if none came in the 1.5 seconds before; it follows her then for a time.

## The ramulken

It (0x78A208, `src/game/world/ramulken_ai.h`) goes to and fro along ground, walls and ceilings, as the moheek of the walls does, with the same nodes. When Samus is within its reach it rolls up and [rushes at her](attacks.md#the-ramulkens-rush-0x78a0f0).

- **Its shell** (0x386364): only a hit on its collider of the kind "body", its soft side, hurts it. Elsewhere a missile, a Super Missile, a Power Bomb, the Beam Burst, the Plasma Beam and the Lightning Armor get through, and nothing else, but for a charged shot while its action has the tag "Crazy". A frozen one is hurt anywhere. The Spider Ball's impulse beats it at once, by a setting (+0x98) that is on unless something turns it off.
- **A bomb** that it meets in its rush ends that, and does it no harm.
- **A blow that throws it back** (0x386114) has its navigation told to a place 500 to the player's side.

## The halzyn

It (0x786B7C, `src/game/world/halzyn_ai.h`) flies to and fro along a path that its level's script gives it. When Samus is over or under that path it flies along it to be level with her, by the drivel's node `CFollowInPathAction`, and [stomps down on her](attacks.md#the-halzyns-stomps-0x786a64). After a stomp it goes back up to its path. When she has left the path, it waits, goes to the end that is the farthest from her, waits there for 7 seconds and flies to and fro again. While it flies it goes by its settings' speed (0x5B0CB8).

**Its arms** (0x5C3A2C) are colliders of the kind "protection", and its middle is one of the kind "body". Only a hit on the body hurts it. At an arm a missile, a Super Missile, the Beam Burst, the Plasma Beam and the Lightning Armor get through, and a charged shot while its action has the tag "Crazy". A frozen one is hurt anywhere.

The nodes that bring a creature back to its path are in `path_return_behaviors.h`. Each looks for a place on the path, and for a way there around walls (`src/game/world/nav_search.h`), for one half as wide again as the creature. It fails without a way, and is done within 50 of the place.

| node | where to |
|---|---|
| `CReturnToPathAction` | the place right over or under it; if none is, the nearest corner. With several lines the nearest, but of a corner the square of how far it is counts, and of a place over it the plain distance (0x2886C4) |
| `CGotoEndOfPathAction` | the corner that is the farthest from its target, or from itself without one |
| `CGotoMiddleOfPathAction` | the same corner, or with `m_bGotoFarEnd` off the middle of the path's first line. That is the middle only of a straight path, as each part's length is measured from the first corner (0x28F764) |

`CWaitRandomAction` is `CWaitAction` with a drawn time on top, up to `m_fRandomOffset`. Neither it nor the way to the middle is in the halzyn's tree.

## The gravitt

It follows the ground, and is seen from the side ([enemy-movement.md](enemy-movement.md), "Seen from the side"). Its tree has it lie in the ground at a place of its own, and come out by the action that the value `sSpawnAnim` names once Samus is no more than 700 off and not below it.
Then it uses its [claws](attacks.md), if it can. Else it goes to her while she is within reach, and to and fro while she isn't. If she is more than 700 off after 5 seconds of that, it goes back to its place and digs itself in. If the place isn't on its path any more, it takes the one where it is then. A hit has it duck into its shell for 3 seconds.

The nodes that it has besides those above are in `goto_behaviors.h`, `value_behaviors.h`, `path_behaviors.h` and `target_distance_condition.h`:

| node | what it does |
|---|---|
| `CGotoTargetAction` | goes to its target, or beside it by an offset, no nearer than both are wide |
| `CGotoSpawnPointAction` | goes to where its spawn point is, looking to where its target was as it began; once there it stands, and goes back when it is 200 off |
| `CGotoBlcPosAction` | goes to the place that a value has; fails when something stops it |
| `CTargetDistanceCondition` | compares how far off its target is, also along x or y alone, or only on one side of it (0x2919D8) |
| `CIsTargetOnLeftCondition`, `CPosOnPathCondition`, `CIsNavPathRegenerated` | whether its target is on its left, a place is on its path, and its path was made anew just now |
| `CIsNewHomeEstablished` | keeps where it is as its new place, once that is good for it (0x5A5578) |
| `CStoreBoolInBlcAction`, `CStoreStringInBlcAction`, `CRandomCondition` | sets a value to yes or no, or to a text; says yes so often |
| `CElectrifiedTimeLeftLessEqualsThan`, `CSetElectrifiedEndAnimAction` | whether being electrified is nearly over; starts the action that ends it |
| `CLogAction`, `CDebugAttackAction` | count, and do nothing else that can be seen |

The tree also asks for an attack `PINCER`, which the gravitt doesn't have.

### The adamant gravitt (0x78619C)

`CGravittAdamantAIComponent`, from Area 3 on, is a gravitt with the same settings, tree and claws. Two things differ:

- **A hit** (0x3F3654) doesn't send it into its shell, wherever it comes from. The Ice Beam does it no harm; the AI lets everything else in. It isn't turned by a hit either, and doesn't note that it was hit.
- **It has [a shield](life.md#the-shield)**, which keeps off what the AI lets in until it is hot through. Behind that it has 5 life by the game's file, so the first shot that gets in kills it. The Ice Beam wouldn't, even if it heated the shield.

## The chute leech

It sits where it was made and does nothing (`CDoNothingAction`) until Samus is in a box around it or it is hit. Then it jumps by the action for the side on which she is, some 590 up, spreads flat and glides down, up to 160 to either side,
back to its place. If she is still there it jumps again. It doesn't go to her: only its actions move it, by the [dummy's movement](enemy-movement.md). `src/game/world/chute_leech_ai.h`: its part has nothing of its own but what a blow is to it (0x5C8664), always a hit, unless it is frozen, and
if it dies of that it is as by a counter in time.

`CTargetDistanceBoxCondition` (0x297A84, `target_distance_condition.h`) asks whether its target is within a box or outside it: so wide, so high, and moved from the creature's place. Each of the three is a number, or the name of a value of the AI, which a script can set for one spawn point.

## The drivel

It flies along a [path](#paths) of the level under the ceiling (`CFollowPathAction`), at the speed of its settings. When Samus is under the path, with no wall between, it screams and comes, 2.5 times as fast, to be over her, and drops acid on her as often as it may: [attacks.md](attacks.md), "The drivel's acid". It stays
[within its path](#within-a-path) meanwhile. It screams only once, until it has gone along its path for 2 seconds again. A hit while she isn't under the path sends it to the path's far end, where it stays for 7 seconds.
`src/game/world/drivel_ai.h`: what a blow is to it (0x5C3960) is always a hit, unless it is frozen, so nothing that it does can be countered.

**The stronger drivel** (0x783B0C, `src/game/world/drivel_stronger.h`) flies along such a path, too, but doesn't scream or come over her: it drops bombs along the way, [attacks.md](attacks.md), "The stronger drivel's bombs". Its settings say how far apart. What a blow is to it (0x5CAD0C) is always a hit, unless it is frozen. Its tree gets one value of its own, how far from her it turns (0x3F2DBC).

At the end of a scream it sags some twenty units under its path: the scream's tag "Flying" ends a frame or two before the scream does, and so long it falls.

The nodes that it has besides are in `level_path_behaviors.h`:

| node | what it does |
|---|---|
| `CFollowInPathAction` | stays within its path, level with its target; its share of its speed grows by 1 a second, and with `m_fBrakeDistance` falls again near there. Changes paths as `CFollowPathAction` does. With `m_bGoToLastTargetPosWhenAbort` it first goes on to where its target was last (0x283F4C) |
| `CGotoFarthestPathSideFromPlayer` | goes to the end of its path that is farther from its target; fails when something stops it |
| `CIsTargetUnderPathCondition` | whether its target is under the path, over it or either, between its ends, with no wall between it and the place of the path that is over it; also whether that place is on the screen, if the file says so |
| `CRotateToPlayer` | turns it to its target and tilts it, the more the farther that is, by the settings with which it also turns as it flies |
| `CSpeedModifierAction` | sets how many times as fast as its settings say it goes |

## The tsumuri

A snail that goes along its wall, round every corner, to the end of its path (`CGotoSideAction`), turns and goes back. `src/game/world/tsumuri_ai.h`, `src/game/behavior/tsumuri_behaviors.h`.

- **Its turn** is not in its animation: "turn180" only shows it. As the action ends it sets off number 147, by which the creature has the same angles with the other signs (0x351C7C), and so it looks and goes the other way. Without that it would step on the spot at the end.
- **Its shell** (the collider "protection") keeps a hit off (0x3717A8), unless it is frozen, or the hit is one of these: a missile, a Super Missile, a bomb, a Power Bomb, the Plasma Beam, the Beam Burst or the Lightning Armor; or it is a
charged shot while the creature is at its craziest. A hit that comes from below goes in as well: one whose surface looks more than 108 degrees away from the shell's top. The other colliders keep nothing off.
- **A hit that hurts it** has it turn round, at most every 1.5 seconds, or leave its trail.
- **How far off she is** it finds along its path from two places, and takes the nearer (0x5B7170): where she stands and her top; or, in the air, her place and her middle.
- **It never rams.** The AI has two rams built in, but 0x371968 doesn't put them among its attacks. The ram's one own function is ported (0x324910).

- **Its trail** of acid: [attacks.md](attacks.md), "The tsumuri's trail". Two nodes of its tree ask whether it may leave one.
- **The one of Area 4** has the same AI and another tree. It leaves acid wherever it goes, and runs when it is hit: [attacks.md](attacks.md), "The acid tsumuri's trail".


## The moto

A beast that walks to and fro on its path (`CPatrolBlcPosAction`), and charges once Samus is on the ground before it, within its reach and with no wall between them: [attacks.md](attacks.md), "The moto's charge". `src/game/world/moto_ai.h`.

**Its front is armored** (0x2F49C4). A hit from the side to which it looks does nothing, unless it is one of these: a missile, a Super Missile, a Power Bomb, the Plasma Beam, the Beam Burst, the Lightning Armor or the Spider Ball's impulse;
or a charged shot while the creature is at its craziest. A hit goes in as well if its surface looks more than some 93 degrees away from where the creature looks. From behind everything hurts it, and it turns round for that.

**The stronger moto** of Area 4 (`CMotoStrongerAIComponent`, 0x788218) is armored a little less far round: a hit goes in if its surface looks more than some 87 degrees away (0x3C93A4). It charges up to three times in a row: [attacks.md](attacks.md), "The stronger moto's charge".

## The rock icicle

It hangs from the ceiling until Samus is in the shape of its spawn point. A second later it lets go and falls. `src/game/world/rock_icicle.h`.

- **The ground** below it is looked for once, as it comes into the level, down to 1000 units (0x3AF798), and it never falls past that (0x36E01C). It breaks there (the action "in"), or on whatever stops it before (0x3AF730).
- **Its top,** by which it hangs, can hurt and be hit only once it is more than 75 below its spawn point (0x3AF96C).
- **A blow** always hits it, and if it dies of that it is as by a counter in time (0x5C86F8).

What the trees of these two ask and no other's does is in `src/game/behavior/target_conditions.h`:

| node | what it asks |
|---|---|
| `CTargetDetectedCondition` | whether its target is on the side to which it looks, with nothing between them that its settings name |
| `CIsTargetOnAirCondition` | whether its target is in the air |
| `CIsTargetInsideSpawnPointShapeCondition` | whether its target is in the shape of its spawn point |
| `CIsAttacking` | whether an attack is under way |
| `CDoDamageToTargetRecievedCondition` | whether it has just hurt its target (the AI's +0x8C0) |

## The machines

`CRobotAIComponent` (0x78B570, `src/game/world/robot_ai.h`) is under the wallfires, the autracks, the autoads and the gunzoos.

- **Its armor** (0x320D34) lets in a missile, a Super Missile, a Power Bomb, the Beam Burst, the Spider Ball's impulse and the Plasma Beam. All else does no harm.
- **Who runs into it** and is hurt by that sets off one of two sounds, and the effect that its settings name (0x320AC0), but not when it was a laser. For a wallfire not when it was the flame (0x3E4B94).
- **A blow** is blocked. It then counts as hit, if it was on its way to Samus (0x3209B0).

**A wallfire** (0x78C174, `wallfire_ai.h`) sits in a wall and doesn't move. It has no part for ice and none for a movement, so it can't be frozen, and there is no counter to it. All that it does is [its flame](attacks.md#the-wallfires-flame-0x78bf44). The black one (0x78BD14) has [a shield](life.md#the-shield), and wakes when it is hit (0x42D3BC).

**Another kind** (0x78C0E8, `wallfire_ball_ai.h`) spits [balls of fire](attacks.md#the-wallfires-ball-of-fire-0x78beb8) in place of the flame, and is like it in all else, but that it does nothing of its own when someone runs into it. Its black one (0x78BC88), of later areas, wakes when it is hit (0x3E4B0C).

**An autrack** (0x782DA8, `autrack_ai.h`) stands on the ground, closed. When it may attack, its tree has it open, and it aims at Samus and fires until it has been without her for too long; then it closes ([its shot](attacks.md#the-autracks-shot-0x782c90)). It has no movement. A counter to its shot does nothing to it, and it doesn't react when the Lightning Armor takes the shot (0x5C4C70, 0x5C4C9C). Any other blow is blocked. The black one (0x782B78), of later areas, has a shield, and wakes when it is hit (0x3C3D7C).

**A gunzoo** (0x7868C0, `gunzoo.h`) flies along a [path](#paths) of the level that is its rail, and closed as long as Samus isn't near. A path that is wider than high lies, each other stands (0x331754). Its laser is [its only attack](attacks.md#the-gunzoos-laser-0x7867a8). Its rail and the rail's two ends are effects of its own, placed by the path's ends (0x331320); it is dark but for the attack. Its movement (0x78694C) turns it by the side that it fires to, and its script hears of a new one (0x2D6C1C); it doesn't go past the place that its navigation has it go to (0x2D6B20). After an attack its tree's node (0x77E74C) has it go on the way that it went before.

**An autoad** (0x782A4C, `autoad_ai.h`, `autoad_behaviors.h`) goes round on its path, along floors, walls and ceilings, and strikes the ground ([its wave](attacks.md#the-autoads-shock-wave-0x782920)).

- **It detects her** when it is on the screen, she is in front of it with nothing between, and its path comes within `m_fDetectionRadius` of her (0x329164). A hit does it too. It gets angry, on the spot, and then runs along the path to where that is nearest to her.
- **It sees Samus** (0x5AF4A4) when one of three lines is free: to her middle, to a little below the top of her and to a little above her feet. Of the ball it is the plain line, as with others.
- **It stalks** (`CAutoadStalkTarget`, 0x2815C0): it turns round when that place is more than 50 behind it, stops when it is within `m_fStalkDistance` of her and sees her, and goes on when she is farther off than `m_fWaitDistance`. With no way to her, and she not in the air, it lets her go.
- **It loses her** after five seconds without a free line, or three off the screen. Then it walks again.
- While she stands behind a rock at the end of its path it runs to and fro there, until the five seconds are over.
- **The black one** of the last areas (0x782808) does all that too. It has [a shield](life.md#the-shield) in place of the armor, and a hit that the shield keeps off only makes it go after her (0x3B1998).

Two nodes of the wallfires' trees are only there: `CSetWallfireFrequency`, and `CCurrentActionCondition`, whether the action of a name goes on (0x28F094).

What a hit on one sounds like is in [audio.md](audio.md#shots-that-hit).

## The glowfly

A bug with a bomb on its back. `src/game/world/glowfly_ai.h`, `glowfly_parts.h`, `src/game/behavior/glowfly_behaviors.h`. There are two: a plain one on a platform, in later areas, and the one of the puzzle in Area 2 ([area2.md](area2.md#the-glowfly)).

- **The one in the tunnels** runs from the hole that it comes out of to the hole that it goes into, and the next one comes. It has two holes that it can go into. Each time its path along the ground is made it looks which of them lies ahead on it and is the nearer (0x3D8908); a hole counts if it is within 40 of the path. It goes in 55 before that place (0x29B6F4, 0x3D8850).
- **It bursts** when Samus is near enough with nothing between the two (nodes of its tree), when its bomb touches her (0x367C44, 0x3679A8), and where it lands after a fall (0x367F54). The action `explode` says when, by the event 193; if it is pushed out of that action, it goes on with it from the same frame afterward (0x367094, 0x367BA4). The burst is [a shock wave](attacks.md#a-shock-wave-0x791e7c) that hurts only her (0x3670EC), with a light that grows.
- **It leaves nothing** once it is to burst by itself (0x366F2C).
- **Ice** stops it, but not once it is to burst (0x3B7590).
- **The plain one** walks on its platform, and has an attack for when it sees her: it turns to her and runs (0x397744, 0x39729C), and bursts within a distance that its settings name, when something stops it (0x3971BC), or when it couldn't get to her for some seconds. If it doesn't see her for some seconds it walks again. The one in the tunnels has this attack too, but its tree doesn't begin it. The plain one is only compared, not seen in play.

Left out: a second attack of the same kind that the tunnels' one has room for, and doesn't put among its attacks.

## The blocking plant

`CBlockingPlantAIComponent` (0x783340, `src/game/world/blocking_plant_ai.h`) fills a niche or a passage. It has no tree, no movement and no attack, and the one state that its settings give it is never begun (0x5CA968).

- **A hit** wakes it. One of the Beam Burst has it play `impact`, also while its [shield](life.md#the-shield) still keeps the shot off (0x3CED70).
- **It dies for good.** Once a hit has killed it, the level's section of the blackboard keeps `_Active` after its spawn point's name as false (0x3CED38, 0x3CE8A0). When its spawn point makes it again, it is put into `relaxdeath`, what is left of it (0x3CEDB8). That action's own event is what lets her through: it turns its body into one that can only be hit.
- **A new try** does nothing to it (0x3CE898).

What a hit on it sounds like is in [audio.md](audio.md#shots-that-hit).

## The blob thrower

A plant that stands still and sends bees at Samus. `src/game/world/blob_thrower_ai.h`; its bees are a swarm like any other, and how they come out and change sides is in [swarms.md](swarms.md#a-blob-throwers-bees). Three are in Area 3.

- **It grows** when she comes near and sinks again when she leaves: its tree asks for a box around it. It sends nothing until something has struck it for the first time, even if that did no harm. One whose script says `bPeaceful` never sends any, struck or not, and shows no nest (0x3B2EF8). Two of the three in Area 3 are so.
- **A swarm** comes when none of its own is alive and has not been for the settings' time (0x5BCD2C), and only while all of the plant is on the screen (0x3B34D4). It comes out on the side that she is on, for which it has two actions (0x5BCDD8). Each side has its own place where the bees begin.
- **The script names its paths** (0x3B283C, 0x3B2C40, 0x3B2B88, 0x3B2798): for each side one to live on and one for attacks, one that joins the sides, and two for the bees of a dead plant. Where a side's path and the joining one are nearest to each other, the bees change from one to the other (0x3B23D0).
- **It watches her** (0x3B25DC). When she is on its other side, it sends the bees over. While they attack they don't go, and it asks again in the next step.
- **Its shield** keeps all off but heat ([life.md](life.md#the-shield)). Each hit of the Beam Burst that it lives through has it twitch, kept off or not (0x3B2DA8, told at the end of a hit through the AI's vtable +0x148).
- **When it dies** (0x3B2DE4) its bees live on, on the paths for that.

## Electrified

Samus's lightning armor electrifies who touches it for some seconds (0x2592F8). When they are over, an action with the tag "Electrified" gives way to the one that `m_sElectrifiedPushEndAnim` names. Going
into the store ends it as well (0x256BD8). Lightning is on it meanwhile, at the joint `m_sElectrifiedFXNode`. What else the armor does is in [abilities.md](abilities.md).

## What scripts give it

`AddBlackboardParam` (0x2571C4) puts a value where the behavior tree reads it, in the section `Params` of a blackboard of its own ([blackboards.md](blackboards.md)). The first letter of its name says of
what kind it is: `i`, `f`, `b`, `s`, `v` (a vector). `AddLandmark` (0x255A14) names a place, and `SetNavPathPolyGenerationType` (0x259D98) says how paths are made.

## Paths

The level's list has paths, by name ([scenario.md](scenario.md)). The level's script gives them to its creatures. `AddPresetLogicPath` (0x257A54) names one for one of the attack's presets, by number. The
gulluggs have one preset, 0, and fly along its paths while they don't attack. `AddIdleLogicPath` (0x256898) names one for creatures whose tree has a `CFollowIdlePathAction`, bosses all
([alpha.md](alpha.md)). A path that the level doesn't have, or a preset that the creature doesn't have, is passed over. Taking a creature into use anew forgets them all.

**Which one it takes** (0x5A22F8, 0x5A1AFC). Those of its preset are gone through once, beginning at a random one. A path with one line whose left and right ends its target is between comes first; of several, the
one whose middle is nearest to the target. If there is none, it is the one whose middle is nearest among the others; and if no path has one line, or there is no target, any.

## Along a path

The navigation's mode 2 (`ai_path_following.h`, vtable 0x6DCA84) follows the first line of a path. The node `CFollowPathAction` of the creature's tree gives that order.

- **The node takes a path** (0x27F570) as it begins, the one that [Paths](#paths) says. If an action has just had the creature move, and that path is behind it, it goes on to the nearest one that is in front of it (0x5A51CC), until
  the one that it would choose is in front of it too. The first direction is the one that it looks to, or toward its target if the file says so.
- **It speeds up** (0x27ED9C): the share of its speed that it asks for grows by 1 a second, from 0. The tag "Ignore Follow Path Action Speed Interpolation" has it ask for all at once.
- **It changes paths** when another is the better one now, and it has been on its own for as many seconds as the file says, or its target is no longer over or under it (0x5A0424).
- **When it ends** (0x27F3E8) the creature is told to stand where it is.

Then the navigation:

- **It begins** (0x406184) at the nearest place on the side that it looks to, or to which the order says (0x5C4300), and goes the way whose next place lies more to that side (0x5C4768). On a path of the type "Once" it
  always goes toward the last place.
- **It goes to a point that runs ahead** (0x406858), at least as far off as its settings say (60 for a gullugg, 120 if the file says nothing), and so cuts the corners. At the end of the line "PingPong" turns round and "Loop" goes on at the other end. Any other path ends
  there: once the creature is within 25 of the last place, or past it, it forgets its order and stands (0x5C49F4, 0x407458). An order may bring a function (+0x1C), which is called once then, or as one that stands comes to rest (0x3FC430); a later order without one leaves it waiting.
- **How fast** is a share of its speed. It comes to the share that it is told by 1 a second, or as the order says, and four times as fast after an action let it go faster than its own speed; that lasts until it is no longer
  faster than 1 / 0.97 of what it is told (in 0x25B630). The tag "Ignore Follow Path Speed Interpolation" has it change at once, and with "Ignore Follow Path" it stays.
- **It looks** to the side that the point is on, and up or down with it if its settings or the order say so.
- **Through walls** it goes if the order says so, between two places of the path and while it is less than 20 from the line through them.

**The way to its path** (0x406184). A creature that begins on a path first goes to the nearest place of it. If the square of the distance is greater than half the greatest side of its collider, so already a few units away, it goes there by a way around walls
([ways.md](ways.md)), which keeps off corners by half that side and what the node's `fRadiusOffset` adds. When there is no way it goes straight there. On that way it looks to the place that the way leads to, or, with `bLookToInitialPathNode` off, to where it goes just then. After
an action that moved it the way first leads on to that side.

For a gullugg that is every time that it takes a path: its collider is 120 by 120, so it looks for a way beyond 7.75. Of the first level's gulluggs, the 23 that were made in a visit to each spawn point begin 59 to 562 away from their paths. After its dive it goes back that way too.

## Within a path

The navigation's mode 3 (`ai_within_path.h`, vtable 0x6DE1E4) keeps a creature on the first line of a path, as near to Samus as that lets it (0x42B93C). In each step it takes the two places of the line that the creature is between, by left and right or by height: the order says which, or that it is the way that the
path is longer. Between those two it goes to where the line is level with Samus, or with a place that the order gives; past them, to the nearer of the two. Less than 200 from there it slows down, the more the nearer it is.

## Steering

The navigation's mode 4 (`ai_steering.h`, vtable 0x6DFEE0) has a creature fly along a path as something heavy does. Its places come one after the other as with the mode for paths (0x445BF4), but it isn't put on the line: it has a speed of its own, which turns toward the next place little by little (0x444E2C). The Metroids of Area 10 have it ([larva.md](larva.md)), and the Baby ([baby.md](baby.md)). The order for it says, besides the path:

- **how fast it may change** in a second, and that this is more when it has to turn back, or before a corner that it doesn't head for;
- **what it keeps off** (0x4456B8): the level's walls, and other things by their layers. Its collider `SteeringRepulsion`, a circle, says how near is near. What touches the circle pushes it away, the harder the nearer it is. Its own colliders don't count;
- **how near a place is reached**, and whether it stops at the last one;
- **whether it keeps to the line** toward a place at a narrow polygon ([ways.md](ways.md)). Beside that line it is pushed back to it, and slower. Only the Baby asks for it.

It turns back (0x444CDC) when its speed goes against the way it wants and isn't small, and only on a path of two places.

## Its life and its death

Its settings name the creature's life ([life.md](life.md)). One whose AI says so (+0x224, on unless a class turns it off) tells its spawn point of its death; else nobody is told (0x2C1CA0).

## What it hears of its actions

The events of an action that are for the AI (41 kinds, [animation-trees.md](animation-trees.md)) come to 0x258084, which every kind of AI asks first and then looks at those of its own.

- **7: another action follows from this frame on.** "Action", from "Frame" on, is begun as an attack goes on with its next part, if what the event says holds (0x5A2448): "Probability", "Player On View Dir", "Check In Combat",
  the target's distances, whether it can be hurt, the way to the end of its path, and which preset the creature is at. One event of the player's files is of this kind: Arachnus's wave ([area2.md](area2.md)).
- **25: a function of its script's is called** with its name, "CallbackName", but only while its state is of the class "AIState". No file of the player's has one.
- **All others** go to the state it is in, which hands them to its tree.

## Not ported yet

- **Of the tree:** that all choose their attacks when a tree begins (in 0x371E48, with the settings' +0x11D), what nodes hear of events, but for an action's 24 (0x371DB8). A node that a script adds (0x27AC1C). The classes of nodes that only other creatures' trees have.
- **Attacks:** 0x5BABF4, and that it chooses another when it waits too long for the one it chose (0x256930, 0x259B00). Who chooses first: [attacks.md](attacks.md), "Taking turns".
- **Paths:** a path
  along the ground, for those who walk (0x25A344).
- **Of its navigation:** what the part hears of its movement and its collision (0x3A1BC0, 0x3A1840) goes to the modes, and those that are ported do nothing with it.
- **What scripts call it for**, its next way to attack after a hit (0x257F68; those ported that attack have one), what it does when a shot of three hits it and it lives (its vtable +0x148, 0x259564, which does nothing in most), and that it is one of four lists' members (0x5414F4, 0x5415B0, 0x54166C, 0x541724).
- **Effects:** of the crazy (0x255EFC, 0x2657FC).
- **Its script's functions:** `PreBeginPlay`, `ConfigureEnemyDef`, `BeginPlay` (0x203D84, 0x25C1AC), and the one when a spawn point made it (0x25C400).
- A target that its own part for it names (+0x198 of the entity); whether one without a model is
  in view (0x1BE718), which ours takes to be.

## Tests

`ai`: a gullugg's part with plain settings and with those of a tree, in drawn surroundings, with drawn clocks and with drawn states that follow. After each step or call all that ours keeps, its values and
its states are compared with the original's, bit by bit; and with a drawn file its tree: which nodes are on, and what each node keeps. The ways to its paths lead through drawn polygons. `patrol`: the node that goes to and fro and those that turn after hits, in the same way, on drawn paths. Paths of several places are without a NaN, as the original never ends with one. What is stood in for is named in the test's head. `crawl`: the nodes and the questions of one that goes along walls, on drawn paths, with a wall between the two or not. `moheek_in_play`: the game itself with a moheek of the first level, which goes up and down its wall and along the floor below, rams Samus, freezes and thaws, and dies.
`within`: the five nodes of the drivel's tree and the mode 3, on drawn paths, with a wall between or not, in the same way. `larvae`: the mode 4, the nodes and the AI of the Metroids of Area 10, with drawn rocks and circles to keep off, orders, places, actions and hits. `drivel_in_play`: the game itself with the first drivel of Area 1: it flies to its path's end and back, screams, comes over Samus and hurts her with a drop; one that misses her goes off at the
ground; missiles kill it. `drivel_stronger` and `drivel_stronger_in_play`: the stronger one, as [attacks.md](attacks.md) says. `gotos`: the nodes of the gravitt's, the chute leech's and the tsumuri's trees, as `crawl`. `tsumuri`: what is told above of the tsumuri, with drawn paths, places, angles and hits. `stronger_in_play`: the game itself in Area 3, with a stronger hornoad that jumps, spits and hurts Samus with both, and dies; and with an adamant gravitt that comes out of the ground and claws, takes no harm from beams, ice and missiles, and dies once its shield is hot through. `tsumuri_in_play`: the game itself with the three of Area 1: each goes to both ends of its path and turns there, and one is hit on its shell and from below; one leaves its trail, which hurts Samus and goes. `motos`: what is told above of both motos and the rock icicle, with drawn places, angles, paths and hits. `moto_in_play`: the game itself in Area 2, with a moto that walks to and fro, charges and hurts Samus, and an icicle that falls once she is under it and breaks. `chute_leech_in_play`: the game itself with a chute leech of Area 1, which waits, jumps to either side and when it is hit; and with a [fan](shots.md). `gravitt_in_play`: the game itself with the first gravitt, which digs itself in, comes out as the ball is near, claws, hides in its shell from a beam and dies by missiles. `hornoad_in_play`: the game itself, without a window, with the hornoads of the first level: one goes to and fro, jumps at Samus and hurts her, turns when it is shot from behind, and dies by
her shots; two that share a path jump at her side by side.
`wallfires`: the flame, the machines' answers, the shield and the two nodes, with drawn times, walls, hits and heat. `wallfires_in_play`: the game itself in Area 2, before a plain wallfire and below the first black one: its times, its flame and what hurts it, and how the shield gets hot, lets a hit in and cools.
`wallfire_balls`: the settings, the attack's times, the ball that it makes and `CSetWallfireFrequency`, with drawn times, places and joints. `wallfire_balls_in_play`: the game itself in Area 3: one spits a ball each second across a shaft, and the ball bursts at the other wall, or at Samus, and hurts her; an electric blow breaks it; missiles beat the wallfire.
`autrack`: the shot with all that it asks for, step by step, with drawn places, walls, times and a drawn screen, and the answers to a blow and to the armor. `autrack_in_play`: the game itself in Area 3: it opens, aims, charges, fires and hurts her, closes without her, and missiles beat it. `gunzoo` and `gunzoo_in_play`: the gunzoo, as [attacks.md](attacks.md) says.
`ramulkens`: its settings, when it may rush, the rush step by step, also with several in one attack, and the answers to hits and blows, with drawn paths, places and settings. `ramulken_in_play`: the game itself in Area 3: one goes over ground, wall and ceiling, rushes at Samus and hurts her; its shell keeps a beam off and its belly doesn't; a bomb stops it, ice holds it as a ball, and missiles beat it.
`halzyns`: its settings, when either stomp may begin, both step by step, and the answers to hits, with drawn paths, places, speeds and settings. `ways_back`: the nodes that go back to a path and the wait of a drawn length, as `crawl`, with ways through drawn polygons. `halzyn_in_play`: the game itself in Area 3: one flies to and fro, stomps down on Samus, hurts her and goes back up; told to, it stomps upward too; its arms keep a beam off and its body doesn't, and missiles beat it.
`glowfly`: what is told above of the glowfly but its wave, its light and its bomb's touch, on drawn paths, with drawn places, times and actions. `glowfly_in_play`: the game itself in Area 2: it runs from hole to hole, bursts at Samus and hurts her, freezes and thaws, takes the other hole once a bomb has opened the floor, and behind it she gets to the tank.
`blocking_plant`: what a hit does to the plant, that its death is kept, and how it comes back, with drawn names and values on the board. `blocking_plant_in_play`: the game itself in Area 2: the ball can't pass it, only the Beam Burst's hits get through, its place is free then, a bomb opens the rock to the tank, and it is still dead when the level is entered again.

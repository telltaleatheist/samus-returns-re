# The first Metroid, and bosses

The first Metroid is an `alphanewborn`, the smallest of three kinds of Alpha: `CCharClassAlphaAIComponent`'s `m_eType` is `Newborn`, `Normal` or `Evolved`. Its code: `src/game/world/boss_ai.h`, `alpha_ai.h` and
`src/game/behavior/boss_behaviors.h`. **Ported so far: it is there, flies its idle path and hurts whom it touches. No fight begins.** Where it comes in the game: [first-hour.md](first-hour.md).

| class | base | what it is |
|---|---|---|
| `CBossAIComponent` | `CBehaviorTreeAIComponent` | everyone who is fought in a place of its own, with a camera and doors |
| `CBaseAlphaAIComponent` | `CBossAIComponent` | what Alphas and Gammas share: the mines |
| `CAlphaAIComponent` | `CBaseAlphaAIComponent` | the Alphas |
| `CBossLifeComponent` | `CEnemyLifeComponent` | a boss's life: nothing goes through it (0x329DA4) |

## How it comes

The level's script does it all. A trigger launches the introduction, three takes in a row. The first take's script turns on the spawn group and asks for the fight's camera at once; the last one's gives Samus back to the player and writes down that the introduction was played.
As the spawn point makes the creature its script names the door that the fight shuts, the fight's camera, its paths, two for each of its three presets, and one path each for the mines and for when it doesn't fight. It also says that it is no **placeholder**: a boss is one from the start (+0x2D), and as long
as it is, its tree does nothing but idle and no hit reaches its AI (0x5A079C).

## What it does without a fight

- **Its tree** ([ai.md](ai.md)) has three branches: idle while its AI is ignored; the idle path while no fight has begun or it is outside its place; and the fight. `CIsInsideSpawnPointShapeCondition` and `CIsInCombatCondition` ask a boss for what it found at its last step (+0x968, +0xA5C).
- **Its place** is a shape of the level that its spawn point names (+0x74, 0x38A128). What is inside (0x25B0FC): for polygons, whose place is in one that is closed; to be wholly inside, its collider may touch no edge either. For another shape, whose collider touches it. Without a shape everything is inside.
- **The idle path** is one of those that the script named, any of them (0x5A54CC). `CFollowIdlePathAction` differs from `CFollowPathAction` in that and in one thing more: it changes paths only after the seconds that its file gives, never because of where the target is (0x5A54C4).
- **The ground under it** (in 0x30BF84): each step a line goes 5,000 straight down, to the first thing on the layer of the level's walls. When that is another collider or another edge than before, it finds the path along that ground anew (its vtable +0x10C). Others take what they stand on (vtable +0x114).
- **It goes as fast as its action moves** while the action has the tag `Flying` (0x5AD820).
- **Its touch** hurts Samus as any creature's does ([attacks.md](attacks.md)).

## What a hit does to it

In this order (0x30CA44):

1. The damage is multiplied by a factor for the weapon and the part that is hit (0x30B218), if that part's kind is `core` or `head`. The 30 factors of each kind of Alpha are tunables (`fCore...`, `fMouth...`, `fGrab...`, [metroid_tunables.h](../src/game/tunables/metroid_tunables.h)); an Evolved has its own.
2. A spin attack (0x1000000) always counts as a hit.
3. Any other part than those two can't be hurt.
4. **Before the fight has begun the damage is 0** (0x2E98E0).
5. Only the Ice Beam, missiles, super missiles and a beam in a weapon boost (0x86, 8) do something. Any other beam bounces off.

A blow of Samus's melee is blocked, unless its action has the tag `Alpha Allow Push` (0x5C1C20). A charged shot during a boss's charge doesn't kill it, as it does other creatures (0x3648F8).

## How a fight begins

Read, not ported.

- **It begins with the camera.** At each step (0x2E941C) the AI looks whether its target is seen within the spawn point's shape (0x2E9034, +0x974) and asks for the fight's camera with that (0x2E7E78). That does nothing unless the camera in use is a `CBossCameraCtrl` (0x1C68B8, vtable 0x6CE038). So no fight starts
  without that class.
- **Then the doors.** Each is locked (0x32F480). If one isn't shut yet the camera waits for it (+0xA64). Once all are, the fight is on (0x2E6DF4, +0xA5C) and the camera becomes the one in use. When the fight is off the doors open (0x32C0A4) and the level's own camera comes back.
- `AddBossDoor` and `AddBossDoorUnlockedOnDeath` name a door (0x2E6C5C; the list +0x8D8), `AddBossCamera` the camera (+0x94C), and two more landmarks its floor and ceiling (+0x960, +0x964).
- **It recovers** by `m_fRecoverLifeSpeed` while Samus is away, if that isn't below 0.
- **When it dies** (0x2E9274, 0x30BE64), and when it is put away (0x2E7B58, 0x30A658), the doors open and the default camera returns.
- Its second and third presets begin at 0.66 and 0.33 of its life (0x3E5654).

## Its attacks

Read, not ported. Its settings make five (0x3E6AD0) and its AI takes them in this order (0x30D780): `RAMMING`, `TRIPLERAMMING`, `MINES`, `SINGLEMINES`, `GIANTMINE`. A newborn begins three of them: the triple ram refuses it (0x5C8558), and the giant mine is for the Evolved alone (0x5C5844). Its ram has six times the weight of either kind of
mines, and both kinds rest for a time after its last attack (`m_fTimeSinceLastAttackToForceMinesAttacks`). A super missile that hits staggers it (in 0x30CA44).

## Not ported

- **The fight:** all of the two chapters above; what scripts ask for it (`AddBossDoor`, `AddBossDoorUnlockedOnDeath`, `AddBossCamera`, `SetBossCamera` (0x2E71E4), `AddBossCameraFloorLandmark`, `AddBossCameraCeilingLandmark`) does nothing and is named in the log. So the door stays open, and the introduction leaves the player no worse off.
- **Of a boss:** its anger (0x2E6A78), its colors by its life (0x2E86D4; at the start 0x2E6F04), its flashes (0x2E7228), its cries at missiles (0x2E97EC), where its arena ends (0x5A0384), and the names under which the fight is kept (0x2E98F8).
- **Of an Alpha:** arenas of several layers (0x30A830; `SetMultiLayerArenaPoly`, `AddMultiLayerArenaLogicPath` and two more, which do nothing and are named in the log), so `CAlphaHasMultiLayerArenaCondition` always says no and `CAlphaCheckMultiLayerChangeAction` never ends; what plasma keeps off (`FX Control`, in
  0x30CA44); how ice slows it (0x309F34); how a hit has it go faster (0x30B9F4); the edges of its spawn group (+0xD20); its mines (0x3909E0, 0x39158C), whose paths are kept.
- **The grip after a counter** (`CGrabComponent`, 0x5A991C): nobody holds it, so `CIsInGrab` always says no. **The DNA** that it leaves (0x3C1884).

## Tests

`alpha_ai`: its settings, what a hit and a blow do, whether something is inside, a boss's step, its ground and its paths for mines, against the original. `ai`: the tree's new nodes. `alpha_in_play`: the game itself, from the trigger on.

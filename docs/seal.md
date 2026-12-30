# The seal and its pool

In each area a pool of acid shuts the way on. The statue beside it, the seal, takes the DNA of the Metroids that Samus has killed, and the pool drains.

## The pool

Its actor (`hazarouspool_surface` in the first level, one of its own in most areas) has a model, a trigger, and `CHazarousPoolComponent` (record 0x790804, table 0x6D7108, 0x8C bytes; the original spells it so). Ours: `src/game/world/hazardous_pool.h`.

- **The hurting is the trigger's** ([triggers.md](triggers.md), "What a condition does"). In the first level it takes from her energy each half second while she is in it: 1 at first, then more each time, up to 14 after five seconds. Once she was out it begins at 1 again. The level's scripts count her in and out and change how the rooms look.
- **Whether it is there** is kept in the level's section of the blackboard, as `entity_LE_HazarousPool_enabled` (0x3A6C40). As play begins, and when the game goes back to a checkpoint, the pool takes what is kept (0x3A6F54): its entity is turned on or off, and with it its trigger and its model. Where nothing is kept
  it stays as the level's file has it.
- **The level is told each time** (`Scenario.EnableHazarous`, with its name and whether it is there), also when nothing changes. The shared script then turns off or on what the level lists as belonging to the pool; the first level's own turns a camera's trigger, `TG_Camera_Teleporter_001`, on when the pool is gone.
- **Draining** (0x3A7340) lasts four seconds. It goes down from standstill, ten units a thirtieth of a second faster with each second. **It is kept as gone from the first moment**, though it is seen and hurts until it is down. Then (0x3A755C) the level's `OnHazarousPoolDrain` is called, by which the first level gives three rooms their setup
  `Hazarous_empty`; the pool is turned off; which seal is in use, and how much it wants, is forgotten ("GAME", `CurrentDNAMechID`, `CurrentDNAMechScenario`, `CurrentDNAMechMax`); and a checkpoint is kept, `AfterDNAHazardousPoolDrained`.
- **Filling** (0x3A72A4) turns a pool on, puts it as far down as it rises in those four seconds, and lets it come up at an even speed. A seal can have such a second pool; the first level's hasn't.
- **Scripts** call `Activate` of the part (0x3A79AC), and `Game.IsPoolActivated` (0x22D938). For what isn't a pool the original's gives back the name that it was given, and so does ours.

While the camera shows it, [the map](minimap.md) follows the camera (0x51053C, 0x510704). **Left out:** that the lower screen's map loses the pool's color square by square while it goes down (0x509054, with 27 KB of the map's squares). The lower screen's panels are locked meanwhile ([menus.md](menus.md), "The lock of the panels"). Its settings name its sound, and a second one, `m_sFanfareSound`, that nothing plays.

## The seal

`LE_ChozoUnlockAreaDNA`, on a platform of its own, `LE_Platform_ChozoUnlockAreaDNA`, as a save station has ([smart-objects.md](smart-objects.md)). `CMetroidDNAUsableComponent` (record 0x792934, table 0x6DBA7C, 0x270 bytes) and its settings, `CCharClassMetroidDNAUsableComponent` (0x7928B4, 0x6DFE6C, 0xCC bytes). Ours: `src/game/world/dna_seal.h`.

- **The level tells it** (0x3F4D24) how much DNA it wants, and three texts that may be left out: the pool that it drains, a camera's file, and a second pool that fills up instead. In the first level it wants one and has no text; then the pool is `LE_HazarousPool`.
- **It is of no use until Samus was shown what it is for** (0x5C2B34): "DNAMechIntroDone" in the blackboard's section "GAME", which `SetHintUseDNAExecuted` sets (0x3F5A44), with a checkpoint, `AfterDNAStatueEnable`. In play the first DNA does that, as soon as she has it ([alpha.md](alpha.md), "Its DNA"); `alpha_dies` plays it.
- **It is found** by `Game.OnDNAMechApproached` (0x235A78, `approach_seal`). If no other seal is in use and this one has no DNA yet, "GAME" now says which one it is and how much it wants. Then the places for as much DNA as it wants light up, one each fifth of a second, each with a flash (0x3F4FB0). Its model has ten.
- **She can use it with at least one DNA**, the item `ITEM_ADN` (0x5C2D50).
- **It takes one after another** (0x3F4024): the first 0.65 seconds into the use, each further one 1.55 seconds after, until she has none left or it has all that it wants. How much it has is kept in the level's section, as `entity_<name>_usedDNA`.
- **While it wants more** she lets go again 1.8 seconds later, and comes back with more. The camera goes around her with a file from its settings, and then with another that goes on (0x2FA4A0).
- **With the last one** it opens, and stays open. The camera goes around her 0.15 seconds later: with the file that the level names, else with that of its settings. 1.4 seconds later the pool begins to drain, the platform stays down for good, and Samus gets all her energy, missiles and special energy back, with the reserve tanks (0x3F4DFC). 4.6 seconds after the last one it is over.
- **After a save or a checkpoint** its model shows what it has (0x3F5F4C).

**What is heard:** a place that lights up, each piece of DNA, and a loop while it takes them, which fades over as long as those that are left will take (0x3F4024).

**Where the next Metroid is:** a seal that wants more chooses a [husk](husks.md) as it lets her go (0x335BF4). If there is one, the camera from its settings that goes on around her begins only then, and she is held until the map has shown the husk's square (0x3F488C, 0x480128). Without one she can go at once. As she uses a seal, a ring that flashes about it on the map ends (0x50FF88).

The function that shows the husk's square has a second kind of end, which the scanner's part begins as Samus has enough DNA (0x3C046C) and which tells that part that it is over (0x3C2004); no seal does that. It is in [alpha.md](alpha.md), "Its DNA".

## Tests

- `seal` compares the seal's part with the original's: told, found, explained, used with too little and with enough DNA, and shown as play begins.

- `pool` compares the pool's part with the original's: kept or not, turned on and off, drained, filled and stepped.
- `level_functions` has `Game.IsPoolActivated`.
- `seal_in_play` plays the first level: the pool hurts her, more and more; she steps onto the seal's platform, it takes her DNA, fills her up and drains the pool, which is gone, also after a save. The test puts the DNA in her inventory, and calls what leads her to the seal.
- `elevator_in_play` has the pool drained before she goes to the elevator.
- `husk_in_play` has the seal of Area 1, which wants more than she brings and shows her a husk.

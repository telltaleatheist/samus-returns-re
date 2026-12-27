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

**Left out:** what the lower screen's map shows of it, beforehand and while it goes down (0x16BF5C, and 0x509054 with 27 KB of the map's squares), what that screen's menu is told (0x480BD8, 0x478138), and its sound, `generic/drenaje_adn.wav` (0x16C948). The part names a second one, `m_sFanfareSound`, that nothing plays.

## Tests

- `pool` compares the pool's part with the original's: kept or not, turned on and off, drained, filled and stepped.
- `level_functions` has `Game.IsPoolActivated`.
- `seal_in_play` plays the first level: the pool hurts her, more and more, drains, and is gone, also after a save.

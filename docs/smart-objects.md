# Smart objects

A thing in a level that the player uses by being in the right place. Its part `SMARTOBJECT` leads to an entity with the part `USABLE`, its own or another. The cartridge has two kinds: a platform that goes down under the player (the ship, the save stations and the places that fill Samus up), and the one that takes
the player back to an area. A third class, for unlocking an area, is in no actor file.

Ours: `src/game/world/smart_object.h`, with the base class whole but for what is named below, and the platform's. What all `USABLE` parts share is in `src/game/world/usable_component.h`, the ship's own class in `src/game/world/ship_recharge_component.h`, a save station's in `src/game/world/save_station_component.h` and those of the places that fill up missiles or energy in `src/game/world/recharge_components.h`; the seal's, the elevator's and the Teleport Station's are in `dna_seal.h`, `elevator_component.h` and `teleporter_component.h` beside it.

| | record, table | size |
|---|---|---:|
| `CSmartObjectComponent` | 0x791F08, 0x6D6654 | 0x108 |
| `CWeightActivatedPlatformSmartObjectComponent` | 0x79211C, 0x6E04F8 | 0x254 |
| `CReturnAreaSmartObjectComponent` | 0x791F94, 0x6DED48 | 0x128 |
| `CUsableComponent` | 0x792D68, 0x6CFC44 | 0x204 |
| `CCharClassUsableComponent`, its settings | 0x79269C, 0x6DA220 | 0xA0 |
| `CShipRechargeComponent` | 0x792C0C, 0x6D7940 | 0x214 |
| `CCharClassShipRechargeComponent`, its settings | 0x792B8C, 0x6DEB7C | 0xC8 |
| `CSaveStationUsableComponent` | 0x792B00, 0x6DC910 | 0x214 |
| `CCharClassSaveStationUsableComponent`, its settings | 0x792A80, 0x6DFFA0 | 0xA4 |
| `CAmmoRechargeComponent`, with the shared settings | 0x792610, 0x6D6AE4 | 0x210 |
| `CLifeRechargeComponent`, the same | 0x792828, 0x6D71A0 | 0x210 |
| `CMetroidDNAUsableComponent`: [seal.md](seal.md) | 0x792934, 0x6DBA7C | 0x270 |
| `CCharClassMetroidDNAUsableComponent`, its settings | 0x7928B4, 0x6DFE6C | 0xCC |

- **The level tells it** (0x39FB0C): whether it is on; three script functions, of which only the first is used (+0x34); the usable entity's name (+0x70; the ship names itself); the player's action as the use begins (+0x74) and as it ends early (+0x78). An empty text leaves what was
  there. Of each action it makes two more names, with "left" and "right" before it. A truth value and a number may follow, which are read and not used.
- **It finds the entity** by that name among the level's actors as play begins, and again whenever it is asked while the entity isn't there (0x39FEBC).
- **Scripts and the usable part call** `SetUseState` (0x39F660: the script function is called with the entity and the player), `OnStartUse`, `RefreshUsableEntity`, and three that do nothing in either class: `OnUseAccepted`, `OnUseDeclined`, `OnUseContinued`.

**At the start of the first level** `OnShipStartPointTeleport` gives Samus an action and calls the ship's `OnStartUse` without a text (0x518A80). The usable part is told that another level follows, here none, and the platform is down at once. Nothing else is seen of it: it keeps the ship from filling her up until she has walked, and the top comes up behind her.

- **The player's movement tells it** (0x2DD420): after each round in which Samus or the ball has ground under it, whose collider that is. A collider called "smartobject" makes the part begin its use (0x39F754), and the movement keeps whose it is (+0x23C). An event of the player's action, 33, then says
  that they are ready (0x2DD5A8).

## The platform

Six states of the same machine as the next section's (0x518DD0). "On it" (0x5BBA08) means that the player's place is over the collider, or beside it by no more than 90% of half their own width, and less than 50 off the height at which they would stand.

| state | what happens | goes on to |
|---|---|---|
| 1 stood on | the player has to stay on it for 0.3 seconds | 2; 4 when they leave |
| 2 goes down | "press"; a material's color passes over to yellow with the square of the action's share, another's fades; the dust ends | once "pressed" plays, 3, as soon as Samus stands still and the usable part takes her; 4 when they leave |
| 3 is down | "pressed" | 4, once the thing can be used again and the player is off it |
| 4 comes up | "release", and the colors go back; the dust begins | 5, once "released" plays; 2 when the player stands on it for 0.3 seconds |
| 5 is up | "released" | 1, when it is stood on; 3 when the thing can't be used |
| 6 finished | "pressed", for good: the level's section of the blackboard has "entity_<name>_finished" | |

- **The ball is made Samus first** (0x518F9C): standing on the platform as the ball asks for her, and her input is off until her action is over.
- **In 3 and 5 its colliders stay where they are**, while in the others they go with its action.
- **Lights and dust show only once the thing was found.**

## The statue

The Chozo statue that gives an ability ([return_area.h](../src/game/world/return_area.h), `CReturnAreaSmartObjectComponent`). By its names it also takes the player back to where an area begins.

- **Two of its materials glow**, one around it and one of its use, each from a dark green that isn't seen to a full yellow-green (0x431118). As play begins both are clear (0x431400).
- **It is used** (0x430FD0) by the action that the level names, with the statue holding the player; without a name from the level it can only be used with an empty one. The glow around it comes within 0.25 seconds, and once it is full it goes again within 2.5 (0x4312AC).
- **An event of the player's action, 37,** lights up the other material within 0.75 seconds (0x431388).
- **Event 89** calls `OnReturnAreaUse` of the level's script (0x431254).
- **Nothing uses the one in the first level:** its actor has no collider to stand on. So all that this part does there is to take the glow away.

## The part that is used

One use goes through numbered states (`src/game/base/numbered_states.h`, 0x6A65F8; the platform has the same machine). A state that is asked for begins at the next step, up to ten of them in one.

| state | what happens | goes on to |
|---|---|---|
| 1 idle | the thing plays its default action | |
| 2 found | its smart object is told | 1 |
| 3 prepares | the player is brought to the thing in one second, in a straight line, at their own height | 4 or 5, as its smart object says so |
| 4 begins | the first action of both | 5, once both are over |
| 5 used | the action of both; what the use does is each class's own | 7, once both are over, or after the settings' seconds |
| 6 leaves | instead of 7's, when another level follows | 7 |
| 7 ends | the last action of both | 1 |

- **State 4 and 6 are passed over** when the player has no such action or can't do it (0x2F9FDC).
- **It asks first** when the settings name a question: its own script shows the text, and calls back with the answer (`OnDialogAccepted`, `OnDialogDeclined`, `OnCanNotUseAccepted`, `OnUseSuccessAccepted`). Declined, the use stops at once.
- **It has to be found** when the class says where the game keeps that (0x2FAB98): then it can't be used until `Discover` is called.

**It may hold the player** as both actions play, so that Samus goes along with it: "Held by a thing", below.

As she comes the HUD's panels are locked (0x2FAED4; [menus.md](menus.md), "The lock of the panels").

## The ship

- **It fills up everything at once as its use begins** (0x3AFC74), not little by little: energy (0x2F9B90), special energy (0x2FAD44), missiles, super missiles and power bombs (0x2F99FC), and each reserve tank that the player has. With all of it full it says so instead (0x5AC738). The use still lasts as long as its settings say, two seconds.
- **Then it asks whether to save** (0x3B0410, 0x3B04EC), once in a use, when the player has read either message. Accepted, the game is saved under the start point "ST_SamusShip" (0x26F074), and the use ends once that is done; declined, it ends at once.
- **On the way to another level** (0x3AFF80) its script's `OnLevelChangeUse` is called. As its actions are over the player's input is off, and once a piece of music has ended, or after 10 seconds, `OnLevelChangeUseEnd` is called and the input is on again (0x3B0570). The part is idle once the player walks.

**It is heard** as it fills her up, and with another loop as it saves (0x3AFC74, 0x3B01E0).

**Left out:** what the upper and lower screen show of it (0x49C9F8, 0x49BAF4, 0x49D358, 0x470424).

Its script shows each message, and asks, by `GUI.LaunchMessage`: [menus.md](menus.md), "The window that asks".

## A save station

The part is on the entity `LE_SaveStation_...`, and the platform is another, `LE_Platform_SaveStation_...`.

- **It asks first**, as its settings name a question, and saves as its use begins (0x4051A0): by 0x26F074, under its own name and with the start point "ST" and what its name has from the first "_" on. An effect that the settings name is on for as long. The use ends with the message once the save is there (0x405740, 0x4053E0).
- **When Samus comes into a level at one** (0x405480), by the station's own script as play begins, the platform is down at once, its effects go off, and the script's `OnLevelChangeUse` is called. Only after Continue at the title does that play a piece of music and turn on one more effect. She stays there until the music has ended, or
  for 10 seconds (0x405750); then `OnLevelChangeUseEnd` is called and the use ends. After a death there is no music, so that wait is over at once (0x0023ADDC says so to the script). She is still
  on the platform then, as the start point's script begins the same (0x14C0C0, whether the level is loaded again or not), and can only go once the action that ends every use, `useplatformend`, is over: about 75 steps.
- **The sign for save stations is in the map's legend** from the first time that one could be used (0x5C3FB4): "savestation" in the blackboard's section "Legend" becomes 2 (0x1E472C). Ours keeps that ([minimap.md](minimap.md), "The legend"); nothing shows it until the map is drawn.
- **As the use ends the HUD is there again** (0x470424).

Ours waits by the same: `music_stream_is_there` in `src/game/world/sound_there.cpp`, for the ship too.

The HUD's panels are locked meanwhile ([menus.md](menus.md), "The lock of the panels"). **Left out:** what else the lower screen's menu is told (0x49ADC8).

## The places that fill up missiles or energy

`LE_AmmoRecharge...` and `LE_EnergyRecharge...`, each with a platform of its own, `LE_Platform_...`. Its place is about 150 below the floor there.

- **It fills up one thing, all at once, as its use begins:** missiles, super missiles, power bombs and the reserve tank for missiles (0x2F99F8), or energy and the reserve tank for energy (0x2F9B8C).
- **With all of that full it says so instead**, and nothing is used (0x5BBBB4 with 0x5AC5A8, 0x5BC214 with 0x5AC6C8).
- **Its sign is in the map's legend** from the first time that Samus tried it, as a save station's: "ammorecharge" or "energyrecharge" becomes 2.
- **An event of Samus's action, 37, lights it up** (0x2DD5A8, then the platform's 0x519C94): three effects of its own shine once, two at the eyes and one around it (0x3A2434, 0x3A7C84). Their names are fields of the class, "eyeglowr", "eyeglowl" and "recharge".

The HUD's panels are locked meanwhile (0x3A2404, 0x3A7C54; [menus.md](menus.md), "The lock of the panels").

## The elevator

`LE_Elevator_...`, with a platform of its own, as a save station has ([elevator_component.h](../src/game/world/elevator_component.h), `CElevatorUsableComponent`). One whose name has "_up" in it goes up, any other down (0x5BF5BC); as she arrives from the other level it is the other way around (0x5BF5EC).

1. **She steps onto the platform.** The level's script is called before anything else, `Pre` with the platform's name (0x3C73D8). It says which shaft of the map belongs to this elevator (`GUI.ElevatorSetTarget`) and shows the map of the world. Then comes the question.
2. **No** (0x3C7790) closes the map and she can walk off. **Yes** opens the elevator; from here on she doesn't hear the pad (0x3C7434).
3. **An event of the elevator's own action, 89, begins the ride** (0x357CBC, 0x3C75E8): the function in the platform's settings is called with the platform, Samus and the elevator, and that loads the other level. The event goes to the usable part of the entity whose action it is, else to its smart object, which passes it on while it is in use (0x3A0520, 0x519C00), else to the player's movement.
4. **There she starts on the other elevator**, which plays the end of its ride, with the energy, missiles and items that she had. As that is over she hears the pad again (0x3C7678), the HUD comes back, and a checkpoint is kept under the level's name (0x3C7364), so Continue leads there.

**Left out:** an elevator inside one level (`GUI.ElevatorStartUseActionStep1InnerArea`, 0x2450A8), and the picture of an elevator while the level loads (`Game.SetLoadScreenType`, 0x23318C, with 0x113DF8 and 0x110918): ours shows no loading screen.

**The ride itself** is about 800 to 900 units long, down or up, before the other level comes, and as long again there. Samus goes along with it all the way, as it holds her.

## Teleport Stations

`LE_Teleporter_...`, with a platform of its own as a save station has ([teleporter_component.h](../src/game/world/teleporter_component.h), `CTeleporterUsableComponent`).

- **It has to be found first**: in the first level by a trigger's script (`Game.OnTeleportApproached`, 0x237778), in Area 1 by an actor of its cutscene ([cutscenes.md](cutscenes.md)). Then its level is kept under its name in the section `teleport_locations` (0x3FB97C), and it begins to shine (0x3FACBC): two of its model's colors change in half a second.
- **It can be used once she knows another one** (0x5C36A4, 0x5C3744). It looks that up as the level begins or she is put back (0x3FB478). Until then the platform stays down and nothing asks.

1. **She steps onto the platform**, and it asks.
2. **Yes**: her action begins, and the game's lower screen shows the map to choose on (0x3FAFA4, 0x499C24). Ours chooses by buttons on the whole map: [map-view.md](map-view.md), "The choice of a Teleport Station".
3. **What was chosen comes back by the station's script**: `OnTeleportAccept` with the name and the level (0x3FB110), or `OnTeleportCancel`, which ends the use (0x3FB270). What is broken for good in this level is kept then (0x3FB6F8).
4. **Event 89 of its action begins the ride** (0x3FB714): the script's `TeleportToDestination` loads the other level, at that station's start point.
5. **There she comes out**, and as that is over a checkpoint is kept (0x3FB404), as the elevator does.

Who begins at a station's starting point without knowing another station stays in it: it can't be used then (0x5C3744), so its use never comes to the end that lets her go. Only a try that puts her there comes to that; a ride goes to one that she knows from one that she knows.

**Left out:** the first time's lesson about touching the map (state 0x16 of the menu), which says nothing that is true here.

## Held by a thing

[grab_component.h](../src/game/world/grab_component.h), `CGrabComponent`. One entity holds another: each has the part, one leads and the other goes along. It is the same part by which the melee has hold of a Metroid after a counter.

- **The player's action says whether.** When it has the tag "Grabber Track" the usable part asks for a hold (0x2F9FDC, 0x2BDBEC) in place of starting the actions. So the elevator holds her as it goes (`useelevator`), and the ship and the places that fill her up do as the use ends (`usechargeend`). **A save station never does:** its actions haven't got the tag, and she stands on its platform like on any ground.
- **It begins in her next step** (0x2C0060, 0x2BF120), unless one of the two is held already, or she is dead or about to go (0x5A9860). Both actions start; both movements, her input and every other AI are off (0x26CE84), but the Baby Metroid's ([baby.md](baby.md)). The other's action has to have the tag "Grabbed Track".
- **In each step** the thing moves as its action does (0x2BEC74), her action is set to the same name and moment as the thing's (0x2BE13C), and she is put where it holds her (0x2BE84C): at the joint `DC_Grab` of its model, or on its place, as `m_eLinkModeAsGrabber` in its actor file says (0x2BE2C8). Who asks may give that a time, in which she comes there little by little; a usable part gives none. An action can say "Ignore Grab Movement" or "Ignore Collision".
- **It ends** as either action is over or has another tag (0x2C02BC). She is put on the ground when there is some close below (0x2C5660, 0x345F14), and all that was off is on again.

### The melee's hold on a Metroid

A counter ([melee.md](melee.md), "A counter against a boss") only makes the creature ready. A shot that hits it then begins the hold.

- **Which hold** (0x5A92D0): its actor file has a list, each with whom it is for, the actions and two ranges. The first that fits is taken: for her class, let by its AI (vtable +0xD4; an Alpha's always does), and with her in reach.
- **In reach** (0x5A93D8): they look at each other, or both away; she is within the range's box around the joint `DC_Grab`, where that is as the action begins; and neither is in the air when the range says so.
- **Ready** (+0x40, +0x44) is looked at anew in each step (the beginning of 0x2C0060), and ends (0x2BFD7C) when she is out of reach or the creature's action has no longer the tag "Can Be Grabbed". From "attacksynchrofail" it goes on in "attacksynchronograbfail" at the same moment.
- **What hits it** (0x2C08A0, 0x5A9688) begins the hold: also a shot of hers, whose shooter counts. She must be within both ranges, and may not hang. Its AI has a word too (vtable +0xD0): a Zeta is held only by a hit at its core, an Omega only by one in its open chest. When that same hit kills it, the hold is taken back (0x2BFE08).
- **The camera** goes around the creature by a file that event 117 of its action names ([scene.md](scene.md), "A file that moves the camera").
- **Meanwhile** she can fire: each shot but those of kind 2 shakes the camera toward the other, with the effect that the creature's file names (0x2BFEBC). A hit anywhere on it counts, with factors of its own ([alpha.md](alpha.md), "Held after a counter").
- **She has one ability alone** (0x2BF4B4). The Phase Drift and the Scan Pulse can't be used in any hold. In one that ends her shots (+0x17 of the hold; a thing's never does), she has the Beam Burst, as with a Gamma, or
  by another byte (+0x18) the Lightning Armor, and that one is chosen for her. With the Lightning Armor she can't charge her gun either (0x5A9388). As the hold ends, however it does, all may be used again and the
  ability that she had chosen before is chosen again (0x2C03F8), unless she has chosen one meanwhile, used one or turned it off, or all went off, as when she dies ([abilities.md](abilities.md)); and with no Aeion at all each that is on goes off.
- **It ends early** when she is hurt so that she plays an action for it, or dies (0x38493C, 0x383D14). The AIs are told of the beginning and the end (vtable +0xD8, +0xDC).

- **Room for a Zeta's scene** (0x2BE538): event 88 of the action has both pushed to the middle of its arena, or "OffsetX" past it to where the Zeta looks, in "Time" seconds. Only when the one that leads is a Zeta.

- **The camera** that shows is where it wants to be in its next step, if it is METROID, in place of easing there (0x2BF358, vtable +0x3C, 0x337338).

**Left out:**

| what | where |
|---|---|
| how far above the ground each may be, as no file of the game's says | 0x5B24AC |
| the list of all these parts, and a script's "GrabbedCharClass" | 0x2BEBC4, 0x2C0954 |

What its settings say of each kind of creature (0x3B5FD4) is read already.

As long as one holds another, a camera that looks aslant sees as far as any (0x2BF120, 0x2C02BC; [scene.md](scene.md)). The number from before is kept by the part (+0x30) and given back at the end.

## Left out of the smart objects

- of the base: the scenario's list of such parts (its +0x14; 0x3A0358, 0x3A0474).

**Tests:** `holds` has the part's steps, and `countered` who can be held and when, against the original; `alpha_grip` the melee's hold in play. `level_start` has both classes among made-up actors, told and called by scripts, 100 runs. `usables` compares the shared part, the ship's, a save station's, an elevator's, a Teleport Station's and the two of the places that fill her up with the original's, on drawn settings, requests and players, and `platforms` the platform's: what is asked of the actions and the scripts is noted down,
not carried out. `new_game_in_play` has the ship itself: with too little energy and too few missiles Samus walks onto it, is filled up, is asked whether to save, saves by A, and walks off again. And a save station: it holds her after Continue, she walks off it and back on, it saves, she walks off, and the next Continue leads there. Then a place for missiles and one for energy: put beside each, she walks onto it, is filled up, the effects shine, the HUD counts up, and she walks off. `teleporter_in_play` has the ride from the first level to Area 1 and back, with the choice: B, the stick, A, the checkpoints, and a block that stays broken. The station of Area 1 is made known by hand there; `plants_in_play` has Samus come into its room, where its cutscene finds it. `elevator_in_play` has the whole ride, by the pad: no, walking off and on again, yes, down to `s010_area1`, off and on again there, back up, a save and Continue. It takes the pool away that hurts her there, which in play the seal drains. Event 89 itself is only tried there, not compared. It also has that Samus is where the elevator holds her in each step that it moves, both ways; `new_game_in_play` that the ship and both places hold her, and that a save station doesn't. `holds` compares the hold with the original's: two entities that ask, step, are renewed and left behind, on drawn places, actions, movements and AIs, in a level without walls; the animation parts are stood in for by a clock with tags, and no model has the joint. `stands` compares how she is put on the ground.

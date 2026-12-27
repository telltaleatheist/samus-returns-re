# Smart objects

A thing in a level that the player uses by being in the right place. Its part `SMARTOBJECT` leads to an entity with the part `USABLE`, its own or another. The cartridge has two kinds: a platform that goes down under the player (the ship and one more actor), and the one that takes
the player back to an area. A third class, for unlocking an area, is in no actor file.

Ours: `src/game/world/smart_object.h`, with the base class whole but for what is named below, and of the platform's class what the start of the first level needs. The `USABLE` parts aren't ported.

| | record, table | size |
|---|---|---:|
| `CSmartObjectComponent` | 0x791F08, 0x6D6654 | 0x108 |
| `CWeightActivatedPlatformSmartObjectComponent` | 0x79211C, 0x6E04F8 | 0x254 |

- **The level tells it** (0x39FB0C): whether it is on; three script functions, of which only the first is used (+0x34); the usable entity's name (+0x70; the ship names itself); the player's action as the use begins (+0x74) and as it ends early (+0x78). An empty text leaves what was
  there. Of each action it makes two more names, with "left" and "right" before it. A truth value and a number may follow, which are read and not used.
- **It finds the entity** by that name among the level's actors as play begins, and again whenever it is asked while the entity isn't there (0x39FEBC).
- **Scripts and the usable part call** `SetUseState` (0x39F660: the script function is called with the entity and the player), `OnStartUse`, `RefreshUsableEntity`, and three that do nothing in either class: `OnUseAccepted`, `OnUseDeclined`, `OnUseContinued`.

**At the start of the first level** `OnShipStartPointTeleport` gives Samus an action and calls the ship's `OnStartUse` without a text (0x518A80). There the original tells the usable part that the use begins (its table +0x88), and the platform goes into state 3 of 7 (0x6A8750). Nothing is seen of it: it keeps the ship from offering
its use until Samus has moved.

**Left out:**

- of the base: the player is moved to the entity by their interpolation part (0x2BDBEC); the player's movement keeps whose smart object it is (its +0x23C, 0x2DCE28) and calls the part as they stand on it (0x39F754); the scenario's list of such parts (its +0x14; 0x3A0358, 0x3A0474); two questions passed on to the
  usable part (0x3A0520, 0x3A0578);
- of the platform, all from its usable part on: its states (0x518DD0, 0x519CF4, 0x519C84), what the blackboard keeps of it (0x519A8C, 0x519A3C), its lights (0x519F64, 0x51A040) and its dust, and 0x518B84, 0x518C00, 0x519C00, 0x519C94.

**Tests:** `level_start` has both classes among made-up actors, told and called by scripts, 100 runs. `new_game_in_play` has the ship itself.

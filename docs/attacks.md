# Attacks: how a creature hurts who touches it

A creature hurts Samus by touching her. Two parts are needed for that. Hers finds who touches her (`CDamageComponent`, `damage_component.h`) and asks the toucher's attack part. That one, `CAttackComponent`
(`attack_component.h`), knows how much it hurts, makes a [hit](life.md) of it, and gives that to her life part. The entity keeps the attack part at +0x180.

| class | made from | where it is |
|---|---|---|
| `CAttackComponent` | `CComponent` | `attack_component.h` (0x79A9BC, vtable 0x6CEF98, 0xA0 bytes) |
| `CAIAttackComponent` | `CAttackComponent` | `ai_attack_component.h` (0x79A930, vtable 0x6D110C, 0x1EC bytes; the entity keeps it at +0x190 as well): creatures with an AI, which choose among attacks |
| `CDamageComponent` | `CComponent` | `damage_component.h` (0x78EA70, vtable 0x6CF2BC, 0x50 bytes): of one who can be hurt by a touch |
| `CAttack` | `CTypedObject` | `attack.h` (0x77B898, vtable 0x6E0704, 0x10 bytes): one of those attacks. The base does nothing |
| `CTsumuriAttackComponent`, `CSwarmAttackComponent`, and eight of bosses and others | `CAttackComponent` or the one above | not ported |

Their settings are a `CCharClassAttackComponent` (0x78E48C, vtable 0x6DA070, 0xB8 bytes), apart from the first two of the last row, which have more. A creature whose attack part isn't ported has its settings, but hurts nobody.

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

## Not ported yet

- **Samus's melee attack:** while her gun part is at one (+0x148), no collider on an enemy's hittable layers hurts her (in 0x2EDFC8).
- **Samus's counter:** in 0x2E58C4, at a melee attack or a counter her gun part is asked first (0x34BF3C), and may stop the attack.
- Who else is told that it hurt someone (+0x48, with 0x2E53B4 and 0x2E55BC). The one found is the creature's navigation (0x3A1840), whose ported modes do nothing with it.
- At an attack's end: that it no longer waits for its turn (0x15D4F0) and that its AI lets go of the attack (0x256B58).
- That one that an interpolation part shows elsewhere is taken to be there (0x5E2FA0).
- Of `CAIAttackComponent`: what a counter does to the creature (0x325634), for which scripts give two actions and a time ("SetAttackFailParams"), and that attacks hear how a step of the movement ended (0x3253D0, 0x325560).
- That creatures take turns to attack (0x255EA8), and that an AI remembers its last ten attacks (0x25794C).
- Of `CAttack`: its settings (`CCharClassAttack`, 0x77BAC8), so its action and its pause (0x5E26D4, 0x5E28E8), and the choice among attacks (0x5E19D4, 0x258794, 0x256930). Until an attack is chosen none begins.

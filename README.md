# Soldier Brain

An experimental combat AI for Arma Reforger. It replaces the base game's decisions for infantry with one "brain" per soldier: he only knows what he sees, hears or is told, picks one decision at a time and sticks to it.

This is work in progress. Things break, and the test code is still in here.

**State on 2026-12-29:** the newest changes (speed, friendly fire, where men look, grenades) compile, but they were still in their first test fight when they were pushed. Expect surprises there.

## Open it in Workbench

1. Clone this repository.
2. Start Arma Reforger Tools, add the folder as an existing project (choose `addon.gproj`) and open it. It only needs the base game.
3. Open the world `worlds/SoldierBrainTest/SoldierBrainTest.ent` in the World Editor and press Play. A US squad on Arland walks into a Soviet group that garrisons a house in Arleville.
4. After changing a script, reload the scripts and look in the log for `Can't compile`. If it is there, your change is not running.

`resourceDatabase.rdb` is written by Workbench and is not in the repository.

To use the AI in another world, add a `SLB_BrainComponent` to an AI group. It has settings for doctrine, experience, garrison and debug. Groups without it keep the AI of the base game.

## Turn the debug on

- **For everything:** set `s_bOn = true` in `scripts/Game/SoldierBrain/SLB_Debug.c`. It shows above each man what he is deciding, draws lines, and writes to the log. It costs frames, so turn it off before measuring speed.
- **For one group:** tick "Debug" on its `SLB_BrainComponent`. The test world has this on already.

The other switches in `SLB_Debug.c` are for measuring: `s_bTimes` logs how long each part takes, and `s_bBaseGame` gives the groups the base game's AI to compare with. Log lines start with `[SLB ...]`, for example `[SLB FIGHT]` or `[SLB FRIENDLY]`.

## How the scripts fit together

All of it is in `scripts/Game/SoldierBrain`.

1. `SLB_BrainComponent` sits on the group and gives every man a brain.
2. `SLB_Brain` belongs to one man. It asks every `SLB_Decision` how much it matters right now (`Rate`), and the highest one runs. The list is in the constructor.
3. The decision tells `SLB_Body` (move, stance, look) and `SLB_Gun` (aim, fire) what to do.
4. The behaviour tree `SLB_Soldier.bt` carries that out through `SLB_ActTask`, which is in `SLB_Body.c`.
5. `SLB_Squad` hands out jobs. A man does his job through the decision `SLB_DoTask`, and staying alive still comes first.

The base game's own decisions are switched off in `SCR_AIUtilityComponent.EvaluateBehavior`, at the end of `SLB_Body.c`.

| Files | What they do |
| --- | --- |
| `SLB_Knowledge` | What a man believes about each enemy, which can be wrong |
| `SLB_Decisions`, `SLB_Skills` | Most decisions: cover, fire, move, reload, peek, lean |
| `SLB_Cover`, `SLB_Adjust`, `SLB_ArmPose` | Reading cover, small changes of position, blind fire poses |
| `SLB_Gun`, `SLB_GrenadeWatch` | Aim, bursts, the friendly fire check, following a grenade |
| `SLB_Attack`, `SLB_Withdraw` | Fire and movement of a group, and falling back |
| `SLB_CloseCombat`, `SLB_Tasks`, `SLB_Stairs`, `SLB_WindowFrag` | Breaching, clearing rooms, stairs, grenades through windows |
| `SLB_Defend`, `SLB_FiringPosts`, `SLB_ManHouse`, `SLB_Roof`, `SLB_Supply` | Garrisons |
| `SLB_WalkMap`, `SLB_Navmesh`, `SLB_Holes` | The map of a house, made by traces for any building |
| `SLB_Commander`, `SLB_CommandedGroup`, `SLB_CommandData` | Optional high command, one per faction |
| Files ending in `Test`, `SLB_Perf`, `SLB_LookLog` | Tests and measuring |

## Good to know before changing something

- It should work in any building. Don't write rules for one particular house.
- Men may only use what they saw, heard or were told, never the real position of an enemy.
- To check whether a man has arrived, use `SLB_Utils.IsAt`. It also looks at the height, which matters on stairs.
- For the height of the ground, trace it. `GetSurfaceY` gives the terrain, and pavement can lie well above that.
- Many searches use traces. Doing a whole search in one frame makes the game stutter, so spread it over frames or share the result.

## Still open

- Attackers give up on some rooms in the large apartment blocks.
- AI can't climb ladders, so places that need one stay empty.
- Militia as attackers and fights on a dedicated server are not tested. Soviet attackers have hardly been tested.

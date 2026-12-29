# Soldier Brain

An experimental combat AI for Arma Reforger. It replaces the base game's decisions for infantry with one "brain" per soldier: he only knows what he sees, hears or is told, picks one decision at a time and sticks to it.

This is work in progress. Things break, and the test code is still in here.

## What is in it

- Cover, leaning, peeking and blind fire
- Squads that bound forward one team at a time
- Breaching doors, clearing rooms and fighting up stairs
- Garrisons that man the windows, doors and stairs of a building
- An optional high command that passes on radio reports and sends squads to help

## Try it

1. Add this folder to Arma Reforger Tools (Workbench) as an existing project. It only needs the base game.
2. Put a `SLB_BrainComponent` on an AI group. There you choose doctrine, experience, and whether the group garrisons a building.
3. Turn on the debug option in the same component to see above each man what he is deciding.

The code is in `scripts/Game/SoldierBrain`. A good place to start reading is `SLB_Brain.c`, then `SLB_Decisions.c`. The files ending in `Test.c` are test setups.

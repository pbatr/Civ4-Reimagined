---
name: simulate-games
description: Let two versions of the Civ4 Reimagined AI play real games and wars against each other, without the game itself, to find out whether a change makes the AI stronger. Use this whenever someone wants to test, compare, verify, tune or improve AI behaviour in this repository (combat, city targets, production, siege, diplomacy, economy), asks "does this change help?", wants to try different values for an AI setting, or wants to know what the AI really does in long games, even if they don't say "simulation". Also use it before claiming that any AI change is an improvement.
---

# Simulate games

`Tests/arena.py` lets four AIs play on small maps with the real game code. Two of them use the experimental change and two don't. Every map is played twice with the sides swapped, and the result is how many more cities the new AI ends up with. `python3 Tests/arena.py --help` explains every option.

It runs on Mac and Linux and needs clang++, but not the game. Everyone shares one small continent, or with `--islands` everyone has an island of their own.

## Steps

1. **Find out what the AI does before changing it.** Ideas from reading the code are often wrong. Print something at the decision (see "Look inside a game") and count how often it happens.
2. **Put the change behind a switch**, so both versions exist in the same build:
   ```cpp
   if (EXPERIMENT(getOwnerINLINE(), 1)) { new code } else { old code }
   int iShare = EXPERIMENT_VALUE("SHARE", 10); // --set SHARE=20 changes it for both sides, so use it inside an experiment
   ```
   Give each idea its own number. They can then be tested alone (`1 2`) and together (`1,2`), because mistakes can hide each other. Keep the file's encoding (Windows-1252) and line endings.
3. **Check the setup:** `python3 Tests/arena.py war none --maps 5` has to give a lead of exactly 0.
4. **Screen with wars:** `python3 Tests/arena.py war 1 2 1,2`. This takes a few minutes and catches bad ideas early. If both sides are exactly equal, the experiment never did anything: check that the code is reached before you conclude that it doesn't matter.
5. **Judge with full games:** `python3 Tests/arena.py full 1`. Wars start with a finished army, so they miss everything about building, paying for and gathering one. The two can disagree, and full games are closer to what players see.
6. **Repeat strategic changes in big games:** `python3 Tests/arena.py big 1`, for decisions about war, budget, settling or the economy. 18 civilizations play on the biggest Totestra maps, at Emperor difficulty and Online speed and without trading technologies. Small maps don't show how upkeep, distances and many neighbours change the result. This needs Python 2.7 or PyPy 2.7 (`--python2`) and takes hours, so start it in the background.
7. **Confirm on new maps** with `--first-map 1001`. Decide beforehand what counts as success, such as "ahead on the new maps too, and the lead over all games is at least twice its error". After trying ten ideas, one of them looks good by luck.
8. **Finish:** if it holds up, remove the switch, write the change cleanly and add a unit test in `Tests/`. If it doesn't, remove it and report that too. The DLL doesn't compile while an `EXPERIMENT` is left in the code, which is on purpose.

## Read the results

- `+-` is the standard error. A lead below twice that is within chance: call it "no measurable difference", not "slightly better".
- 200 full games give about ±0.4 cities, so they only show leads of about 0.8 or more. Four times as many games halve the error.
- Interim results swing a lot. Leads of 0.9 after 80 games have ended at 0.1. Don't stop early because a number looks good.
- To combine runs, weight each by 1/error². The new error is 1/sqrt(sum of the weights).
- Look at the other lines, not only the lead. If a change was meant to stop weak sieges but "never strong enough" stays the same, the lead is probably luck. If sieges succeed more often but there are fewer of them, the gain may cancel out.
- Simulated games have to start like the real game. Until January 2027, the big Totestra maps had no resources at all, and nobody noticed because everything else looked normal. Make the maps with `Tests/mapscripts/make_map.py`, which places the resources before the script chooses the starting positions. About 650 to 770 resources are normal for 18 players. Still missing: 84 of the 222 random event triggers ask a Python function first, so they never happen here.
- Take every `PROBLEM` line seriously. Earlier results in this project were worthless because the armies were disbanded in the first turn, and nobody noticed until much later.

## Run it well

- Start long runs in the background and report progress every few minutes, including when nothing has changed. The script prints a line after every fifth of the games.
- As a guide with 8 workers: 120 wars take 2 to 5 minutes and 200 full games 8 to 25, depending on what else the computer does. Use fewer `--workers` when it is busy. That doesn't change the results.
- You can change and build the code while games run, because the script works with a copy. Don't change `Assets/xml` meanwhile: the games read it when they start.
- If you copy the repository to work on it, delete `Tests/build` in the copy. Otherwise it keeps using the code of the original, and every experiment ties.

## Look inside a game

```sh
python3 Tests/run_tests.py --fast arena_game    # builds Tests/build/fast/tests
SHOW_TURNS=1 PLAY="ERA_CLASSICAL 260 41" Tests/build/fast/tests Tests/fixtures/xml "Civ4 Reimagined/Assets/xml" arena_game
```

`PLAY` is the era, the number of turns and the map. `SHOW_TURNS=1` prints cities, units, technologies and gold every turn, and `SHOW_LOG=1` the AI's log and every battle. `WAR=1` plays a war as in `arena.py war`. `EXPERIMENTS=1` turns an experiment on for all four players, or only for two of them with `ARENA=1`.

For anything else, add a temporary `printf` where the AI decides, with the turn, the player and the numbers it uses. Then run 8 or so maps in parallel and count. Check a few raw lines before you trust a summary: wrong columns have led to wrong conclusions more than once.

A single game proves nothing. Use it to understand a behaviour, and the arena to judge it.

## Before committing

Run the unit tests with `python3 Tests/run_tests.py` and with `--sanitize`, which also finds memory errors.

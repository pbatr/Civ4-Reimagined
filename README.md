# README #

Civ4 Reimagined is an extensive overhaul for Civilization IV: Beyond the Sword by Pierre Batram and Nils Batram.

### List of Features ###

* List of features: https://forums.civfanatics.com/threads/civ4-reimagined.569959

### Installation ###

* Get the latest stable version here: https://forums.civfanatics.com/resources/civ4-reimagined.25132
* Unpack into your Beyond the Swords/mods folder.
* Alternatively clone this repository into Beyond the Swords/mods folder. In that case you have to manually add the Varietas Delectat graphical modification (see below).

### About this repository ###

The ["Varietas Delectat v9.2 Cheetah edition.FPK"](https://forums.civfanatics.com/threads/graphic-mod-varietas-delectat-v9-2-civ-specific-unit-sets.237192/) has been omitted from this repository due to file size limitations and needs to be placed into Civ4 Reimagined\Assets. You can download it here: https://sourceforge.net/projects/civ4bat/files/Varietas%20Delectat

### Unit tests ###

`python3 Tests/run_tests.py` compiles the DLL's sources together with the tests in `Tests` and runs them, without starting the game. It needs clang and Python 3 on Linux or a Mac (`xcode-select --install`). GitHub runs the tests on every push that changes the sources, the XML files or the tests.

To add a test, write a `TEST` in one of the `Tests/test_*.cpp` files or in a new one. Graphics, sound, Python and the map scripts do nothing in the tests. Files that belong to the base game are replaced by short stand-ins in `Tests/fixtures`.

`python3 Tests/arena.py` lets two versions of the AI play against each other, to find out whether a change makes it stronger. `.claude/skills/simulate-games/SKILL.md` explains how to use it.

`python2.7 Tests/mapscripts/test_totestra.py` makes maps with the Totestra map script and checks them, also without the game. It needs Python 2, for example `docker run --rm -v "$PWD:/mod" -w /mod python:2.7 python Tests/mapscripts/test_totestra.py`.

### CvGameCoreDLL (Civ4 SDK) ###

This directory contains code originating from the Civilization IV
CvGameCoreDLL SDK (© Firaxis Games / 2K Games) plus modifications.

This directory is NOT licensed under GPL-3.0 as a whole.
See /THIRD_PARTY_NOTICES.md.

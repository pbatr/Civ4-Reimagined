#!/usr/bin/env python3
"""Lets two versions of the AI play against each other, to find out whether a change makes it stronger.

Usage: python3 Tests/arena.py war|full|big EXPERIMENTS ... [--maps N] [--first-map N] [--era NAME:TURNS ...] [--techs TECH]
                              [--islands] [--set NAME=VALUE ...] [--workers N] [--python2 PROGRAM]

war   Short wars between finished armies. Fast, but nobody has to build up an army first.
full  Whole games of 260 turns from the classical era on.
big   Whole games of 250 turns with 18 civilizations on the biggest Totestra maps, at Emperor difficulty and Online speed and
      without trading technologies. Half of the civilizations use the experiments. Needs Python 2.7 to make the maps, and
      15 to 30 minutes for each game.

EXPERIMENTS are the numbers of the changes to turn on, such as 1 or 1,3. Each argument is one version, and each version plays
against the AI without experiments. In the code: if (EXPERIMENT(getOwnerINLINE(), 1)) { new code } else { old code }
"none" plays the same AI against itself, which has to end with a lead of exactly 0.

Every map is played twice with the sides swapped. The lead is the average number of cities more than the AI without
experiments, and +- is its standard error.

--maps       Maps for each era (default: 30 for war, 100 for full, 20 for big). Two games each.
--first-map  Number of the first map (default 1). Use other maps to confirm a result.
--era        Default: RENAISSANCE:30 INDUSTRIAL:30 for war, CLASSICAL:260 for full, ANCIENT:250 for big.
--techs      Everyone starts with all technologies up to this one's column in the tech tree, such as TECH_CHEMISTRY.
--islands    Everyone starts on an island of their own instead of one continent.
--set        Value for EXPERIMENT_VALUE(NAME, normal) in the code.
--workers    Games at the same time (default: number of processors minus 3).
--python2    Python 2.7 or PyPy 2.7 for the big maps (default: the one that is installed).
"""
import argparse
import collections
import concurrent.futures
import json
import os
import pathlib
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

TESTS = pathlib.Path(__file__).resolve().parent
ERAS = {"war": ["RENAISSANCE:30", "INDUSTRIAL:30"], "full": ["CLASSICAL:260"], "big": ["ANCIENT:250"]}
MAPS = {"war": 30, "full": 100, "big": 20}
OLD, NEW = 0, 1


def play(program, options, experiments, era, turns, seed, side):
    """Returns the statistics of one game, or None if it crashed or took too long."""
    big = options.kind == "big"
    env = {**os.environ, **dict(setting.split("=", 1) for setting in options.set), "BIG_ARENA" if big else "ARENA": str(side),
           "EXPERIMENTS": "" if experiments == "none" else experiments, "PLAY": f"ERA_{era} {turns} {seed}"}
    for name, value in (("WAR", "1" if options.kind == "war" else None), ("TECHS", options.techs), ("ISLANDS", "1" if options.islands else None),
                        ("MAP_FILE", str(program.parent / f"{seed}.txt") if big else None)):
        env.pop(name, None)
        if value:
            env[name] = value
    command = [program, TESTS / "fixtures/xml", TESTS.parent / "Civ4 Reimagined/Assets/xml", "big_arena_game" if big else "test_arena.arena_game"]
    try:
        result = subprocess.run(command, env=env, capture_output=True, timeout=7200 if big else 900)
    except subprocess.TimeoutExpired:
        return None
    lines = [line for line in result.stdout.decode("utf-8", "replace").splitlines() if line.startswith(("ARENA {", "BIG {"))]
    return json.loads(lines[-1].split(" ", 1)[1]) if lines else None


def make_maps(options, folder, program, numbers):
    """Saves the maps for the big games in the folder."""
    python2 = options.python2 or next(filter(None, map(shutil.which, ("pypy2.7", "pypy2", "python2.7", "python2"))), None)
    if not python2:
        sys.exit("The big maps need Python 2.7 or PyPy 2.7. Choose it with --python2.")

    def make(number):
        subprocess.run([python2, TESTS / "mapscripts/make_map.py", str(number), folder / f"{number}.txt"], env={**os.environ, "TESTS": str(program)}, check=True)
    with concurrent.futures.ThreadPoolExecutor(options.workers) as pool:
        list(pool.map(make, numbers))


def average(values):
    """Average and standard error"""
    return statistics.fmean(values), statistics.stdev(values) / len(values) ** .5 if len(values) > 1 else float("inf")


def lead(maps, key):
    return average([sum(game[key][NEW] - game[key][OLD] for game in games) / 2 for games in maps])


def complete_maps(games):
    """Only maps that were played from both sides are fair."""
    maps = collections.defaultdict(list)
    for (era, _, seed, _), game in games.items():
        if game:
            maps[era, seed].append(game)
    return {key: both for key, both in maps.items() if len(both) == 2}


def report_big(name, games, seconds):
    maps = complete_maps(games)
    failed = [key for key, game in games.items() if game is None]
    print(f"### {name}: {2 * len(maps)} big games in {seconds:.0f} s")
    if failed:
        print(f"PROBLEM: {len(failed)} games crashed or took longer than 2 hours, for example {failed[0]}")
    if not maps:
        return
    print(f"{'':12}{'old AI':>10}{'lead':>10}{'+-':>8}{'in %':>8}")
    for key in ("alive", "cities", "population", "land", "commerce", "techs", "score"):
        old = statistics.fmean(game[key][OLD] for both in maps.values() for game in both)
        value, error = lead(maps.values(), key)
        print(f"{key:12}{old:10.0f}{value:+10.1f}{error:8.1f}{100 * value / max(1, old):+8.1f}" + ("" if abs(value) < 2 * error or not value else "  probably not chance"))


def report(name, games, seconds):
    if name.startswith("big"):
        return report_big(name, games, seconds)
    maps = complete_maps(games)
    failed = [key for key, game in games.items() if game is None]
    print(f"### {name}: {2 * len(maps)} games in {seconds:.0f} s")
    if failed:
        print(f"PROBLEM: {len(failed)} games crashed or took longer than 15 minutes, for example {failed[0]}")
    if not maps:
        return
    played = [game for both in maps.values() for game in both]

    def each(value):
        return statistics.fmean(map(value, played))

    shrunk = sum(any(after < .9 * start for start, after in zip(game["start"], game["after"])) for game in played)
    if shrunk:
        print(f"PROBLEM: in {shrunk} games someone lost more than 10% of the army in the first turn, so the setup isn't realistic")
    print(f"Per game: {each(lambda g: g['battles']):.0f} battles, {each(lambda g: g['disbanded']):.1f} units disbanded for lack of money")
    if each(lambda g: sum(g["conquests"])) < 2:
        print("PROBLEM: fewer than 2 conquests per game, so this says little about wars")
    print(f"{'':24}{'new AI':>10}{'old AI':>10}")
    for title, key in (("cities", "cities"), ("conquests", "conquests"), ("army (production cost)", "army")):
        print(f"{title:24}" + "".join(f"{each(lambda g: g[key][side]):10.{0 if key == 'army' else 2}f}" for side in (NEW, OLD)))
    sieges = {side: [sum(game["sieges"][side][i] for game in played) for i in range(4)] for side in (NEW, OLD)}
    print(f"{'sieges':24}" + "".join(f"{sieges[side][0] / len(played):10.2f}" for side in (NEW, OLD)))
    for i, title in ((1, "- took the city"), (2, "- never strong enough"), (3, "- with siege units")):
        print(f"{title:24}" + "".join(f"{100 * sieges[side][i] / max(1, sieges[side][0]):9.0f}%" for side in (NEW, OLD)))
    wins = [sum(game["cities"][NEW] - game["cities"][OLD] for game in both) for both in maps.values()]
    value, error = lead(maps.values(), "cities")
    print(f"CITY LEAD {value:+.2f} +- {error:.2f} ({sum(w > 0 for w in wins)} maps won, {sum(w < 0 for w in wins)} lost, {wins.count(0)} tied)")
    print("Population lead {:+.1f} +- {:.1f}".format(*lead(maps.values(), "population")))
    eras = sorted({era for era, _ in maps})
    if len(eras) > 1:
        print("By era: " + "; ".join("{} {:+.2f} +- {:.2f}".format(era, *lead([both for key, both in maps.items() if key[0] == era], "cities")) for era in eras))
    if all(game["cities"][NEW] == game["cities"][OLD] for game in played) or not any(wins):
        print("Both sides are exactly equal. That's right for \"none\". Otherwise the experiment never did anything.")
    elif abs(value) < 2 * error:
        print(f"Within chance. These games only show leads of about {2 * error:.1f} cities or more.")
    else:
        print("Probably not chance, but confirm it on other maps (--first-map) before you trust it.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter, usage=argparse.SUPPRESS)
    parser.add_argument("kind", choices=ERAS)
    parser.add_argument("experiments", nargs="+")
    parser.add_argument("--maps", type=int)
    parser.add_argument("--first-map", type=int, default=1)
    parser.add_argument("--era", nargs="+")
    parser.add_argument("--techs")
    parser.add_argument("--islands", action="store_true")
    parser.add_argument("--set", nargs="+", default=[])
    parser.add_argument("--python2")
    parser.add_argument("--workers", type=int, default=max(1, (os.cpu_count() or 4) - 3))
    options = parser.parse_args()
    maps = options.maps or MAPS[options.kind]
    eras = [era.split(":") for era in options.era or ERAS[options.kind]]

    build = subprocess.run([sys.executable, TESTS / "run_tests.py", "--fast", "arena_game"], capture_output=True, text=True)
    if build.returncode != 0:
        return build.stdout + build.stderr
    with tempfile.TemporaryDirectory() as folder:
        # A copy, so that the code can be changed and built again while the games run
        program = pathlib.Path(shutil.copy2(TESTS / "build/fast/tests", folder))
        if options.kind == "big":
            make_maps(options, pathlib.Path(folder), program, range(options.first_map, options.first_map + maps))
        for experiments in options.experiments:
            name = f"{options.kind} {experiments}" + "".join(f" {setting}" for setting in options.set)
            jobs = [(era, int(turns), seed, side) for seed in range(options.first_map, options.first_map + maps) for era, turns in eras for side in (0, 1)]
            games, start, shown = {}, time.time(), 0
            with concurrent.futures.ThreadPoolExecutor(options.workers) as pool:
                futures = {pool.submit(play, program, options, experiments, *job): job for job in jobs}
                for future in concurrent.futures.as_completed(futures):
                    games[futures[future]] = future.result()
                    if 5 * len(games) // len(jobs) > shown and len(games) < len(jobs):
                        shown = 5 * len(games) // len(jobs)
                        both = complete_maps(games)
                        text = "{:+.2f} +- {:.2f}".format(*lead(both.values(), "cities")) if both else "unknown"
                        print(f"... {name}: {len(games)}/{len(jobs)} games after {time.time() - start:.0f} s, city lead so far {text}", flush=True)
            report(name, games, time.time() - start)
            sys.stdout.flush()


if __name__ == "__main__":
    sys.exit(main())

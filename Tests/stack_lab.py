#!/usr/bin/env python3
"""Simulates battles to find out how much siege an army needs. Shares are percentages of the army's production cost.

Usage: python3 Tests/stack_lab.py city|field|volley|army [era ...] [--games N] [SETTING=value ...]

city    Armies of the same cost attack a city. Prints how often they take it, and how much of the army they lose.
field   Armies of the same cost fight each other. Prints what they destroy minus what they lose, as % of the army, against
        an army without siege and against the best answer.
volley  What siege does to 12 enemies in the field before anyone else attacks.
army    Which units the AI builds for an invasion.

Siege here means units with a combat limit, so also crossbowmen and archers. In "elephants" it means war elephants.
Every army uses the plan that works best for it, for example whether to bombard first.

Settings: BUDGET (cost of the army, in units of the main kind), DEFENDERS, CULTURE (city defense from culture: 0, 5, 10, 15 or 20),
WALLS=1 (also a castle from the medieval era on), PROMOTIONS (for each unit), REINFORCE (the city gets a unit every so many turns),
SORTIE (odds at which defenders attack, 101 for never), MOUNTED (% of mounted units or tanks in both armies), HILLS=1, SEED,
ARMY and ARCHERS (for army: how many units to build, and how many archers are in the cities).
"""
import collections
import concurrent.futures
import os
import subprocess
import sys

sys.dont_write_bytecode = True
from run_tests import MOD, TESTS

ERAS = ["ancient", "classical", "elephants", "medieval", "early_cannons", "renaissance", "industrial", "world_war", "tanks", "modern"]
# Attackers that take a city from 5 defenders about 2 times out of 3 without siege, and the usual city defense from culture
CITY = {"ancient": (7.5, 0), "classical": (4.5, 5), "elephants": (4.5, 5), "medieval": (7, 10), "early_cannons": (7, 10), "renaissance": (8, 10),
        "industrial": (8.5, 15), "world_war": (8.5, 15), "tanks": (6, 15), "modern": (6.3, 20)}


def run(mode, era, settings):
    env = {**os.environ, **{k: str(v) for k, v in settings.items()}, "STACK_LAB": mode, "STACK_ERA": era}
    program = [TESTS / "build/fast/tests", TESTS / "fixtures/xml", MOD / "Assets/xml", "stack_lab.stack_lab"]
    lines = subprocess.run(program, env=env, capture_output=True, text=True, errors="replace").stdout.splitlines()
    return [line.split(",") for line in lines if line.startswith(mode + ",")]


def show_city(era, settings):
    budget, culture = CITY[era]
    budget *= int(settings.get("DEFENDERS", 5)) / 5
    lines = []
    for name, factor in ("even fight", 1), ("clear advantage", 1.5):
        rows = run("city", era, {"BUDGET": budget * factor, "CULTURE": culture, **settings})
        # The best plan for each share: most cities taken, then fewest losses
        best = {}
        for _, _, share, bombard, _, won, lost, turns in rows:
            plan = (round(float(won), 2), -float(lost), float(won), float(lost))
            best[int(share)] = max(best.get(int(share), plan), plan)
        lines.append(f"{era:14}{name:16}" + "".join(f"{100 * b[2]:5.0f}/{100 * b[3]:2.0f}" for b in best.values()))
    return lines


def show_field(era, settings):
    score = collections.defaultdict(dict)
    for _, _, share1, odds1, share2, odds2, result, _ in run("field", era, settings):
        score[int(share1), odds1][int(share2), odds2] = float(result)
        score[int(share2), odds2][int(share1), odds1] = -float(result)
    for plan in score:
        score[plan][plan] = 0 # Two equal armies
    lines = []
    for name, enemies in ("without siege", [p for p in score if p[0] == 0]), ("best answer", list(score)):
        values = collections.defaultdict(lambda: -9)
        for plan in score:
            values[plan[0]] = max(values[plan[0]], min(score[plan][enemy] for enemy in enemies))
        lines.append(f"{era:14}{name:16}" + "".join(f"{100 * values[share]:8.0f}" for share in sorted(values)))
    return lines


def show_volley(era, settings):
    return [f"{era:14}{siege:>3} siege units: {damage}% damage on average, odds of the next attacker {before}% -> {after}%"
            for _, _, siege, damage, before, after in run("volley", era, settings)]


def show_army(era, settings):
    return [f"{era:14}{100 * float(cost):3.0f}% siege ({100 * float(units):.0f}% of the units): {names}"
            for _, _, cost, units, names in run("army", era, settings)]


def main():
    shows = {"city": show_city, "field": show_field, "volley": show_volley, "army": show_army}
    args = sys.argv[1:]
    settings = dict(arg.split("=", 1) for arg in args if "=" in arg)
    if "--games" in args:
        position = args.index("--games")
        settings["GAMES"] = args[position + 1]
        del args[position:position + 2]
    names = [arg for arg in args if "=" not in arg]
    if not names or names[0] not in shows or not set(names[1:]) <= set(ERAS):
        return __doc__
    build = subprocess.run([sys.executable, TESTS / "run_tests.py", "--fast", "stack_lab"], capture_output=True, text=True)
    if build.returncode != 0:
        return build.stdout + build.stderr
    if names[0] == "city":
        print("Cities taken in % / losses in % of the army\n" + " " * 30 + "".join(f"{share:7}%" for share in (0, 5, 10, 15, 20, 25, 30, 40, 50, 60)))
    if names[0] == "field":
        print("Destroyed minus lost, in % of the army\n" + " " * 30 + "".join(f"{share:7}%" for share in (0, 10, 20, 30, 40, 50, 60, 75)))
    with concurrent.futures.ThreadPoolExecutor(max(1, (os.cpu_count() or 2) - 1)) as pool:
        for lines in pool.map(lambda era: shows[names[0]](era, settings), names[1:] or ERAS):
            print("\n".join(lines), flush=True)


if __name__ == "__main__":
    sys.exit(main())

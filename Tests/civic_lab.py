#!/usr/bin/env python3
"""Plays whole games and shows which civics the AI uses in each era and which crises it gets.

Usage: python3 Tests/civic_lab.py [--games N] [--first N] [--turns N] [--players N] [--era ERA] [--workers N] [--experiments 1,2] [--xml FOLDER] [--maps FOLDER] [--save FOLDER]
Build the tests first: python3 Tests/run_tests.py --fast no_such_test
"""
import argparse, collections, os, pathlib, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor, as_completed

ROOT = pathlib.Path(__file__).resolve().parent.parent
XML = ROOT / "Civ4 Reimagined/Assets/xml"
ERAS = ["Ancient", "Classic", "Mediev", "Renais", "Indust", "Modern", "Future"]


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name, value in dict(games=24, first=1, turns=400, players=4, workers=6).items():
        a.add_argument("--" + name, type=int, default=value)
    a.add_argument("--era", default="ERA_ANCIENT")
    a.add_argument("--experiments", default="", help="numbers of the changes to turn on for everyone, such as 1,2 (see arena.py)")
    a.add_argument("--maps", help="folder with 1.txt, 2.txt ... from mapscripts/make_map.py: 32 civs on real Totestra maps of the largest size, "
                   "at Emperor difficulty and Online speed (250 turns are a whole game), without technology trading")
    a.add_argument("--xml", default=str(XML), help="another copy of Assets/xml, to try different effects")
    a.add_argument("--save", help="folder for the numbers of every single game, to compare two versions map by map")
    o = a.parse_args()
    if o.save:
        pathlib.Path(o.save).mkdir(parents=True, exist_ok=True)
    if o.maps:
        o.players = 32
    total, checks, rules, failed = collections.Counter(), collections.Counter(), set(), 0
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(o.workers) as pool:
        # A copy, so that somebody can change and build the code meanwhile
        program = shutil.copy(ROOT / "Tests/build/fast/tests", folder)
        data = shutil.copytree(o.xml, folder + "/xml")

        def play(seed):
            environment = dict(os.environ, CIVIC_LAB=f"{o.era} {seed} {o.turns} {o.players}", PART="1 of 1", EXPERIMENTS=o.experiments)
            if o.maps:
                environment["MAP_FILE"] = str(pathlib.Path(o.maps).resolve() / f"{seed}.txt")
            result = subprocess.run([program, ROOT / "Tests/fixtures/xml", data, "civic_lab"], capture_output=True, text=True, errors="replace", env=environment, cwd=ROOT)
            if o.save:
                (pathlib.Path(o.save) / f"{seed}.txt").write_text("".join(re.findall(r"^LAB .*\n", result.stdout, re.M)))
            return result

        games = [pool.submit(play, seed) for seed in range(o.first, o.first + o.games)]
        for number, game in enumerate(as_completed(games), 1):
            result = game.result()
            lines = re.findall(r"^LAB (.*) (-?\d+)$", result.stdout, re.M)
            if not lines:
                failed += 1
                print("PROBLEM: a game gave no result:", (result.stdout + result.stderr)[-500:])
            checks.update(re.findall(r"^\s*(\S+\.(?:cpp|h):\d+: a check of the DLL failed: .{0,110})", result.stdout + result.stderr, re.M))
            rules.update(re.findall(r"^WORLDSIZE_.*$", result.stdout, re.M))
            for name, value in lines:
                total[name] += int(value)
            if number % max(1, o.games // 4) == 0:
                print(f"{number} of {o.games} games", file=sys.stderr, flush=True)

    turns = [total[f"turns {e}"] for e in range(7)]
    used = [e for e in range(7) if turns[e]]
    print(f"{o.games - failed} games, {o.players} civs, up to {o.turns} turns from {o.era}")
    print("; ".join(sorted(rules)), "\n")
    print("Share of the turns with each civic, in percent of the turns in which it was possible")
    print(f"{'':22}" + "".join(f"{ERAS[e]:>9}" for e in used))
    order = re.findall(r"<Type>CIVIC_(\w+)</Type>", (XML / "GameInfo/CIV4CivicInfos.xml").read_text(encoding="latin1"))
    for number, civic in enumerate(order):
        if number % 6 == 0:
            print()
        cells = []
        for e in used:
            possible = total[f"possible CIVIC_{civic} {e}"]
            cells.append(f"{100 * total[f'civic CIVIC_{civic} {e}'] / possible:8.0f}%" if possible else f"{'-':>9}")
        print(f"{civic:22}" + "".join(cells))
    print("\nThe AI's rating: how often it is the best of its column / how far behind the best on average, in percent of the commerce")
    for number, civic in enumerate(order):
        if number % 6 == 0:
            print()
        cells = []
        for e in used:
            n = total[f"rated CIVIC_{civic} {e}"]
            cells.append(f"{100 * total[f'best CIVIC_{civic} {e}'] / n:4.0f}/{total[f'behind CIVIC_{civic} {e}'] / n:4.0f}" if n else f"{'-':>9}")
        print(f"{civic:22}" + "".join(cells))
    print()
    for i, ideology in enumerate(["Authoritarianism", "Liberalism", "Communism"]):
        print(f"{ideology:22}" + "".join(f"{100 * total[f'ideology {i} {e}'] / turns[e]:8.0f}%" for e in used))
    for i, ideology in enumerate(["Liberalism", "Communism"], 1):
        print(f"{'may become ' + ideology.lower():22}" + "".join(f"{100 * total[f'knows {i} {e}'] / turns[e]:8.0f}%" for e in used))
    print("\nIdeology five turns after a political crisis: authoritarian, liberal, communist")
    for known, text in [("100", "nothing else known"), ("110", "Liberalism known"), ("101", "Utopia known"), ("111", "both known")]:
        print(f"{text:22}" + "".join(f"{total[f'reform {known} {i}']:9}" for i in range(3)))
    print("\nEconomy for each civ")
    for name, text in [("cities", "cities"), ("production", "production"), ("commerce", "commerce")]:
        print(f"{text:22}" + "".join(f"{total[f'{name} {e}'] / turns[e]:9.1f}" for e in used))
    for name, text in [("broke", "turns without gold"), ("at_war", "turns at war")]:
        print(f"{text:22}" + "".join(f"{100 * total[f'{name} {e}'] / turns[e]:8.0f}%" for e in used))
    print(f"at the end: {total['end_alive'] / max(1, o.games - failed):.1f} civs alive with {total['end_techs'] / max(1, total['end_alive']):.0f} technologies each, "
          f"{total['end_cities'] / max(1, o.games - failed):.0f} cities and {total['end_commerce'] / max(1, o.games - failed):.0f} commerce in the world")
    for civic, text in [("collective", "Collectivism"), ("party", "One-Party State without Collectivism")]:
        if n := total[f"{civic} cities"]:
            print(f"{text}: {total[f'{civic} food'] / n:.2f} imported food and {total[f'{civic} angry'] / n:.2f} angry citizens for each city")
    if total["planning turns 0"]:
        print("\nCentral Planning: turns since its start, technologies ahead of the average civ, production for each city")
        for step in range(30):
            if n := total[f"planning turns {step}"]:
                print(f"{10 * step:4}-{10 * step + 9:<4}{n:6} turns{total[f'planning techs {step}'] / n / 100:+8.1f}{total[f'planning production {step}'] / n / 100:8.1f}")
    print("\nCrises for each civ in 100 turns")
    for kind in ["political", "economic", "health"]:
        print(f"{kind:22}" + "".join(f"{100 * total[f'crisis {kind} {e}'] / turns[e]:9.2f}" for e in used))
    print(f"{'turns in a crisis':22}" + "".join(f"{100 * total[f'in_crisis {e}'] / turns[e]:8.0f}%" for e in used))
    print("\nCrises that ended: cities and population before and after")
    for kind in ["political", "economic", "health"]:
        n = total[f"ended {kind}"]
        dead = sum(total[f"died_in_crisis {kind} {e}"] for e in range(7))
        if n or dead:
            print(f"{kind:22}{n:5} ended, {dead} more civs died in one" + (f"; cities {total[f'cities_before {kind}'] / n:.1f} -> {total[f'cities_after {kind}'] / n:.1f}, "
                  f"population {total[f'population_before {kind}'] / n:.0f} -> {total[f'population_after {kind}'] / n:.0f}" if n else ""))
    print("civs that died without a crisis:", sum(total[f"died_otherwise {e}"] for e in range(7)))
    print("\nChecks of the DLL that failed, each counted once per game:" if checks else "\nNo check of the DLL failed.")
    for check, n in checks.most_common():
        print(f"{n:5}  {check}")


if __name__ == "__main__":
    main()

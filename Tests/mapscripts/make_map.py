"""Makes a map of Totestra size with the game's own Totestra script and saves it for simulated games (see arena.py big).

Usage: python2.7 Tests/mapscripts/make_map.py SEED FILE [PLAYERS]

Needs Python 2, as the game does. PyPy 2.7 works, too, and is faster. Also needs the program that run_tests.py --fast builds,
because the DLL places the resources before the script chooses the starting positions. TESTS=path in the environment uses another one.
"""
import os
import subprocess
import sys

sys.dont_write_bytecode = True
FOLDER = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, FOLDER)

import fake_civ4

PROGRAM = os.environ.get("TESTS", os.path.join(FOLDER, "..", "build", "fast", "tests"))


def save(path, world, players, starts):
    lines = ["%d %d %d %d %d" % (world.width, world.height, bool(world.wrap_x), bool(world.wrap_y), players)]
    for p in world.plots:
        lines.append("%d %s %s %d %s %d %d %d %d" % (
            p.type, fake_civ4.TERRAINS[p.terrain], fake_civ4.FEATURES[p.feature] if p.feature >= 0 else "-", max(0, p.variety),
            world.getBonusInfo(p.bonus).getType() if p.bonus >= 0 else "-",
            p.north_of_river, p.we_direction, p.west_of_river, p.ns_direction))
    for player in starts:
        lines.append("%d %d" % (player.start.x, player.start.y))
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def place_resources(seed, path, world, players):
    land, resources = path + ".land", path + ".resources"
    try:
        save(land, world, players, [])
        subprocess.check_output([PROGRAM, os.path.join(FOLDER, "..", "fixtures", "xml"), os.path.join(fake_civ4.MOD, "Assets", "xml"), "place_totestra_resources"],
                                env=dict(os.environ, PLACE_RESOURCES=str(seed), MAP_FILE=land, RESULT_FILE=resources))
        with open(resources) as f:
            names = f.read().split()
    finally:
        for name in (land, resources):
            if os.path.exists(name):
                os.remove(name)
    numbers = dict([(bonus.getType(), i) for i, bonus in enumerate(fake_civ4.BONUSES)], **{"-": -1})
    if len(names) != len(world.plots):
        raise Exception("%d plots instead of %d" % (len(names), len(world.plots)))
    for plot, name in zip(world.plots, names):
        plot.bonus = numbers[name]


def main(seed, path, players="18"):
    seed, players = int(seed), int(players)
    game = fake_civ4.Totestra(seed=seed, size=fake_civ4.WorldSizeTypes.WORLDSIZE_TOTESTRA, players=players)
    game.make_land()
    game.add_elements()
    place_resources(seed, path, game.world, players)
    game.place_players()
    save(path, game.world, players, game.world.players[:players])


if __name__ == "__main__":
    main(*sys.argv[1:])

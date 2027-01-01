"""Makes a map of Totestra size with the game's own Totestra script and saves it for simulated games (see civic_lab.py --maps).

Usage: python2.7 Tests/mapscripts/make_map.py SEED FILE [PLAYERS]

Needs Python 2, as the game does. PyPy 2.7 works, too, and is faster.
"""
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fake_civ4


def main(seed, path, players=32):
    game = fake_civ4.Totestra(seed=int(seed), size=fake_civ4.WorldSizeTypes.WORLDSIZE_TOTESTRA, players=int(players)).make_map()
    world = game.world
    lines = ["%d %d %d %d %d" % (world.width, world.height, bool(world.wrap_x), bool(world.wrap_y), int(players))]
    for p in world.plots:
        lines.append("%d %s %s %d %s %d %d %d %d" % (
            p.type, fake_civ4.TERRAINS[p.terrain], fake_civ4.FEATURES[p.feature] if p.feature >= 0 else "-", max(0, p.variety),
            world.getBonusInfo(p.bonus).getType() if p.bonus >= 0 else "-",
            p.north_of_river, p.we_direction, p.west_of_river, p.ns_direction))
    for player in world.players[:int(players)]:
        lines.append("%d %d" % (player.start.x, player.start.y))
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main(*sys.argv[1:])

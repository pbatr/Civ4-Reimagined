"""Makes maps with Totestra.py outside of the game and checks them.

Usage: python2.7 Tests/mapscripts/test_totestra.py [-v] [Class.test_name]

Needs Python 2, as the game does. TOTESTRA=path in the environment tests another copy of the script.
"""
import math
import os
import random
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fake_civ4
from fake_civ4 import PlotTypes, Totestra, WorldSizeTypes

CYLINDER, TORUS, FLAT = 0, 1, 2
SMALL = WorldSizeTypes.WORLDSIZE_SMALL
FAST = 0  # The "A little (faster mapgen)" setting
JUNGLE = fake_civ4.FEATURES.index("FEATURE_JUNGLE")
EAST = fake_civ4.CardinalDirectionTypes.CARDINALDIRECTION_EAST


class Info:
    def __init__(self, **content): self.__dict__.update(content)


def small_world(width, height, wrap=CYLINDER, land=True):
    """A script whose big and small maps both have this size, for testing single steps."""
    game = Totestra(Wrap=wrap)
    mc = game.mc
    mc.width = mc.hmWidth = width
    mc.height = mc.hmHeight = height
    game.world.resize(width, height, mc.WrapX, mc.WrapY)
    if land:
        for plot in game.world.plots:
            plot.type, plot.terrain = 2, 0
    game.hm.seaLevel = 0.5
    game.hm.heightMap = game.module.array("d", [0.0] * (width * height))
    return game


def draw_land(game, left, right, bottom, top):
    for y in range(bottom, top + 1):
        for x in range(left, right + 1):
            game.hm.heightMap[y * game.mc.hmWidth + x] = 0.8


class WholeMaps(unittest.TestCase):
    def check(self, game):
        plots = game.world.plots
        land = len([p for p in plots if not p.isWater()])
        self.assertTrue(0.1 < land / float(len(plots)) < 0.8, "%d of %d plots are land" % (land, len(plots)))
        starts = [p for p in plots if p.starting]
        self.assertEqual(len(starts), game.world.countCivPlayersAlive())
        for start in starts:
            self.assertFalse(start.isWater() or start.isPeak())
        for plot in plots:
            self.assertEqual(plot.isWater(), plot.terrain in fake_civ4.WATER)

    def test_every_wrap_option(self):
        for wrap in range(4):
            self.check(Totestra(seed=12345, Wrap=wrap).make_map())

    def test_every_climate(self):
        for climate in range(5):
            self.check(Totestra(seed=12345, size=SMALL, climate=climate, Patience=FAST).make_map())

    def test_same_seed_makes_the_same_map(self):
        first, second = [Totestra(seed=12345, size=SMALL, Patience=FAST).make_map().picture() for i in range(2)]
        self.assertEqual(first, second)
        self.assertNotEqual(first, Totestra(seed=2024, size=SMALL, Patience=FAST).make_map().picture())

    def test_does_not_flood_the_log(self):
        game = Totestra(seed=12345, size=SMALL, Patience=FAST).make_map()
        self.assertTrue(game.output.lines < 5000, "%d lines" % game.output.lines)

    def test_regenerating_keeps_the_amount_of_land(self):
        game = Totestra(seed=12345, Patience=FAST)
        before = game.mc.landPercent
        game.make_land()
        self.assertEqual(game.mc.landPercent, before)


class Crashes(unittest.TestCase):
    def test_fast_maps_find_room_for_all_plates(self):
        for seed in range(1, 25):
            game = Totestra(seed=seed * 7919, Patience=FAST)
            game.run(game.PRand.seed)
            game.run(game.hm.performTectonics)

    def test_plates_can_grow_on_the_biggest_maps(self):
        game = Totestra(seed=1, IslandFactor=3, MapRatio=5)  # Lots of continents, 3:3
        game.run(game.PRand.seed)
        game.run(game.hm.performTectonics)

    def test_rivers_do_not_leave_the_map(self):
        game = small_world(12, 10)
        game.sm.plotMap = game.module.array("i", [game.mc.LAND] * 120)
        game.sm.heightMap = game.module.array("d", [0.6 + 0.001 * y for y in range(10) for x in range(12)])
        game.sm.rainFallMap = game.module.array("d", [0.5] * 120)
        game.sm.plainsThreshold = 0.1
        # The sea in a corner makes the script think that there is water beyond the edges
        game.sm.plotMap[9 * 12] = game.mc.OCEAN
        game.sm.heightMap[9 * 12] = 0.1
        game.run(game.PRand.seed)
        game.run(game.rm.generateRiverMap)
        for x in range(12):
            self.assertNotEqual(game.rm.flowMap[9 * 12 + x], game.rm.N)
            self.assertNotEqual(game.rm.flowMap[x], game.rm.S)

    def test_bonus_resources_for_the_player(self):
        game = small_world(20, 20)
        game.run(game.PRand.seed)
        game.run(game.spf.boostCityPlotValue, 10, 10, 3, False)
        self.assertEqual(len([p for p in game.world.plots if p.bonus != -1]), 3)

    def test_sign_without_water_in_the_north(self):
        game = small_world(20, 20)
        game.run(game.createIce)
        self.assertEqual(len(game.world.signs), 1)

    def test_shrinking_does_not_read_past_the_edge(self):
        game = small_world(448, 4)  # 448 is as wide as a duel map with ratio 7:1 and some more continents
        big = game.module.array("d", [0.5] * (448 * 4))
        self.assertEqual(len(game.ShrinkMap(big, 448, 4, 100, 2)), 200)

    def test_starting_on_small_islands(self):
        game = small_world(40, 30, land=False)
        for left in (4, 14, 24):
            for y in range(12, 18):
                for x in range(left, left + 6):
                    plot = game.world.plot(x, y)
                    plot.type, plot.terrain = 2, 0
        game.run(game.PRand.seed)
        game.mc.AllowNewWorld = False
        game.place_players()
        self.assertEqual(len([p for p in game.world.plots if p.starting]), 2)

    def test_more_players_than_good_places(self):
        game = Totestra(seed=5, players=6)
        game.mc.AllowNewWorld = False
        game.mc.width, game.mc.height = 60, 30
        game.world.resize(60, 30, True, False)
        for y in range(8, 22):
            for x in range(5, 10):
                plot = game.world.plot(x, y)
                plot.type, plot.terrain, plot.north_of_river = 2, 0, True
        game.run(game.PRand.seed)
        game.place_players()
        self.assertEqual(len([p for p in game.world.plots if p.starting]), 6)

    def test_far_too_many_players(self):
        Totestra(seed=11, players=32).make_map()


class Land(unittest.TestCase):
    def test_flat_maps_are_not_rotated(self):
        # Moving the edges of a map that doesn't wrap into the middle leaves a straight cliff there
        game = small_world(30, 10, FLAT)
        draw_land(game, 0, 19, 2, 8)
        before = list(game.hm.heightMap)
        game.hm.rotateMap()
        self.assertEqual(list(game.hm.heightMap), before)

    def test_round_maps_are_split_at_the_sea(self):
        game = small_world(30, 10)
        draw_land(game, 0, 9, 2, 8)
        draw_land(game, 20, 29, 2, 8)
        game.hm.rotateMap()
        self.assertEqual(max(game.hm.heightMap[0::30]), 0.0)

    def test_every_quadrant_gets_a_raised_plate(self):
        game = Totestra(seed=3)
        plates = []

        class Plate(game.module.Plate):
            def __init__(self, number, x, y):
                game.module.OriginalPlate.__init__(self, number, x, y)
                plates.append(self)
        game.module.OriginalPlate, game.module.Plate = game.module.Plate, Plate
        game.run(game.PRand.seed)
        game.run(game.hm.performTectonics)
        real = [plate for plate in plates if plate.ID > 0]
        self.assertEqual(set([p.GetQuadrant() for p in real if p.raiseOnly]), set([p.GetQuadrant() for p in real]))

    def test_value_from_percent(self):
        game = Totestra()
        find = game.FindValueFromPercent
        rand = random.Random(1)
        values = [0.0] * 500 + [rand.random() * 0.9 + 0.05 for i in range(1500)]
        rand.shuffle(values)
        land = float(len([v for v in values if v]))
        for percent in (0.03, 0.25, 0.42, 0.8):
            above = find(values, 50, 40, percent, 0.01, True)
            below = find(values, 50, 40, percent, 0.01, False)
            self.assertAlmostEqual(len([v for v in values if v > above]) / land, percent, delta=0.01)
            self.assertAlmostEqual(len([v for v in values if v and v < below]) / land, percent, delta=0.01)

    def test_reduce_mountains_ignores_what_is_beyond_the_edge(self):
        game = small_world(16, 12)
        mc = game.mc
        mc.smoothPeaks, mc.PeakChanceAtOne, mc.HillChanceAtOne = 1, 0.0, 0.0
        rand = random.Random(1)
        heights = [0.6 + 0.01 * rand.random() for i in range(16 * 12)]
        for x, y in ((3, 0), (10, 3), (4, 4), (12, 7), (6, 9)):
            heights[y * 16 + x] = 0.95
        heights[-1] = 0.49  # The only sea is far away from the mountain at 3,0
        game.sm.heightMap = game.module.array("d", heights)
        game.run(game.PRand.seed)
        game.run(game.sm.createPlotMap)
        self.assertEqual(game.sm.plotMap[3], mc.PEAK)


class Areas(unittest.TestCase):
    """Compares the script's fast way to find connected areas with a simple one."""
    def compare(self, wrap):
        width, height = 11, 8
        game = small_world(width, height, wrap)
        rand = random.Random(7)
        for attempt in range(150):
            water = [rand.random() < 0.55 for i in range(width * height)]
            areas = game.Areamap(width, height, True, True)
            areas.defineAreas(lambda x, y: water[areas.getIndex(x, y)])
            for plot, wet in zip(game.world.plots, water):
                plot.type = wet and 3 or 2
            game.world.areas = None
            game.world.number_areas()
            expected = [plot.area_number for plot in game.world.plots]
            pairs = set(zip(expected, areas.areaMap))
            self.assertEqual(len(pairs), len(set(expected)))
            self.assertEqual(len(pairs), len(set(areas.areaMap)))
            self.assertEqual(sorted([a.size for a in areas.areaList]), sorted([a.size for a in game.world.areas]))

    def test_cylinder(self):
        self.compare(CYLINDER)

    def test_torus(self):
        self.compare(TORUS)

    def test_flat(self):
        self.compare(FLAT)


class Meteors(unittest.TestCase):
    def strike(self, wrap, pieces, width=120, height=60):
        game = small_world(width, height, wrap)
        for piece in pieces:
            draw_land(game, *piece)
        game.mc.minimumMeteorSize = 6
        game.pb.areaMap = game.Areamap(width, height, True, True)
        game.pb.createDistanceMap()
        game.pb.areaMap.defineAreas(game.isHmWaterMatch)
        return game.pb.getMeteorStrike()

    def test_hit_the_isthmus(self):
        # Two continents of the same size, connected in the middle
        x, y = self.strike(CYLINDER, [(10, 45, 5, 50), (75, 110, 5, 50), (46, 74, 24, 31)])
        self.assertTrue(43 <= x <= 77, "%d,%d" % (x, y))

    def test_most_central_place(self):
        # Meteors hit where most of the shortest ways between two places of the continent pass through
        game = small_world(20, 20)
        width, height = 5, 4
        places = [game.CentralityScore(x, y) for y in range(height) for x in range(width)]
        for a in places:
            a.neighborList = [i for i, b in enumerate(places) if abs(a.x - b.x) + abs(a.y - b.y) == 1]
        game.pb.createContinentList = lambda number: places

        def ways(a, b):
            """The number of shortest ways between two places in a full grid."""
            dx, dy = abs(a.x - b.x), abs(a.y - b.y)
            return math.factorial(dx + dy) / math.factorial(dx) / math.factorial(dy)

        def distance(a, b):
            return abs(a.x - b.x) + abs(a.y - b.y)
        for place in game.pb.createCentralityList(1):
            expected = sum([ways(a, place) * ways(place, b) / float(ways(a, b)) for a in places for b in places
                            if place not in (a, b) and a != b and distance(a, place) + distance(place, b) == distance(a, b)])
            self.assertAlmostEqual(place.centrality, expected)

    def test_land_is_not_connected_around_the_poles(self):
        game = small_world(40, 32)
        draw_land(game, 5, 20, 0, 31)
        game.pb.areaMap = game.Areamap(40, 32, True, True)
        game.pb.createDistanceMap()
        game.mc.minimumMeteorSize = 6
        game.pb.areaMap.defineAreas(game.isHmWaterMatch)
        places = game.pb.createContinentList(game.pb.areaMap.areaMap[10])
        for place in places:
            for other in [places[i] for i in place.neighborList]:
                self.assertTrue(abs(place.y - other.y) <= 5, "%d is next to %d" % (place.y, other.y))

    def test_distance_to_land(self):
        game = small_world(40, 30)
        draw_land(game, 5, 8, 10, 12)
        game.pb.createDistanceMap()
        for y in range(30):
            for x in range(39 + (y < 29)):  # The last one is checked below
                dx = min([min(abs(x - xx), 40 - abs(x - xx)) for xx in range(5, 9)])
                self.assertEqual(game.pb.distanceMap[y * 40 + x], max(dx, 10 - y, y - 12, 0))

    def test_distance_to_land_in_the_last_corner(self):
        game = small_world(40, 30)
        draw_land(game, 5, 8, 0, 2)
        game.pb.createDistanceMap()
        self.assertEqual(game.pb.distanceMap[-1], 27)


class Water(unittest.TestCase):
    def test_new_lakes_are_known_as_water(self):
        # makeHarbor looks for lakes next to the sea this way, so it never finds those that rivers made
        game = small_world(20, 20)
        game.sm.plotMap = game.module.array("i", [game.mc.LAND] * 400)
        game.sm.heightMap = game.module.array("d", [0.8] * 400)
        game.run(game.makeChannel, 10, 10)
        self.assertTrue(game.world.plot(10, 10).isWater())
        self.assertTrue(game.isSmallWaterMatch(10, 10))

    def test_flattened_peaks_are_noted_at_the_right_place(self):
        game = small_world(20, 20)
        game.sm.plotMap = game.module.array("i", [game.mc.LAND] * 400)
        game.rm.O, game.rm.N, game.rm.S, game.rm.E, game.rm.W, game.rm.NE, game.rm.SE, game.rm.SW = 5, 1, 2, 3, 4, 5, 7, 8
        game.rm.riverMap = game.module.array("i", [game.rm.O] * 400)
        for y in (9, 10):
            game.world.plot(10, y).type = PlotTypes.PLOT_PEAK
            game.sm.plotMap[y * 20 + 10] = game.mc.PEAK
        game.world.plot(10, 10).setNOfRiver(True, EAST)
        game.run(game.addRivers)
        self.assertEqual(game.world.plot(10, 10).type, PlotTypes.PLOT_HILLS)
        self.assertEqual(game.sm.plotMap[10 * 20 + 10], game.mc.HILLS)
        self.assertEqual(game.sm.plotMap[9 * 20 + 10], game.mc.PEAK)


class StartingPlots(unittest.TestCase):
    def area(self):
        game = small_world(40, 24)
        rand = random.Random(2)
        for plot in game.world.plots:
            plot.terrain = rand.choice([0, 1])
            plot.north_of_river = rand.random() < 0.1
        return game.run(game.StartingArea, 0)

    def test_places_are_not_close_to_each_other(self):
        places = self.area().plotList
        self.assertTrue(len(places) > 5)
        for i, a in enumerate(places):
            for b in places[:i]:
                dx = min(abs(a.x - b.x), 40 - abs(a.x - b.x))
                self.assertTrue(max(dx, abs(a.y - b.y)) > 3, "%d,%d and %d,%d" % (a.x, a.y, b.x, b.y))

    def test_crowded_players_can_all_found_a_city(self):
        # The game doesn't allow cities within 2 plots of each other on the same land
        game = Totestra(seed=1, players=18).make_map()
        starts = [p for p in game.world.plots if p.starting]
        self.assertEqual(len(starts), 18)
        for i, a in enumerate(starts):
            for b in starts[:i]:
                dx = min(abs(a.x - b.x), game.world.width - abs(a.x - b.x))
                if a.getArea() == b.getArea():
                    self.assertTrue(max(dx, abs(a.y - b.y)) > 2, "%d,%d and %d,%d" % (a.x, a.y, b.x, b.y))

    def test_distance_to_all_other_places(self):
        # The first player starts at the place that is the farthest from the others
        area = self.area()
        count = len(area.plotList)
        for i, place in enumerate(area.plotList):
            self.assertEqual(place.avgDistance, sum(area.distanceTable[i * count:(i + 1) * count]))

    def test_only_too_much_jungle_is_removed(self):
        game = small_world(20, 20)
        plots = [fake_civ4.plot_city(10, 10, i) for i in range(1, 9)]
        for i, plot in enumerate(plots):
            plot.feature = JUNGLE
            plot.type = i < 4 and PlotTypes.PLOT_HILLS or PlotTypes.PLOT_LAND
        game.run(game.PRand.seed)
        game.run(game.spf.ensureMinimumHills, 10, 10)
        flat_jungle = [p for p in plots[4:] if p.feature == JUNGLE]
        self.assertEqual(len(flat_jungle), 4)  # Clearing the hills is enough to get below the limit of 6


class NeededResources(unittest.TestCase):
    """BonusBalancer of the mod, which Totestra uses to give everybody iron, copper and oil."""

    def balance(self, seed, others):
        game = small_world(40, 40)
        for plot in game.world.plots:
            plot.canHaveBonus = lambda bonus, ignore_latitude, plot=plot: plot.isHills()
        start, hill = game.world.plot(20, 20), game.world.plot(25, 20)
        for plot in [hill] + [game.world.plot(x, y) for x, y in others]:
            plot.type = PlotTypes.PLOT_HILLS
        source = open(os.path.join(fake_civ4.MOD, "Assets", "Python", "CvMapGeneratorUtil.py"), "rb").read().replace("\r\n", "\n")
        start_of_class = source.index("class BonusBalancer:")
        names = {"random": random, "gc": Info(getGame=lambda: Info(getSorenRandNum=lambda n, text: seed))}
        names.update(DirectionTypes=fake_civ4.DirectionTypes, BonusTypes=Info(NO_BONUS=-1))
        names.update(plotXY=lambda x, y, dx, dy: game.world.plot(x + dx, y + dy))
        names.update(plotDirection=lambda x, y, i: game.world.plot(x + fake_civ4.DIRECTIONS[i][0], y + fake_civ4.DIRECTIONS[i][1]))
        player = Info(isAlive=lambda: True, getStartingPlot=lambda: start)
        iron = Info(getType=lambda: "BONUS_IRON", isOneArea=lambda: False, getUniqueRange=lambda: 0)
        names["CyGlobalContext"] = lambda: Info(getMAX_CIV_PLAYERS=lambda: 1, getPlayer=lambda i: player, getNumBonusInfos=lambda: 1, getBonusInfo=lambda i: iron)
        names["CyMap"] = lambda: game.world
        for x, y in others:
            game.world.plot(x, y).bonus = 0
        exec(source[start_of_class:], names)
        game.run(names["BonusBalancer"]().normalizeAddExtras)
        return hill.bonus, [game.world.plot(x, y).bonus for x, y in others]

    def test_new_iron_is_not_removed_again(self):
        for seed in range(20):
            self.assertEqual(self.balance(seed, []), (0, []))

    def test_iron_from_farther_away_is_moved(self):
        for seed in range(20):
            self.assertEqual(self.balance(seed, [(27, 27)]), (0, [-1]))


if __name__ == "__main__":
    unittest.main()

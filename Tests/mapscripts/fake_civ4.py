"""Stands in for the parts of Civ4's Python interface that Totestra.py uses, so that it can make maps without the game.

The rules for bonuses are read from the mod's own XML file. Yields and improvements are simplified.
"""
import os
import re
import sys
import types

MOD = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Civ4 Reimagined")
SCRIPT = os.environ.get("TOTESTRA", os.path.join(MOD, "PublicMaps", "Totestra.py"))
BONUS_XML = os.path.join(MOD, "Assets", "xml", "Terrain", "CIV4BonusInfos.xml")

world = None  # The map and the game that the script works on at the moment


def make_enum(name, first=0, none=None, **values):
    members = dict(values)
    if none:
        members[none] = -1
    return type(name, (int,), members)


def numbered(names, first=0):
    return dict([(name, first + i) for i, name in enumerate(names)])


PlotTypes = make_enum("PlotTypes", PLOT_PEAK=0, PLOT_HILLS=1, PLOT_LAND=2, PLOT_OCEAN=3)
YieldTypes = make_enum("YieldTypes", YIELD_FOOD=0, YIELD_PRODUCTION=1, YIELD_COMMERCE=2, NUM_YIELD_TYPES=3)
DirectionTypes = make_enum("DirectionTypes", NUM_DIRECTION_TYPES=8)
CardinalDirectionTypes = make_enum("CardinalDirectionTypes", none="NO_CARDINALDIRECTION", CARDINALDIRECTION_NORTH=0,
                                   CARDINALDIRECTION_EAST=1, CARDINALDIRECTION_SOUTH=2, CARDINALDIRECTION_WEST=3)
WorldSizeTypes = make_enum("WorldSizeTypes", **numbered(["WORLDSIZE_" + s for s in (
    "DUEL", "TINY", "SMALL", "STANDARD", "LARGE", "HUGE", "TOTESTRA", "EPIC")]))
BonusTypes = make_enum("BonusTypes", none="NO_BONUS")
BonusClassTypes = make_enum("BonusClassTypes", none="NO_BONUSCLASS")
FeatureTypes = make_enum("FeatureTypes", none="NO_FEATURE")
TeamTypes = make_enum("TeamTypes", none="NO_TEAM")
TechTypes = make_enum("TechTypes", none="NO_TECH")
PlayerTypes = make_enum("PlayerTypes", none="NO_PLAYER")
ButtonPopupTypes = make_enum("ButtonPopupTypes", BUTTONPOPUP_PYTHON=0)

DIRECTIONS = [(0, 1), (1, 1), (1, 0), (1, -1), (0, -1), (-1, -1), (-1, 0), (-1, 1)]
CITY_PLOTS = [(0, 0)] + DIRECTIONS + [(dx, dy) for dy in range(-2, 3) for dx in range(-2, 3)
                                      if max(abs(dx), abs(dy)) == 2 and abs(dx) + abs(dy) < 4]

TERRAINS = ["TERRAIN_GRASS", "TERRAIN_PLAINS", "TERRAIN_DESERT", "TERRAIN_TUNDRA", "TERRAIN_SNOW", "TERRAIN_COAST",
            "TERRAIN_OCEAN", "TERRAIN_PEAK", "TERRAIN_HILL"]
TERRAIN_YIELDS = [(2, 0, 0), (1, 1, 0), (0, 0, 0), (1, 0, 0), (0, 0, 0), (1, 0, 2), (1, 0, 1), (0, 0, 0), (0, 0, 0)]
WATER = (5, 6)
FEATURES = ["FEATURE_ICE", "FEATURE_JUNGLE", "FEATURE_OASIS", "FEATURE_FLOOD_PLAINS", "FEATURE_FOREST"]
FEATURE_YIELDS = [(0, 0, 0), (-1, 0, 0), (3, 0, 2), (3, 0, 0), (0, 1, 0)]
HANDICAPS = ["HANDICAP_" + s for s in ("SETTLER", "CHIEFTAIN", "WARLORD", "NOBLE", "PRINCE", "MONARCH", "EMPEROR",
                                       "IMMORTAL", "DEITY")]
TECHS = ["TECH_" + s for s in ("FISHING", "AGRICULTURE", "HUNTING", "MINING", "MASONRY", "ANIMAL_HUSBANDRY", "POTTERY",
                               "BRONZE_WORKING", "IRON_WORKING", "MYSTICISM", "THE_WHEEL")]  # Those of the first era
LATER_TECH = len(TECHS)
IMPROVEMENTS = [  # name, tech, yields, needs hills, needs flat land
    ("IMPROVEMENT_FARM", "TECH_AGRICULTURE", (1, 0, 0), False, True),
    ("IMPROVEMENT_MINE", "TECH_MINING", (0, 2, 0), True, False),
    ("IMPROVEMENT_COTTAGE", "TECH_POTTERY", (0, 0, 1), False, True),
    ("IMPROVEMENT_WINDMILL", None, (1, 1, 0), True, False),
]


class BonusInfo:
    def __init__(self, xml):
        self.xml = xml
        self.type = self.text("Type")
        self.yields = ([int(n) for n in re.findall("<iYieldChange>(.*?)<", xml)] + [0, 0, 0])[:3]
        self.terrains = self.allowed("TerrainBooleans", "TerrainType")
        self.features = self.allowed("FeatureBooleans", "FeatureType")
        self.feature_terrains = self.allowed("FeatureTerrainBooleans", "TerrainType")

    def text(self, tag):
        return re.search("<%s>(.*?)</%s>" % (tag, tag), self.xml).group(1)

    def allowed(self, block, tag):
        found = re.search("<%s>(.*?)</%s>" % (block, block), self.xml, re.S)
        return found and re.findall("<%s>(.*?)<" % tag, found.group(1)) or []

    def number(self, tag):
        return int(self.text(tag))

    def tech(self, tag):
        name = self.text(tag)
        if name == "NONE":
            return -1
        return name in TECHS and TECHS.index(name) or (name != TECHS[0] and LATER_TECH or 0)

    def getType(self): return self.type
    def getYieldChange(self, i): return self.yields[i]
    def getBonusClassType(self): return self.text("BonusClassType")
    def getTechCityTrade(self): return self.tech("TechCityTrade")
    def getTechReveal(self): return self.tech("TechReveal")
    def getMinAreaSize(self): return self.number("iMinAreaSize")
    def getMaxLatitude(self): return self.number("iMaxLatitude")
    def getMinLatitude(self): return self.number("iMinLatitude")
    def getUniqueRange(self): return self.number("iUnique")
    def isOneArea(self): return self.text("bArea") == "1"
    def isNormalize(self): return self.text("bNormalize") == "1"
    def isHills(self): return self.text("bHills") == "1"
    def isFlatlands(self): return self.text("bFlatlands") == "1"
    def isNoRiverSide(self): return self.text("bNoRiverSide") == "1"
    def isRequiresFlatlands(self): return self.isFlatlands() and not self.isHills()
    def isTerrain(self, i): return TERRAINS[i] in self.terrains
    def isFeature(self, i): return FEATURES[i] in self.features
    def isFeatureTerrain(self, i): return TERRAINS[i] in self.feature_terrains


BONUSES = [BonusInfo(xml) for xml in re.findall("<BonusInfo>.*?</BonusInfo>", open(BONUS_XML).read(), re.S)]


class FeatureInfo:
    def __init__(self, i): self.i = i
    def getType(self): return FEATURES[self.i]
    def getYieldChange(self, i): return FEATURE_YIELDS[self.i][i]
    def getRiverYieldChange(self, i): return 0
    def getHillsYieldChange(self, i): return 0
    def isRequiresFlatlands(self): return self.i == 3


class ImprovementInfo:
    def __init__(self, i): self.i = i
    def getType(self): return IMPROVEMENTS[self.i][0]
    def getImprovementBonusYield(self, bonus, i): return 0


class BuildInfo:
    def __init__(self, i): self.i = i
    def getImprovement(self): return self.i
    def isFeatureRemove(self, feature): return feature in (1, 4)

    def getTechPrereq(self):
        tech = IMPROVEMENTS[self.i][1]
        return tech and TECHS.index(tech) or LATER_TECH


class TechInfo:
    def __init__(self, i): self.i = i
    def getEra(self): return int(self.i >= LATER_TECH)


class Area:
    def __init__(self, number=-1, water=False):
        self.number, self.water, self.size = number, water, 0

    def getID(self): return self.number
    def getNumTiles(self): return self.size
    def isNone(self): return self.number == -1
    def isWater(self): return self.water
    def isLake(self): return self.water and self.size <= 9

    def getNumBonuses(self, bonus):
        return len([p for p in world.plots if p.bonus == bonus and p.area_number == self.number])


class NoPlot:
    """What the game returns for places outside of the map: questions are answered with no, numbers are -1."""
    def __getattr__(self, name):
        if name.startswith("is"):
            return lambda *args: name == "isNone"
        if name.startswith("get"):
            return lambda *args: -1
        if name.startswith("set"):
            return lambda *args: None
        raise AttributeError(name)


class Plot:
    def __init__(self, x, y):
        self.x, self.y = x, y
        self.type, self.terrain, self.feature, self.variety, self.bonus = 3, 6, -1, -1, -1
        self.north_of_river = self.west_of_river = False
        self.we_direction = self.ns_direction = -1
        self.area_number = -1
        self.starting = False

    def neighbours(self, directions=DIRECTIONS):
        plots = [world.plot(self.x + dx, self.y + dy) for dx, dy in directions]
        return [plot for plot in plots if not plot.isNone()]

    def isNone(self): return False
    def getX(self): return self.x
    def getY(self): return self.y
    def getPlotType(self): return self.type
    def getTerrainType(self): return self.terrain
    def getFeatureType(self): return self.feature
    def getFeatureVariety(self): return self.variety
    def getBonusType(self, team): return self.bonus
    def isWater(self): return self.type == PlotTypes.PLOT_OCEAN
    def isPeak(self): return self.type == PlotTypes.PLOT_PEAK
    def isHills(self): return self.type == PlotTypes.PLOT_HILLS
    def isFlatlands(self): return self.type == PlotTypes.PLOT_LAND
    def isImpassable(self): return self.isPeak() or self.feature == 0
    def isPotentialCityWork(self): return True
    def isNOfRiver(self): return self.north_of_river
    def isWOfRiver(self): return self.west_of_river
    def getRiverWEDirection(self): return self.we_direction
    def getRiverNSDirection(self): return self.ns_direction
    def getRiverID(self): return -1
    def setRiverID(self, number): pass
    def setBonusType(self, bonus): self.bonus = bonus
    def setImprovementType(self, improvement): pass
    def setStartingPlot(self, starting): self.starting = starting

    def setNOfRiver(self, on, direction):
        self.north_of_river, self.we_direction = on, direction

    def setWOfRiver(self, on, direction):
        self.west_of_river, self.ns_direction = on, direction

    def setPlotType(self, plot_type, recalculate, rebuild):
        self.type = plot_type
        world.areas = None

    def setTerrainType(self, terrain, recalculate, rebuild):
        self.terrain = terrain
        if (terrain in WATER) != self.isWater():
            self.setPlotType(terrain in WATER and 3 or 2, recalculate, rebuild)

    def setFeatureType(self, feature, variety):
        self.feature, self.variety = feature, variety

    def isRiver(self):
        west, north = world.plot(self.x - 1, self.y), world.plot(self.x, self.y + 1)
        return self.north_of_river or self.west_of_river or west.isWOfRiver() or north.isNOfRiver()

    isRiverSide = isRiver

    def isFreshWater(self):
        return self.isRiver() or True in [plot.isWater() and plot.area().isLake() for plot in self.neighbours()]

    def getLatitude(self):
        return abs(int(round(self.y * 180.0 / (world.height - 1))) - 90)

    def area(self):
        world.number_areas()
        return world.areas[self.area_number]

    def getArea(self): return self.area().getID()

    def waterArea(self):
        areas = [plot.area() for plot in self.neighbours() if plot.isWater()]
        return areas and max([(area.size, area.number, area) for area in areas])[2] or Area()

    def calculateBestNatureYield(self, i, team, ignore_feature):
        if self.isPeak():
            return 0
        amount = TERRAIN_YIELDS[self.terrain][i]
        if self.isHills():
            amount += (-1, 1, 0)[i]
        if self.feature != -1:
            amount += FEATURE_YIELDS[self.feature][i]
        return max(0, amount)

    def canHaveImprovement(self, improvement, team, potential):
        name, tech, yields, hills, flat = IMPROVEMENTS[improvement]
        return (hills and self.isHills()) or (flat and self.isFlatlands() and self.terrain in (0, 1))

    def calculateImprovementYieldChange(self, improvement, i, player, optimal):
        return IMPROVEMENTS[improvement][2][i]


class Player:
    def __init__(self, number, human, handicap):
        self.number, self.human, self.handicap, self.start = number, human, handicap, None

    def isAlive(self): return True
    def isEverAlive(self): return True
    def isHuman(self): return self.human
    def getHandicapType(self): return self.handicap
    def getStartingPlot(self): return self.start
    def setStartingPlot(self, plot, update): self.start = plot


class NoOne(Player):
    def isAlive(self): return False
    def isEverAlive(self): return False


class World:
    """The map, and also the game and the lists of rules, as the script asks the same questions to each of them."""
    MAX_PLAYERS = 32

    def __init__(self, options, climate, sea_level, players, handicap):
        self.options, self.climate, self.sea_level = options, climate, sea_level
        self.players = [Player(i, i == 0, handicap) for i in range(players)]
        self.players += [NoOne(i, False, -1) for i in range(players, self.MAX_PLAYERS)]
        self.width = self.height = 0
        self.signs, self.popups, self.default_impl = [], [], False
        self.areas, self.distances = None, {}

    def resize(self, width, height, wrap_x, wrap_y):
        self.width, self.height, self.wrap_x, self.wrap_y = width, height, wrap_x, wrap_y
        self.plots = [Plot(x, y) for y in range(height) for x in range(width)]
        self.areas = None

    def plot(self, x, y):
        if self.wrap_x:
            x %= self.width
        if self.wrap_y:
            y %= self.height
        if 0 <= x < self.width and 0 <= y < self.height:
            return self.plots[y * self.width + x]
        return NoPlot()

    def number_areas(self):
        if self.areas is not None:
            return
        self.areas, self.distances = [], {}
        for plot in self.plots:
            plot.area_number = -1
        for first in self.plots:
            if first.area_number != -1:
                continue
            area = Area(len(self.areas), first.isWater())
            self.areas.append(area)
            first.area_number = area.number
            found = [first]
            directions = area.water and DIRECTIONS[::2] or DIRECTIONS
            for plot in found:
                for other in plot.neighbours(directions):
                    if other.area_number == -1 and other.isWater() == area.water:
                        other.area_number = area.number
                        found.append(other)
            area.size = len(found)

    def path_distance(self, start, end):
        self.number_areas()
        key = start.x, start.y
        if key not in self.distances:
            steps = {key: 0}
            found = [start]
            for plot in found:
                for other in plot.neighbours():
                    if (other.x, other.y) not in steps and not other.isWater() and not other.isPeak():
                        steps[other.x, other.y] = steps[plot.x, plot.y] + 1
                        found.append(other)
            self.distances[key] = steps
        return self.distances[key].get((end.x, end.y), -1)

    # CyMap
    def getGridWidth(self): return self.width
    def getGridHeight(self): return self.height
    def getClimate(self): return self.climate
    def getSeaLevel(self): return self.sea_level
    def getCustomMapOption(self, i): return self.options.get(i, 0)
    def plotByIndex(self, i): return self.plots[i]
    def recalculateAreas(self): self.areas = None
    def getNumBonuses(self, bonus): return len([p for p in self.plots if p.bonus == bonus])
    def resetPathDistance(self): pass
    def calculatePathDistance(self, start, end): return self.path_distance(start, end)

    # CyGlobalContext
    def getMap(self): return self
    def getGame(self): return self
    def getPlayer(self, i): return self.players[i]
    def getMAX_PLAYERS(self): return self.MAX_PLAYERS
    def getMAX_CIV_PLAYERS(self): return self.MAX_PLAYERS
    def getNUM_CITY_PLOTS(self): return len(CITY_PLOTS)
    def getFOOD_CONSUMPTION_PER_POPULATION(self): return 2
    def getNumBonusInfos(self): return len(BONUSES)
    def getNumBuildInfos(self): return len(IMPROVEMENTS)
    def getBonusInfo(self, i): return i >= 0 and BONUSES[i] or None
    def getFeatureInfo(self, i): return i >= 0 and FeatureInfo(i) or None
    def getImprovementInfo(self, i): return i >= 0 and ImprovementInfo(i) or None
    def getBuildInfo(self, i): return BuildInfo(i)
    def getTechInfo(self, i): return i >= 0 and TechInfo(i) or None

    def getInfoTypeForString(self, name):
        for names in (TERRAINS, FEATURES, HANDICAPS):
            if name in names:
                return names.index(name)
        return -1

    # CyGame
    def getStartEra(self): return 0
    def isNetworkMultiPlayer(self): return False
    def countCivPlayersAlive(self): return len([p for p in self.players if p.isAlive()])
    countCivPlayersEverAlive = countCivPlayersAlive

    # CyEngine, CyPythonMgr and CyPopupInfo
    def addSign(self, plot, player, text): self.signs.append((plot, text))
    def allowDefaultImpl(self): self.default_impl = True
    def setButtonPopupType(self, popup_type): pass
    def setText(self, text): self.popups.append(text)
    def setOnClickedPythonCallback(self, name): pass
    def addPythonButton(self, text, art): pass
    def addPopup(self, player): pass


class BonusBalancer:
    def normalizeAddExtras(self): pass


def plot_city(x, y, i):
    return world.plot(x + CITY_PLOTS[i][0], y + CITY_PLOTS[i][1])


def get_areas():
    world.number_areas()
    return list(world.areas)


def install():
    names = dict([(name, value) for name, value in globals().items() if name.endswith("Types")])
    for name in ("CyMap", "CyGlobalContext", "CyGame", "CyEngine", "CyPythonMgr", "CyPopupInfo", "CyMapGenerator"):
        names[name] = lambda: world
    names["plotCity"] = plot_city
    names["NiTextOut"] = lambda text: None
    util = {"BonusBalancer": BonusBalancer, "getAreas": get_areas}
    for module, content in (("CvPythonExtensions", names), ("CvUtil", {}), ("CvMapGeneratorUtil", util)):
        sys.modules[module] = types.ModuleType(module)
        sys.modules[module].__dict__.update(content)


class Output:
    """Swallows what the script prints, which the game would write into a log file."""
    def __init__(self): self.lines = self.size = 0

    def write(self, text):
        self.lines += text.count("\n")
        self.size += len(text)


class Totestra:
    """A freshly loaded map script together with the world it works on."""
    code = None

    def __init__(self, seed=1, size=WorldSizeTypes.WORLDSIZE_DUEL, climate=0, sea_level=1, players=2, handicap=3,
                 edit=None, **options):
        global world
        install()
        self.seed, self.size, self.output = seed, size, Output()
        if edit or not Totestra.code:
            source = open(SCRIPT, "rU").read() + "\n"
            for old, new in edit or []:
                assert old in source, old
                source = source.replace(old, new)
            code = compile(source, SCRIPT, "exec")
            if not edit:
                Totestra.code = code
        else:
            code = Totestra.code
        self.module = types.ModuleType("Totestra")
        world = self.world = World({}, climate, sea_level, players, handicap)
        self.run(lambda: eval(code, self.module.__dict__))
        for i in range(self.module.OPTION_MAX):
            self.world.options[i] = self.module.getCustomMapOptionDefault([i])
        for name, value in options.items():
            self.world.options[getattr(self.module, "OPTION_" + name)] = value
        self.run(self.start)

    def __getattr__(self, name):
        return getattr(self.module, name)

    def run(self, function, *args):
        stdout, sys.stdout = sys.stdout, self.output
        try:
            return function(*args)
        finally:
            sys.stdout = stdout

    def start(self):
        """What CvMap::init does."""
        self.module.beforeInit()
        self.module.mc.totestra = self.seed
        width, height = self.module.getGridSize([self.size])
        self.world.resize(width * 4, height * 4, self.module.getWrapX(), self.module.getWrapY())
        self.module.mc.width, self.module.mc.height = width * 4, height * 4

    def make_land(self):
        """What CvMapGenerator::generateRandomMap does."""
        def step():
            for plot, plot_type in zip(self.world.plots, self.module.generatePlotTypes()):
                plot.type = plot_type
            for plot, terrain in zip(self.world.plots, self.module.generateTerrainTypes()):
                plot.terrain = terrain
            self.world.areas = None
        self.run(step)

    def add_elements(self):
        """What CvMapGenerator::addGameElements does."""
        for step in (self.module.addRivers, self.module.addLakes, self.module.addFeatures, self.module.addBonuses):
            self.run(step)

    def place_players(self):
        self.run(self.module.assignStartingPlots)

    def make_map(self):
        self.make_land()
        self.add_elements()
        self.place_players()
        return self

    def picture(self):
        """The whole map as text, to compare maps."""
        return "\n".join(["".join(["%d%d%d%d%d%d " % (
            p.type, p.terrain, p.feature + 1, p.north_of_river, p.west_of_river, p.starting)
            for p in self.world.plots[y * self.world.width:(y + 1) * self.world.width]])
            for y in range(self.world.height)])

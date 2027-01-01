#include "engine/TestEngine.h"
#include "Testing.h"

// The Great Wall puts free walls into every city on its continent.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static BuildingTypes walls() { return type<BuildingTypes>("BUILDING_WALLS"); }

static CvCity* found(int owner, int x, int y)
{
	player(owner).found(x, y);
	return GC.getMap().plot(x, y)->getPlotCity();
}

// Two continents: x < 12 and x > 12.
static void startOnTwoContinents()
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_ANCIENT", 24);
	for (int y = 0; y < 24; y++)
		for (int x : {0, 12})
			GC.getMap().plot(x, y)->setPlotType(PLOT_OCEAN, false, false);
	GC.getMap().recalculateAreas();
	CHECK(GC.getMap().plot(5, 5)->getArea() != GC.getMap().plot(18, 5)->getArea());
}

TEST(the_great_wall_gives_walls_to_its_continent)
{
	startOnTwoContinents();
	CvCity* capital = found(0, 5, 5);
	CvCity* near = found(0, 5, 12);
	CvCity* far = found(0, 18, 5);
	CvCity* foreign = found(1, 18, 18);
	const BuildingTypes wonder = type<BuildingTypes>("BUILDING_GREAT_WALL");

	capital->setNumRealBuilding(wonder, 1);
	CHECK_EQUAL(1, capital->getNumBuilding(walls()));
	CHECK_EQUAL(1, near->getNumBuilding(walls()));
	CHECK_EQUAL(0, far->getNumBuilding(walls()));
	CHECK_EQUAL(0, foreign->getNumBuilding(walls()));

	CHECK_EQUAL(1, found(0, 5, 18)->getNumBuilding(walls()));
	CHECK_EQUAL(0, found(0, 18, 11)->getNumBuilding(walls()));

	capital->setNumRealBuilding(wonder, 0);
	CHECK_EQUAL(0, capital->getNumBuilding(walls()));
	CHECK_EQUAL(0, near->getNumBuilding(walls()));
}

// In the WorldBuilder, land can become water while somebody owns the wonder.
TEST(cities_lose_their_walls_when_the_sea_separates_them_from_the_great_wall)
{
	startOnTwoContinents();
	CvCity* capital = found(0, 5, 5);
	CvCity* near = found(0, 5, 11);
	CvCity* far = found(0, 5, 18);
	capital->setNumRealBuilding(type<BuildingTypes>("BUILDING_GREAT_WALL"), 1);
	CHECK_EQUAL(1, far->getNumBuilding(walls()));
	for (int x = 1; x < 12; x++)
		GC.getMap().plot(x, 15)->setPlotType(PLOT_OCEAN);
	CHECK(capital->area() != far->area());
	CHECK_EQUAL(1, capital->getNumBuilding(walls()));
	CHECK_EQUAL(1, near->getNumBuilding(walls()));
	CHECK_EQUAL(0, far->getNumBuilding(walls()));

	GC.getMap().plot(6, 15)->setPlotType(PLOT_LAND);
	CHECK(capital->area() == far->area());
	CHECK_EQUAL(1, far->getNumBuilding(walls()));
	capital->setNumRealBuilding(type<BuildingTypes>("BUILDING_GREAT_WALL"), 0);
	CHECK_EQUAL(0, far->getNumBuilding(walls()));
}

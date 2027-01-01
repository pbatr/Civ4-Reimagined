#include "engine/WholeGame.h"
#include "engine/HumanPlayer.h"
#include "CvGameTextMgr.h"

// Water spreads from farm to farm. Farms on the land of the Maya have water everywhere.

static bool isAlwaysWatered(const CvPlot& plot)
{
	return plot.getOwner() != NO_PLAYER && GET_PLAYER(plot.getOwner()).isAlwaysFreshWater();
}

// Which plots have water, calculated anew for the whole map
static std::set<int> watered()
{
	std::set<int> result;
	std::vector<int> open;
	const CvMap& map = GC.getMap();
	for (int i = 0; i < map.numPlots(); i++)
	{
		const CvPlot& plot = *map.plotByIndex(i);
		if (plot.isPotentialIrrigation() && (plot.isFreshWater() || isAlwaysWatered(plot)))
			open.push_back(i);
	}
	while (!open.empty())
	{
		const int i = open.back();
		open.pop_back();
		if (!result.insert(i).second)
			continue;
		const CvPlot& plot = *map.plotByIndex(i);
		for (int j = 0; j < NUM_DIRECTION_TYPES; j++)
		{
			const CvPlot* next = plotDirection(plot.getX(), plot.getY(), (DirectionTypes)j);
			if (next && next->isPotentialIrrigation())
				open.push_back(map.plotNum(next->getX(), next->getY()));
		}
	}
	return result;
}

static size_t checkWater(const std::string& when)
{
	const std::set<int> expected = watered();
	int wrong = 0;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		const CvPlot& plot = *GC.getMap().plotByIndex(i);
		if (plot.isIrrigated() != (expected.count(i) == 1) && wrong++ < 3)
			failTest(__FILE__, __LINE__, when + ": " + std::to_string(plot.getX()) + "/" + std::to_string(plot.getY()) + (plot.isIrrigated() ? " has water from nowhere" : " has no water"));
	}
	return expected.size();
}

// Any improvement, owner or feature can appear or disappear.
TEST(water_spreads_after_many_changes)
{
	const int seed = getenv("SEED") ? atoi(getenv("SEED")) : 1;
	const ImprovementTypes farm = type<ImprovementTypes>("IMPROVEMENT_FARM");
	for (int maya = 0; maya < 2; maya++)
	{
		TestEngine::newGame({"CIVILIZATION_ENGLAND", maya ? "CIVILIZATION_MAYA" : "CIVILIZATION_FRANCE"}, "ERA_RENAISSANCE", 20, seed + 1);
		for (int i = 0; i < 2; i++)
			GET_TEAM((TeamTypes)i).setHasTech(type<TechTypes>("TECH_CROP_ROTATION"), true, (PlayerTypes)i, false, false);
		CHECK(GET_TEAM((TeamTypes)0).isIrrigation() && GET_TEAM((TeamTypes)1).isIrrigation());
		CHECK(GET_PLAYER((PlayerTypes)1).isAlwaysFreshWater() == (maya == 1));
		size_t most = 0;
		CvRandom dice;
		dice.init(seed + 1);
		CvMap& map = GC.getMap();
		map.plot(10, 10)->setFeatureType(type<FeatureTypes>("FEATURE_OASIS"));
		map.plot(4, 4)->setNOfRiver(true, CARDINALDIRECTION_EAST);
		for (int round = 0; round < 1500; round++)
		{
			CvPlot* plot = map.plot(dice.get(20), 1 + dice.get(19));
			std::string what;
			switch (dice.get(4))
			{
			case 0:
			case 1:
				what = "farm";
				plot->setImprovementType(farm);
				break;
			case 2:
				what = "no farm";
				if (dice.get(2))
					plot->setImprovementType(NO_IMPROVEMENT);
				break;
			case 3:
				what = "owner";
				plot->setOwner((PlayerTypes)(dice.get(3) - 1), false, false);
				break;
			}
			most = std::max(most, checkWater((maya ? "with the Maya, round " : "round ") + std::to_string(round) + ", " + what));
		}
		CHECK(most > (getenv("SEED") ? 0 : 10));
	}
}

TEST(farms_dry_up_without_the_maya)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_MAYA"}, "ERA_RENAISSANCE");
	GET_TEAM((TeamTypes)0).setHasTech(type<TechTypes>("TECH_CROP_ROTATION"), true, (PlayerTypes)0, false, false);
	const ImprovementTypes farm = type<ImprovementTypes>("IMPROVEMENT_FARM");
	CvPlot* plots[2] = {GC.getMap().plot(10, 10), GC.getMap().plot(11, 10)};
	for (CvPlot* plot : plots)
	{
		plot->setOwner((PlayerTypes)1, false, false);
		plot->setImprovementType(farm);
		CHECK(plot->isIrrigated());
	}
	const int food = plots[0]->getYield(YIELD_FOOD);
	plots[0]->setOwner((PlayerTypes)0, false, false);
	CHECK(plots[0]->isIrrigated()); // from the other farm
	plots[1]->setOwner((PlayerTypes)0, false, false);
	CHECK(!plots[0]->isIrrigated() && !plots[1]->isIrrigated());
	CHECK_EQUAL(food - 1, plots[0]->getYield(YIELD_FOOD));
	plots[1]->setOwner((PlayerTypes)1, false, false);
	CHECK(plots[0]->isIrrigated() && plots[1]->isIrrigated());
}

// Everybody else only learns that the Maya own a farm when they see it.
TEST(water_doesnt_tell_that_the_maya_own_a_farm_in_the_fog)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_MAYA"}, "ERA_RENAISSANCE");
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	const TeamTypes active = GC.getGame().getActiveTeam();
	CHECK_EQUAL(0, (int)active);
	CvPlot* plot = GC.getMap().plot(10, 10);
	plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
	plot->setRevealed(active, true, false, NO_TEAM, false);
	CHECK(!plot->isVisible(active, false));
	const auto text = [&] { CvWStringBuffer s; GAMETEXT.setPlotHelp(s, plot); return std::wstring(s.getCString()); };
	const std::wstring before = text();
	const int food = plot->calculateYield(YIELD_FOOD, true);
	CHECK(before.find(L"TXT_KEY_PLOT_NOT_IRRIGATED") != std::wstring::npos);
	plot->setOwner((PlayerTypes)1, false, false);
	CHECK(plot->isIrrigated());
	CHECK(before == text());
	CHECK_EQUAL(food, plot->calculateYield(YIELD_FOOD, true));
	CHECK_EQUAL(food + 1, plot->calculateYield(YIELD_FOOD, false));
	plot->changeVisibilityCount(active, 1, NO_INVISIBLE, false);
	CHECK_EQUAL(food + 1, plot->calculateYield(YIELD_FOOD, true));
	CHECK(text().find(L"TXT_KEY_PLOT_NOT_IRRIGATED") == std::wstring::npos);
}

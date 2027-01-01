#include "Testing.h"

// Improvements grow, find resources and get plundered

namespace { struct PlotAccess : CvPlot {
	static void grow(CvPlot& plot) { (plot.*&PlotAccess::doFeature)(); }
	static void work(CvPlot& plot) { (plot.*&PlotAccess::doImprovement)(); }
}; }

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }
static CvPlot* plotAt(int x, int y) { return GC.getMap().plot(x, y); }
static ImprovementTypes improvement(const char* name) { return type<ImprovementTypes>((std::string("IMPROVEMENT_") + name).c_str()); }

static void start(const char* civilization = "CIVILIZATION_CHINA")
{
	TestEngine::newGame({civilization, "CIVILIZATION_JAPAN"}, "ERA_ANCIENT");
	player(0).found(5, 5);
	player(1).found(15, 5);
	team(0).meet((TeamTypes)1, false);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		GC.getMap().plotByIndex(i)->setFeatureType(NO_FEATURE);
		GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
	}
}

static void own(int owner, int x, int y) { plotAt(x, y)->setOwner((PlayerTypes)owner, false, false); }

TEST(forest_preserves_make_happy_and_let_forests_grow_faster)
{
	start();
	const FeatureTypes forest = type<FeatureTypes>("FEATURE_FOREST");
	CvCity* city = plotAt(5, 5)->getPlotCity();
	own(0, 6, 5);
	plotAt(6, 5)->setFeatureType(forest);
	const int happiness = city->happyLevel();
	plotAt(6, 5)->setImprovementType(improvement("FOREST_PRESERVE"));
	CHECK_EQUAL(happiness + 1, city->happyLevel());
	plotAt(6, 5)->setImprovementType(NO_IMPROVEMENT);
	CHECK_EQUAL(happiness, city->happyLevel());

	// A tile beside each kind of forest, many times
	const auto grown = [&](ImprovementTypes neighbour, bool route) {
		plotAt(9, 12)->setFeatureType(forest);
		plotAt(9, 12)->setImprovementType(neighbour);
		CvPlot& plot = *plotAt(10, 12);
		plot.setRouteType(route ? type<RouteTypes>("ROUTE_ROAD") : NO_ROUTE, true);
		int count = 0;
		for (int i = 0; i < 40000; i++)
		{
			PlotAccess::grow(plot);
			count += plot.getFeatureType() == forest;
			plot.setFeatureType(NO_FEATURE);
		}
		return count;
	};
	const int wild = grown(NO_IMPROVEMENT, false), preserve = grown(improvement("FOREST_PRESERVE"), false);
	CHECK(wild >= 10 && wild <= 60); // 8 in 10000
	CHECK(preserve >= 190 && preserve <= 330); // 64 in 10000
	CHECK_EQUAL(0, grown(improvement("LUMBERMILL"), false));
	CHECK(grown(improvement("FOREST_PRESERVE"), true) < preserve * 3 / 4);
}

TEST(nothing_grows_under_units_and_improvements)
{
	start();
	const FeatureTypes forest = type<FeatureTypes>("FEATURE_FOREST");
	plotAt(9, 12)->setFeatureType(forest);
	plotAt(9, 12)->setImprovementType(improvement("FOREST_PRESERVE"));
	CvUnit* unit = player(0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 10, 12);
	for (int i = 0; i < 5000; i++)
		PlotAccess::grow(*plotAt(10, 12));
	CHECK_EQUAL(NO_FEATURE, plotAt(10, 12)->getFeatureType());
	unit->kill(false);
	plotAt(10, 12)->setImprovementType(improvement("FARM"));
	for (int i = 0; i < 5000; i++)
		PlotAccess::grow(*plotAt(10, 12));
	CHECK_EQUAL(NO_FEATURE, plotAt(10, 12)->getFeatureType());
}

TEST(worked_mines_sometimes_find_resources_that_are_known)
{
	start();
	CvPlot& mine = *plotAt(6, 5);
	own(0, 6, 5);
	mine.setPlotType(PLOT_HILLS, false, false);
	mine.setImprovementType(improvement("MINE"));
	CvCity* city = plotAt(5, 5)->getPlotCity();
	city->setWorkingPlot(&mine, true);
	CHECK(mine.isBeingWorked());
	std::map<BonusTypes, int> found;
	const int turns = 60000;
	for (int i = 0; i < turns; i++)
	{
		PlotAccess::work(mine);
		if (mine.getBonusType() != NO_BONUS)
			found[mine.getBonusType()]++;
		mine.setBonusType(NO_BONUS);
	}
	int kinds = 0;
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
	{
		const bool possible = GC.getImprovementInfo(improvement("MINE")).getImprovementBonusDiscoverRand(i) > 0 && team(0).isBonusRevealed((BonusTypes)i);
		kinds += possible;
		// 1 in 10000 each turn
		CHECK(possible ? found[(BonusTypes)i] <= 20 : found[(BonusTypes)i] == 0);
	}
	int total = 0;
	for (const auto& entry : found)
		total += entry.second;
	CHECK(kinds > 0);
	CHECK(total >= kinds * 2 && total <= kinds * 12);
	CHECK_EQUAL(0, found[type<BonusTypes>("BONUS_URANIUM")]);
}

TEST(plundered_towns_shrink_step_by_step_and_bring_gold)
{
	start();
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	own(1, 14, 5);
	CvPlot& plot = *plotAt(14, 5);
	int gold = 0, most = 0;
	const int rounds = 60;
	for (int i = 0; i < rounds; i++)
	{
		plot.setImprovementType(improvement("TOWN"));
		for (const char* next : {"VILLAGE", "HAMLET", "COTTAGE", ""})
		{
			CvUnit* unit = player(0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 14, 5);
			const int before = player(0).getGold();
			CHECK(unit->pillage());
			CHECK(plot.getImprovementType() == (*next ? improvement(next) : NO_IMPROVEMENT));
			most = std::max(most, player(0).getGold() - before);
			gold += player(0).getGold() - before;
			CHECK(!unit->canMove());
			unit->kill(false);
		}
	}
	// Each step brings two random amounts from 0 to 10.
	CHECK(gold >= rounds * 4 * 8 && gold <= rounds * 4 * 12);
	CHECK(most > 14 && most <= 20);
}

TEST(own_improvements_bring_no_gold)
{
	start();
	own(0, 6, 5);
	const int gold = player(0).getGold();
	for (int i = 0; i < 20; i++)
	{
		plotAt(6, 5)->setImprovementType(improvement("TOWN"));
		CHECK(player(0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 6, 5)->pillage());
		CHECK_EQUAL(improvement("VILLAGE"), plotAt(6, 5)->getImprovementType());
	}
	CHECK_EQUAL(gold, player(0).getGold());
}

TEST(bombers_destroy_farms_more_easily_than_forts)
{
	start();
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	own(1, 14, 5);
	plotAt(14, 5)->changeVisibilityCount((TeamTypes)0, 1, NO_INVISIBLE, true);
	int destroyed[2] = {0, 0};
	for (int fort = 0; fort < 2; fort++)
		for (int i = 0; i < 300; i++)
		{
			plotAt(14, 5)->setImprovementType(improvement(fort ? "FORT" : "FARM"));
			plotAt(14, 5)->setRevealedImprovementType((TeamTypes)0, plotAt(14, 5)->getImprovementType());
			CvUnit* bomber = player(0).initUnit(type<UnitTypes>("UNIT_BOMBER"), 5, 5);
			CHECK(bomber->airBomb(14, 5));
			CHECK(bomber->isMadeAttack());
			destroyed[fort] += plotAt(14, 5)->getImprovementType() == NO_IMPROVEMENT;
			bomber->kill(false);
		}
	// The bomber's and the improvement's random numbers decide.
	const int attack = GC.getUnitInfo(type<UnitTypes>("UNIT_BOMBER")).getBombRate();
	for (int fort = 0; fort < 2; fort++)
	{
		const int defence = GC.getImprovementInfo(improvement(fort ? "FORT" : "FARM")).getAirBombDefense();
		int wins = 0;
		for (int a = 0; a < attack; a++)
			for (int d = 0; d < defence; d++)
				wins += a >= d;
		const int expected = 300 * wins / (attack * defence);
		if (std::abs(expected - destroyed[fort]) > 35)
			failTest(__FILE__, __LINE__, std::to_string(destroyed[fort]) + " destroyed instead of about " + std::to_string(expected));
	}
	CHECK(destroyed[0] > destroyed[1]);
}

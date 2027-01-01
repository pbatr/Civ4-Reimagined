#include "engine/HumanPlayer.h"

// In the advanced start, players buy cities, units and so on. Taking something back must return what it has cost.
static int buyAndReturn(CvPlayer& player, AdvancedStartActionTypes action, const CvPlot* plot, int data, const std::string& what)
{
	const int before = player.getAdvancedStartPoints();
	const FeatureTypes feature = plot->getFeatureType();
	player.doAdvancedStartAction(action, plot->getX(), plot->getY(), data, true);
	const int price = before - player.getAdvancedStartPoints();
	if (price == 0)
		return 0; // not possible here
	CHECK(price > 0);
	checkTotals(what);
	player.doAdvancedStartAction(action, plot->getX(), plot->getY(), data, false);
	const int cut = action == ADVANCEDSTARTACTION_IMPROVEMENT && feature != NO_FEATURE && plot->getFeatureType() == NO_FEATURE ? GC.getFeatureInfo(feature).getAdvancedStartRemoveCost() : 0; // The forest doesn't come back.
	if (player.getAdvancedStartPoints() != before - cut)
		failTest(__FILE__, __LINE__, what + " costs " + std::to_string(price) + ", but returns " + std::to_string(price - before + player.getAdvancedStartPoints()));
	checkTotals(what + ", returned");
	return 1;
}

static void checkAdvancedStart(const char* era, int seed, bool roads)
{
	startGame(era, seed);
	GC.getGame().setOption(GAMEOPTION_ADVANCED_START, true);
	playTurns(3);
	HumanPlayer human(seed);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	player.setAdvancedStartPoints(100000);
	const CvCity* capital = player.getCapitalCity();
	int bought[ADVANCEDSTARTACTION_AUTOMATE] = {};
	for (int i = 0; i < 25; i++)
	{
		const CvPlot* plot = plotXY(capital->getX(), capital->getY(), i % 5 - 2, i / 5 - 2);
		if (!plot)
			continue;
		const std::string where = " at " + std::to_string(i);
		for (int j = 0; j < GC.getNumImprovementInfos(); j++)
			if (plot->getImprovementType() == NO_IMPROVEMENT && !plot->isCity())
				bought[ADVANCEDSTARTACTION_IMPROVEMENT] += buyAndReturn(player, ADVANCEDSTARTACTION_IMPROVEMENT, plot, j, GC.getImprovementInfo((ImprovementTypes)j).getType() + where);
		for (int j = 0; j < GC.getNumRouteInfos(); j++)
			if (!plot->isRoute() && !plot->isCity())
				bought[ADVANCEDSTARTACTION_ROUTE] += buyAndReturn(player, ADVANCEDSTARTACTION_ROUTE, plot, j, GC.getRouteInfo((RouteTypes)j).getType() + where);
	}
	CvPlot* home = capital->plot();
	while (CvUnit* unit = home->getUnitByIndex(0))
	{
		CvSelectionGroup* group = unit->getGroup();
		unit->kill(false); // a returned unit could be one that was already there
		group->doDelayedDeath();
	}
	for (int j = 0; j < GC.getNumUnitInfos(); j++)
		bought[ADVANCEDSTARTACTION_UNIT] += buyAndReturn(player, ADVANCEDSTARTACTION_UNIT, home, j, GC.getUnitInfo((UnitTypes)j).getType());
	player.getCapitalCity()->setCulture((PlayerTypes)0, 0, true, true);
	for (int j = 0; j < GC.getNumBuildingInfos(); j++)
		bought[ADVANCEDSTARTACTION_BUILDING] += buyAndReturn(player, ADVANCEDSTARTACTION_BUILDING, home, j, GC.getBuildingInfo((BuildingTypes)j).getType());
	player.getCapitalCity()->setPopulation(std::max(8, home->getPlotCity()->getPopulation())); // Cities can't be made smaller than at the start.
	bought[ADVANCEDSTARTACTION_POP] += buyAndReturn(player, ADVANCEDSTARTACTION_POP, home, -1, "population");
	bought[ADVANCEDSTARTACTION_CULTURE] += buyAndReturn(player, ADVANCEDSTARTACTION_CULTURE, home, -1, "culture");
	player.killUnits(); // Technologies that a unit needs can't be returned.
	for (int j = 0; j < GC.getNumTechInfos(); j++)
		bought[ADVANCEDSTARTACTION_TECH] += buyAndReturn(player, ADVANCEDSTARTACTION_TECH, home, j, GC.getTechInfo((TechTypes)j).getType());
	for (int j = 0; j < GC.getMap().numPlots(); j++)
	{
		bought[ADVANCEDSTARTACTION_CITY] += buyAndReturn(player, ADVANCEDSTARTACTION_CITY, GC.getMap().plotByIndex(j), -1, "city at " + std::to_string(j));
		bought[ADVANCEDSTARTACTION_VISIBILITY] += buyAndReturn(player, ADVANCEDSTARTACTION_VISIBILITY, GC.getMap().plotByIndex(j), -1, "visibility at " + std::to_string(j));
	}
	if (getenv("SHOW_TURNS"))
		for (int j = 0; j < ADVANCEDSTARTACTION_AUTOMATE; j++)
			printf("%d: %d\n", j, bought[j]);
	for (int action : {ADVANCEDSTARTACTION_UNIT, ADVANCEDSTARTACTION_IMPROVEMENT, ADVANCEDSTARTACTION_CITY, ADVANCEDSTARTACTION_BUILDING, ADVANCEDSTARTACTION_POP, ADVANCEDSTARTACTION_CULTURE, ADVANCEDSTARTACTION_TECH, ADVANCEDSTARTACTION_VISIBILITY})
		CHECK_USUAL(bought[action] > 0);
	CHECK_USUAL(roads == (bought[ADVANCEDSTARTACTION_ROUTE] > 0));
	player.doAdvancedStartAction(ADVANCEDSTARTACTION_EXIT, home->getX(), home->getY(), -1, true);
	human.playTurns(2, 5);
}

TEST(advanced_start_in_the_ancient_era) { checkAdvancedStart("ERA_ANCIENT", 3, false); }
TEST(advanced_start_in_the_renaissance) { checkAdvancedStart("ERA_RENAISSANCE", 5, true); }

// The AI spends its points by itself.
static void checkAdvancedStartOfTheAI(const char* era, int seed, int points, MapKind mapKind)
{
	startGame(era, seed, mapKind);
	GC.getGame().setOption(GAMEOPTION_ADVANCED_START, true);
	for (int i = 0; i < 4; i++)
	{
		GET_PLAYER((PlayerTypes)i).killUnits();
		GET_PLAYER((PlayerTypes)i).setAdvancedStartPoints(points);
	}
	int units = 0;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
		player.AI_doAdvancedStart(true);
		if (getenv("SHOW_TURNS"))
			printf("player %d: %d cities, %d people, %d units, %d points left\n", i, player.getNumCities(), player.getTotalPopulation(), player.getNumUnits(), player.getAdvancedStartPoints());
		CHECK_USUAL(player.getNumCities() > 0); // Not every starting position has room for a city.
		units += player.getNumUnits();
		CHECK(player.getAdvancedStartPoints() >= 0);
		CHECK_USUAL(player.getAdvancedStartPoints() < points);
		checkTotals("advanced start of player " + std::to_string(i));
	}
	for (int i = 0; i < 4; i++)
		GET_PLAYER((PlayerTypes)i).doAdvancedStartAction(ADVANCEDSTARTACTION_EXIT, -1, -1, -1, true);
	CHECK(units > 0);
	playTurns(5);
	checkTotals("five turns later");
}

TEST(advanced_start_of_the_ai_in_the_ancient_era) { checkAdvancedStartOfTheAI("ERA_ANCIENT", 3, 600, ONE_CONTINENT); }
TEST(advanced_start_of_the_ai_in_the_renaissance) { checkAdvancedStartOfTheAI("ERA_RENAISSANCE", 5, 3000, ISLANDS); }

// Players can also click on a plot with something else than what they have selected. Then that is returned, but only if it is their own.
TEST(advanced_start_returns_only_what_belongs_to_the_player)
{
	startGame("ERA_RENAISSANCE", 5);
	GC.getGame().setOption(GAMEOPTION_ADVANCED_START, true);
	playTurns(3);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	CvPlayer& other = GET_PLAYER((PlayerTypes)1);
	const RouteTypes road = type<RouteTypes>("ROUTE_ROAD"), railroad = type<RouteTypes>("ROUTE_RAILROAD");
	const UnitTypes worker = type<UnitTypes>("UNIT_WORKER"), warrior = type<UnitTypes>("UNIT_WARRIOR");
	const auto freePlot = [](PlayerTypes owner)
	{
		CvPlot* result = NULL;
		for (int i = 0; i < GC.getMap().numPlots() && !result; i++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			if (plot->getOwner() == owner && !plot->isWater() && !plot->isImpassable() && !plot->isCity() && plot->getNumUnits() == 0)
				result = plot;
		}
		return result;
	};
	const auto take = [&](AdvancedStartActionTypes action, const CvPlot* plot, int data) // the points for it
	{
		const int before = player.getAdvancedStartPoints();
		player.doAdvancedStartAction(action, plot->getX(), plot->getY(), data, false);
		return player.getAdvancedStartPoints() - before;
	};
	CvPlot* theirs = freePlot((PlayerTypes)1);
	CvPlot* ours = freePlot((PlayerTypes)0);
	CHECK(theirs && ours);
	if (!theirs || !ours)
		return;
	player.setAdvancedStartPoints(1000);

	// Units of others stay, on their land and on ours.
	for (CvPlot* plot : {theirs, ours})
	{
		const int foreign = other.initUnit(worker, plot->getX(), plot->getY())->getID();
		CHECK_EQUAL(0, take(ADVANCEDSTARTACTION_UNIT, plot, worker));
		CHECK_EQUAL(0, take(ADVANCEDSTARTACTION_UNIT, plot, warrior));
		CHECK(other.getUnit(foreign) != NULL && !other.getUnit(foreign)->isDead());
	}
	// Our own unit next to it can be returned.
	const int own = player.initUnit(worker, ours->getX(), ours->getY())->getID();
	CHECK(take(ADVANCEDSTARTACTION_UNIT, ours, warrior) > 0);
	CHECK(player.getUnit(own) == NULL || player.getUnit(own)->isDead());
	CHECK_EQUAL(0, take(ADVANCEDSTARTACTION_UNIT, ours, warrior));

	for (int i = 0; i < GC.getNumUnitInfos(); i++) // What nobody can buy stays.
		if (player.getAdvancedStartUnitCost((UnitTypes)i, false) < 0 && GC.getUnitInfo((UnitTypes)i).getDomainType() == DOMAIN_LAND)
		{
			const int free = player.initUnit((UnitTypes)i, ours->getX(), ours->getY())->getID();
			CHECK_EQUAL(0, take(ADVANCEDSTARTACTION_UNIT, ours, warrior));
			CHECK(player.getUnit(free) != NULL && !player.getUnit(free)->isDead());
			break;
		}

	theirs->setRouteType(road, true);
	ours->setRouteType(road, true);
	CHECK_EQUAL(0, take(ADVANCEDSTARTACTION_ROUTE, theirs, railroad));
	CHECK_EQUAL(road, theirs->getRouteType());
	take(ADVANCEDSTARTACTION_ROUTE, ours, railroad);
	CHECK_EQUAL(NO_ROUTE, ours->getRouteType());

	const ImprovementTypes farm = type<ImprovementTypes>("IMPROVEMENT_FARM"), mine = type<ImprovementTypes>("IMPROVEMENT_MINE");
	theirs->setImprovementType(farm);
	ours->setImprovementType(farm);
	CHECK_EQUAL(0, take(ADVANCEDSTARTACTION_IMPROVEMENT, theirs, mine));
	CHECK_EQUAL(farm, theirs->getImprovementType());
	take(ADVANCEDSTARTACTION_IMPROVEMENT, ours, mine);
	CHECK_EQUAL(NO_IMPROVEMENT, ours->getImprovementType());
	checkTotals("after the returns");
}

// A whole game that begins with it: nobody has units at first, but everybody gets points, sees the land and builds something.
TEST(games_with_an_advanced_start)
{
	int defenders = 0;
	for (const char* era : {"ERA_ANCIENT", "ERA_MEDIEVAL"})
	{
		TestEngine::GameRules rules;
		rules.options.push_back(GAMEOPTION_ADVANCED_START);
		startCrowdedGame(era, 2, 6, ONE_CONTINENT, rules);
		const int range = GC.getDefineINT("ADVANCED_START_SIGHT_RANGE");
		int points = 0;
		for (int i = 0; i < 6; i++)
		{
			const CvPlayer& player = GET_PLAYER((PlayerTypes)i);
			CHECK_EQUAL(0, player.getNumUnits());
			CHECK(player.getAdvancedStartPoints() > 0);
			points += player.getAdvancedStartPoints();
			const CvPlot* start = player.getStartingPlot();
			for (int j = 0; j < GC.getMap().numPlots(); j++)
			{
				const CvPlot* plot = GC.getMap().plotByIndex(j);
				if (plotDistance(plot->getX(), plot->getY(), start->getX(), start->getY()) <= range)
					CHECK(plot->isRevealed(player.getTeam(), false));
			}
		}
		playTurns(1);
		checkTotals("after an advanced start");
		int left = 0;
		for (int i = 0; i < 6; i++)
		{
			const CvPlayer& player = GET_PLAYER((PlayerTypes)i);
			CHECK(player.getNumCities() > 0);
			int loop;
			for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
				defenders += unit->canFight() && unit->getUnitInfo().getUnitAIType(UNITAI_CITY_DEFENSE);
			left += std::max(0, player.getAdvancedStartPoints());
		}
		if (getenv("SHOW_TURNS"))
			printf("%s: %d points, %d left, %d defenders\n", era, points, left, defenders);
		CHECK_EQUAL(0, left);
		playTurns(10);
		checkTotals("ten turns later");
	}
	CHECK(defenders > 4); // In the ancient era, the AI often spends everything on cities and gets its first unit later.
	CHECK_USUAL(defenders > 8);
}

// The higher the difficulty, the more points the AI gets. Its own handicap is always that of a Noble player.
TEST(the_ai_starts_with_more_points_on_higher_difficulties)
{
	const HandicapTypes noble = type<HandicapTypes>("HANDICAP_NOBLE");
	int before = 0;
	for (int i = 0; i < GC.getNumHandicapInfos(); i++)
	{
		const CvHandicapInfo& difficulty = GC.getHandicapInfo((HandicapTypes)i);
		TestEngine::GameRules rules;
		rules.handicap = difficulty.getType();
		rules.options.push_back(GAMEOPTION_ADVANCED_START);
		startGame("ERA_ANCIENT", 4, ONE_CONTINENT, rules);
		CvPlayer& ai = GET_PLAYER((PlayerTypes)1);
		CvPlayer& human = GET_PLAYER((PlayerTypes)2);
		GC.getInitCore().setHandicap((PlayerTypes)1, noble);
		GC.getInitCore().setHandicap((PlayerTypes)2, (HandicapTypes)i);
		GC.getInitCore().setSlotStatus((PlayerTypes)2, SS_TAKEN);
		CHECK(!ai.isHuman() && human.isHuman());
		ai.initFreeUnits();
		human.initFreeUnits();
		const int points = GC.getGame().getNumAdvancedStartPoints();
		CHECK(points > 0);
		CHECK_EQUAL(points * GC.getHandicapInfo(noble).getAdvancedStartPointsMod() / 100 * difficulty.getAIAdvancedStartPercent() / 100, ai.getAdvancedStartPoints());
		CHECK_EQUAL(points * difficulty.getAdvancedStartPointsMod() / 100, human.getAdvancedStartPoints());
		CHECK(ai.getAdvancedStartPoints() >= before);
		before = ai.getAdvancedStartPoints();
	}
	CHECK(before > GC.getGame().getNumAdvancedStartPoints());
}

// Nobody discovers a technology that was bought before the game begins. Ideologies still have to appear with Liberalism.
TEST(liberalism_from_an_advanced_start_enables_ideologies)
{
	TestEngine::GameRules rules;
	rules.options.push_back(GAMEOPTION_ADVANCED_START);
	startGame("ERA_RENAISSANCE", 5, ONE_CONTINENT, rules);
	const CvGame& game = GC.getGame();
	const TechTypes liberalism = type<TechTypes>("TECH_LIBERALISM");
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	CvPlayer& other = GET_PLAYER((PlayerTypes)1);
	const CvPlot* start = player.getStartingPlot();
	const auto trade = [&](TechTypes tech, bool buy) { player.doAdvancedStartAction(ADVANCEDSTARTACTION_TECH, start->getX(), start->getY(), tech, buy); };
	CHECK(!game.areIdeologiesEnabled());
	player.doAdvancedStartAction(ADVANCEDSTARTACTION_CITY, start->getX(), start->getY(), -1, true);
	CHECK_EQUAL(1, player.getNumCities());

	player.setAdvancedStartPoints(20000); // The normal points aren't enough, but everybody can choose more in a custom game.
	player.pushResearch(liberalism, true);
	while (player.getCurrentResearch() != NO_TECH)
	{
		const TechTypes next = player.getCurrentResearch();
		CHECK(!game.areIdeologiesEnabled());
		trade(next, true);
		if (!GET_TEAM(player.getTeam()).isHasTech(next))
			break;
	}
	CHECK(GET_TEAM(player.getTeam()).isHasTech(liberalism));
	CHECK(game.areIdeologiesEnabled());

	// It stays like that when somebody else discovers it later.
	GET_TEAM(other.getTeam()).setHasTech(liberalism, true, other.getID(), true, true);
	CHECK(game.areIdeologiesEnabled());
}

// Scenarios and maps from the World Builder give technologies to the teams in the same way, in any era.
TEST(liberalism_from_a_scenario_enables_ideologies)
{
	startGame("ERA_ANCIENT", 5);
	const TechTypes liberalism = type<TechTypes>("TECH_LIBERALISM");
	CHECK(!GC.getGame().areIdeologiesEnabled());
	for (int i = 2; i >= 1; i--)
	{
		GET_TEAM((TeamTypes)i).setHasTech(liberalism, true, NO_PLAYER, false, false);
		CHECK(GC.getGame().areIdeologiesEnabled());
		checkTotals("with Liberalism"); // Everybody is conservative and counts as that.
	}
	GET_TEAM((TeamTypes)2).setHasTech(liberalism, false, NO_PLAYER, false, false);
	CHECK(GC.getGame().areIdeologiesEnabled()); // One team still knows it.
}

// Until Liberalism is known, everybody is conservative. Then the civics that a player already has count immediately.
TEST(liberalism_changes_the_ideology_immediately)
{
	for (const bool discovered : {true, false})
	{
		startGame("ERA_RENAISSANCE", 5);
		playTurns(2);
		CvPlayer& player = GET_PLAYER((PlayerTypes)1);
		for (const char* civic : {"CIVIC_REPUBLIC", "CIVIC_REPRESENTATION", "CIVIC_CAPITALISM", "CIVIC_FREE_MARKET"})
			player.setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>(civic)).getCivicOptionType(), type<CivicTypes>(civic));
		CHECK(player.getIdeologyInfluence(IDEOLOGY_LIBERALISM) > player.getIdeologyInfluence(IDEOLOGY_CONSERVATISM));
		CHECK_EQUAL(IDEOLOGY_CONSERVATISM, player.getIdeology());
		GET_TEAM(player.getTeam()).setHasTech(type<TechTypes>("TECH_LIBERALISM"), true, player.getID(), discovered, discovered);
		CHECK_EQUAL(IDEOLOGY_LIBERALISM, player.getIdeology());
		checkTotals("with Liberalism"); // also how many players have which ideology
	}
}

// Everybody counts from the first turn on, also before somebody changes their ideology.
TEST(ideologies_are_counted_from_the_start_of_an_industrial_game)
{
	startGame("ERA_INDUSTRIAL", 1);
	CHECK(GC.getGame().areIdeologiesEnabled());
	checkTotals("at the start");
	CHECK(GC.getGame().getIdeologyCount(IDEOLOGY_CONSERVATISM) > 1);
}

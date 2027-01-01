#include "engine/WholeGame.h"

// After every big change, all totals must still be right, and the game must go on without errors.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM(player(i).getTeam()); }

static std::vector<CvCity*> cities(int i)
{
	std::vector<CvCity*> result;
	int loop;
	for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
		result.push_back(city);
	return result;
}

static void foundCity(int i, int x, int y)
{
	CvPlot* plot = GC.getMap().plot(x, y);
	if (plot->isPeak())
		plot->setPlotType(PLOT_LAND, true, true);
	const int before = player(i).getNumCities();
	player(i).found(x, y);
	CHECK_USUAL(player(i).getNumCities() == before + 1); // Elsewhere, another city can be too close.
}

static void start(const char* era = "ERA_MODERN", int seed = 6, MapKind mapKind = ONE_CONTINENT)
{
	startGame(era, seed, mapKind);
	playTurns(3);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet(player(j).getTeam(), false);
	// Something in the cities that can change hands
	for (int i = 0; i < 4; i++)
	{
		CvCity* capital = player(i).getCapitalCity();
		capital->setHasReligion((ReligionTypes)i, true, false);
		capital->setHasReligion((ReligionTypes)((i + 1) % GC.getNumReligionInfos()), true, false);
		GC.getGame().setHolyCity((ReligionTypes)i, capital, false);
		if (i < GC.getNumCorporationInfos())
			GC.getGame().setHeadquarters((CorporationTypes)i, capital, false);
		capital->setNumRealBuilding(type<BuildingTypes>("BUILDING_BARRACKS"), 1);
		capital->setNumRealBuilding(type<BuildingTypes>("BUILDING_WALLS"), 1);
	}
	checkTotals("before");
}

static void finish(const std::string& what)
{
	checkTotals("after " + what);
	playTurns(3);
	checkTotals("three turns after " + what);
}

TEST(conquered_cities)
{
	start();
	team(0).declareWar(player(1).getTeam(), true, WARPLAN_TOTAL);
	for (CvCity* city : cities(1))
		player(0).acquireCity(city, true, false, true);
	CHECK_EQUAL(0, player(1).getNumCities());
	player(1).killUnits(); // a settler could found a new city
	checkTotals("after conquering");
	CvCity* const back = cities(0).back();
	player(2).acquireCity(back, true, false, true);
	checkTotals("after losing a city again");
	playTurns(3);
	CHECK(!player(1).isAlive());
	checkTotals("after the end of a civilization");
}

TEST(traded_and_liberated_cities)
{
	start();
	player(1).acquireCity(cities(0).back(), false, true, true);
	checkTotals("after a trade");
	for (int i = 1; i < 4; i++)
		for (CvCity* city : cities(i))
			if (city->getLiberationPlayer(false) != NO_PLAYER)
				city->liberate(false);
	finish("liberating");
}

TEST(razed_and_disbanded_cities)
{
	start();
	foundCity(1, cities(1)[0]->getX(), cities(1)[0]->getY() + 3);
	player(2).acquireCity(cities(1).back(), true, false, true);
	player(2).raze(cities(2).back());
	checkTotals("after razing");
	foundCity(3, cities(3)[0]->getX(), cities(3)[0]->getY() + 3);
	player(3).disband(cities(3).back());
	finish("disbanding");
}

TEST(vassals)
{
	start();
	team(0).declareWar(player(1).getTeam(), true, WARPLAN_TOTAL);
	team(0).assignVassal(player(1).getTeam(), true);
	CHECK(team(1).isVassal(player(0).getTeam()));
	CHECK(!atWar(player(0).getTeam(), player(1).getTeam()));
	checkTotals("after a surrender");
	team(2).declareWar(player(0).getTeam(), true, WARPLAN_TOTAL);
	CHECK(atWar(player(2).getTeam(), player(1).getTeam()));
	playTurns(3);
	checkTotals("after the vassal's war");
	team(1).setVassal(player(0).getTeam(), false, true);
	CHECK(!team(1).isAVassal());
	finish("freeing the vassal");
}

TEST(permanent_alliance)
{
	start();
	team(0).setVassal(player(2).getTeam(), true, false);
	team(1).declareWar(player(3).getTeam(), true, WARPLAN_TOTAL);
	const TeamTypes joined = player(1).getTeam();
	team(0).addTeam(joined);
	CHECK_EQUAL((int)player(0).getTeam(), (int)player(1).getTeam());
	finish("an alliance");
}

TEST(colony)
{
	start("ERA_RENAISSANCE", 4, ISLANDS);
	for (int y : {4, 8})
		foundCity(0, 12, y);
	const CvArea* area = GC.getMap().plot(12, 4)->area();
	CHECK_EQUAL(2, area->getCitiesPerPlayer((PlayerTypes)0));
	checkTotals("after founding the colony");
	const int before = GC.getGame().countCivPlayersAlive();
	CHECK(player(0).canSplitEmpire());
	CvPlot* land = GC.getMap().plot(12, 4);
	land->setCulture((PlayerTypes)0, 500, true, true);
	land->getPlotCity()->setCultureTimes100((PlayerTypes)0, 1234, false, true);
	const int cultureOfCity = land->getPlotCity()->getCultureTimes100((PlayerTypes)0);
	CHECK(player(0).splitEmpire(area->getID()));
	CHECK_EQUAL(before + 1, GC.getGame().countCivPlayersAlive());
	// The colony knows everything that its mother country knows, and owns the culture of its land.
	const PlayerTypes colony = land->getOwner();
	CHECK(colony >= 4);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		CHECK_EQUAL(team(0).isHasTech((TechTypes)i), GET_TEAM(GET_PLAYER(colony).getTeam()).isHasTech((TechTypes)i));
	CHECK_EQUAL(0, land->getCulture((PlayerTypes)0));
	CHECK(land->getCulture(colony) >= 500);
	CHECK_EQUAL(cultureOfCity, land->getPlotCity()->getCultureTimes100(colony));
	CHECK(GET_PLAYER(colony).isGoldenAge());
	finish("the independence of a colony");
}

// With 32 civilizations, a colony gets the place of a dead one. Its first city has the same ID as the first city of the dead player.
TEST(colony_in_the_place_of_a_dead_player)
{
	startCrowdedGame("ERA_RENAISSANCE", 1, MAX_CIV_PLAYERS, ISLANDS);
	playTurns(3);
	for (int i = 1; i < MAX_CIV_PLAYERS; i++)
	{
		if (i == 2) // someone has to be left, or the game is over
			continue;
		for (CvCity* city : cities(i))
			player(i).disband(city);
		player(i).killUnits(); // a settler could found a new city
	}
	playTurns(1);
	CHECK_EQUAL(2, GC.getGame().countCivPlayersAlive());

	const CvArea* colony = NULL;
	for (int i = 0; i < GC.getMap().numPlots() && (colony == NULL || colony->getCitiesPerPlayer((PlayerTypes)0) < 2); i++)
	{
		const CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->area() == player(0).getCapitalCity()->area() || (colony != NULL && plot->area() != colony) || !player(0).canFound(plot->getX(), plot->getY()))
			continue;
		foundCity(0, plot->getX(), plot->getY());
		colony = plot->area();
	}
	CHECK(colony != NULL);
	CHECK(player(0).splitEmpire(colony->getID()));
	CHECK(player(1).isAlive());
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		const CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getWorkingCity() != NULL)
			CHECK(plot->getWorkingCity()->getCityPlotIndex(plot) != -1);
	}
	finish("the independence of a colony in the place of a dead player");
}

TEST(nukes)
{
	start();
	team(0).declareWar(player(1).getTeam(), true, WARPLAN_TOTAL);
	CvCity* home = player(0).getCapitalCity();
	CvCity* target = player(1).getCapitalCity();
	home->setNumRealBuilding(type<BuildingTypes>("BUILDING_MISSILE_SILO"), 1);
	const int population = target->getPopulation();
	target->setPopulation(12);
	for (int i = 0; i < 3; i++)
	{
		CvUnit* nuke = player(0).initUnit(type<UnitTypes>("UNIT_ICBM"), home->getX(), home->getY());
		CHECK(nuke->nuke(target->getX(), target->getY()));
		nuke->getGroup()->doDelayedDeath();
		checkTotals("after a nuke");
	}
	CHECK(target->getPopulation() < 12);
	finish("nukes");
}

TEST(resolutions)
{
	for (int vote = 0; vote < GC.getNumVoteInfos(); vote++)
	{
		start("ERA_MODERN", vote + 1);
		const CvVoteInfo& info = GC.getVoteInfo((VoteTypes)vote);
		for (int source = 0; source < GC.getNumVoteSourceInfos(); source++)
		{
			if (!info.isVoteSourceType(source))
				continue;
			GC.getGame().setVoteSourceReligion((VoteSourceTypes)source, (ReligionTypes)0);
			for (int i = 0; i < 4; i++)
				player(i).setLoyalMember((VoteSourceTypes)source, true);
			VoteTriggeredData data;
			data.iId = 0;
			data.eVoteSource = (VoteSourceTypes)source;
			data.kVoteOption.eVote = (VoteTypes)vote;
			data.kVoteOption.ePlayer = (PlayerTypes)1;
			data.kVoteOption.iCityId = cities(1)[0]->getID();
			data.kVoteOption.eOtherPlayer = (PlayerTypes)2;
			GC.getGame().setVoteOutcome(data, PLAYER_VOTE_YES);
			finish(info.getType());
			break;
		}
	}
}

// The AI counts how many players started in an area before it settles there. A colony didn't start anywhere, and the dead player is forgotten.
TEST(areas_forget_the_start_of_a_dead_player_whose_place_is_taken)
{
	start();
	const CvPlot* home = player(1).getStartingPlot();
	CHECK(home != NULL);
	const int starts = home->area()->getNumStartingPlots();
	for (CvCity* city : cities(1))
		player(1).disband(city);
	player(1).killUnits();
	playTurns(1);
	CHECK(!player(1).isAlive());
	CHECK_EQUAL(starts, home->area()->getNumStartingPlots());
	GC.getGame().addPlayer((PlayerTypes)1, player(1).getLeaderType(), player(1).getCivilizationType());
	CHECK(player(1).getStartingPlot() == NULL);
	CHECK_EQUAL(starts - 1, home->area()->getNumStartingPlots());
	checkTotals("a new player in the place of a dead one"); // also the trade networks
}

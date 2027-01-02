#include "engine/HumanPlayer.h"
#include "CvCityAI.h"

// Orders that units hardly ever get in whole games

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static void start(const char* era, int seed, MapKind map = ONE_CONTINENT)
{
	startGame(era, seed, map);
	playTurns(3);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
}

// A new city on free land. byTheSea: next to the ocean
static CvCity* foundCity(int id, bool byTheSea = false)
{
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getNumUnits() > 0 || (plot->isOwned() && plot->getOwner() != id) || !player(id).canFound(plot->getX(), plot->getY()))
			continue;
		if (byTheSea && !plot->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			continue;
		player(id).found(plot->getX(), plot->getY());
		return plot->getPlotCity();
	}
	return NULL;
}

TEST(spreading_a_corporation)
{
	start("ERA_MODERN", 3);
	CvCity* home = player(0).getCapitalCity();
	CvCity* target = foundCity(0);
	CHECK(target != NULL);
	int tried = 0, spread = 0;
	for (int i = 0; i < GC.getNumCorporationInfos(); i++)
	{
		const CorporationTypes corporation = (CorporationTypes)i;
		UnitTypes executive = NO_UNIT;
		for (int u = 0; u < GC.getNumUnitInfos(); u++)
			if (GC.getUnitInfo((UnitTypes)u).getCorporationSpreads(corporation) > 0)
				executive = (UnitTypes)u;
		if (executive == NO_UNIT)
			continue;
		if (!GC.getGame().isCorporationFounded(corporation))
			home->setHeadquarters(corporation);
		for (int b = 0; b < GC.getNUM_CORPORATION_PREREQ_BONUSES(); b++)
			if (GC.getCorporationInfo(corporation).getPrereqBonus(b) != NO_BONUS)
				target->changeNumBonuses((BonusTypes)GC.getCorporationInfo(corporation).getPrereqBonus(b), 1);
		for (int attempt = 0; attempt < 20 && !target->isHasCorporation(corporation); attempt++)
		{
			CvUnit* unit = player(0).initUnit(executive, target->getX(), target->getY());
			const int units = player(0).getNumUnits();
			if (!unit->canSpreadCorporation(unit->plot(), corporation))
			{
				CHECK(!unit->spreadCorporation(corporation));
				unit->kill(false);
				break;
			}
			tried++;
			CHECK(unit->spreadCorporation(corporation));
			unit->getGroup()->doDelayedDeath();
			CHECK_EQUAL(units - 1, player(0).getNumUnits());
		}
		spread += target->isHasCorporation(corporation);
	}
	CHECK(tried > 0);
	CHECK(spread > 0);
	checkTotals("after spreading corporations");
}

TEST(airlifts)
{
	start("ERA_MODERN", 6);
	CvCity* from = player(0).getCapitalCity();
	CvCity* to = foundCity(0);
	CHECK(to != NULL);
	const UnitTypes infantry = type<UnitTypes>("UNIT_INFANTRY");
	CvUnit* unit = player(0).initUnit(infantry, from->getX(), from->getY());
	if (from->getMaxAirlift() == 0)
	{
		CHECK(!unit->airlift(to->getX(), to->getY()));
		from->setNumRealBuilding(type<BuildingTypes>("BUILDING_AIRPORT"), 1);
	}
	CHECK(unit->airlift(to->getX(), to->getY()));
	CHECK(unit->plot() == to->plot());
	CHECK(!unit->canMove());
	CHECK_EQUAL(1, from->getCurrAirlift());
	// Only as many units as the airport allows, and only one to a city without an airport
	for (int i = 0; i < 10; i++)
	{
		CvUnit* next = player(0).initUnit(infantry, from->getX(), from->getY());
		const bool possible = from->getCurrAirlift() < from->getMaxAirlift() && !to->isAirliftTargeted();
		CHECK_EQUAL(possible, next->airlift(to->getX(), to->getY()));
	}
	from->doTurn();
	to->doTurn();
	CHECK_EQUAL(0, from->getCurrAirlift());
	// Automated workers go on with their work where they have landed.
	HumanPlayer human(1);
	CvUnit* worker = player(0).initUnit(type<UnitTypes>("UNIT_WORKER"), from->getX(), from->getY(), UNITAI_WORKER);
	worker->getGroup()->setAutomateType(AUTOMATE_BUILD);
	CHECK(worker->airlift(to->getX(), to->getY()));
	CHECK_EQUAL((int)AUTOMATE_BUILD, (int)worker->getGroup()->getAutomateType());
	from->doTurn();
	to->doTurn();
	CHECK(!to->isAirliftTargeted());
	checkTotals("after airlifts");
}

TEST(great_spies_infiltrate_cities)
{
	start("ERA_RENAISSANCE", 4);
	const UnitTypes spy = type<UnitTypes>("UNIT_GREAT_SPY");
	CvCity* own = player(0).getCapitalCity();
	CvCity* foreign = player(1).getCapitalCity();
	CvUnit* unit = player(0).initUnit(spy, own->getX(), own->getY());
	CHECK(!unit->infiltrate());
	unit->setXY(foreign->getX(), foreign->getY());
	const int points = unit->getEspionagePoints(NULL), before = team(0).getEspionagePointsAgainstTeam((TeamTypes)1), ever = team(0).getEspionagePointsEver();
	CHECK(points > 0);
	CHECK(unit->infiltrate());
	CHECK_EQUAL(before + points, team(0).getEspionagePointsAgainstTeam((TeamTypes)1));
	CHECK_EQUAL(ever + points, team(0).getEspionagePointsEver());
	unit->getGroup()->doDelayedDeath();
	checkTotals("after an infiltration");
}

TEST(blockades_bring_gold)
{
	int robbed = 0;
	for (int seed = 1; seed <= 6; seed++)
	{
		start("ERA_RENAISSANCE", seed, ISLANDS);
		team(0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
		for (int c = 0; c < 3; c++)
		{
			CvCity* city = foundCity(1, true);
			if (!city)
				break;
			CvPlot* sea = NULL;
			for (int i = 0; i < NUM_DIRECTION_TYPES; i++)
			{
				CvPlot* plot = plotDirection(city->getX(), city->getY(), (DirectionTypes)i);
				if (plot && plot->isWater() && !plot->isLake() && plot->getNumUnits() == 0)
					sea = plot;
			}
			if (!sea)
				continue;
			city->plot()->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
			CvUnit* ship = player(0).initUnit(type<UnitTypes>("UNIT_PRIVATEER"), sea->getX(), sea->getY());
			const int gold = player(0).getGold();
			ship->collectBlockadeGold();
			CHECK(player(0).getGold() >= gold);
			CHECK_EQUAL(player(0).getGold() > gold, city->isPlundered());
			robbed += city->isPlundered();
			// A city is only robbed once per turn.
			const int after = player(0).getGold();
			const bool plundered = city->isPlundered();
			ship->collectBlockadeGold();
			if (plundered)
				CHECK_EQUAL(after, player(0).getGold());
		}
		checkTotals("after blockades");
	}
	CHECK(robbed > 0);
}

// A city is given to the player whose capital is near.
TEST(liberated_cities_go_to_a_neighbour)
{
	int checked = 0;
	for (int seed = 1; seed <= 2; seed++)
	{
		start("ERA_MEDIEVAL", seed);
		for (int i = 0; i < GC.getMap().numPlots(); i++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			if (plot->getNumUnits() > 0 || plot->isOwned() || !player(0).canFound(plot->getX(), plot->getY()))
				continue;
			int distances[4], nearest = 0;
			for (int p = 0; p < 4; p++)
			{
				const CvPlot* capital = player(p).getCapitalCity()->plot();
				distances[p] = plotDistance(plot->getX(), plot->getY(), capital->getX(), capital->getY()) * (capital->area() == plot->area() ? 1 : 2);
				if (distances[p] < distances[nearest])
					nearest = p;
			}
			// The owner counts more, and so does whoever has culture on the plot.
			bool clear = nearest != 0 && 3 * distances[nearest] < distances[0];
			for (int p = 1; p < 4; p++)
				clear = clear && (p == nearest || 2 * distances[nearest] < distances[p]);
			if (!clear)
				continue;
			player(0).found(plot->getX(), plot->getY());
			CvCity* city = plot->getPlotCity();
			for (int p = 1; p < 4; p++)
				city->setCultureTimes100((PlayerTypes)p, 5000, false, false);
			CHECK_EQUAL(nearest, (int)city->getLiberationPlayer(false));
			checked++;
			city->kill(false);
		}
	}
	CHECK(checked > 0);
}

struct Airlifts : CvUnitAI
{
	static bool guard(CvUnit* unit) { return (static_cast<CvUnitAI*>(unit)->*&Airlifts::AI_guardCityAirlift)(); }
	static bool attack(CvUnit* unit) { return (static_cast<CvUnitAI*>(unit)->*&Airlifts::AI_offensiveAirlift)(); }
	static bool improve(CvUnit* unit) { return (static_cast<CvUnitAI*>(unit)->*&Airlifts::AI_nextCityToImproveAirlift)(); }
};

// Without an airport, the AI has to go on foot. With one, it sends help to where it's needed.
TEST(the_ai_uses_airports)
{
	start("ERA_MODERN", 6, ISLANDS);
	CvCity* home = player(1).getCapitalCity();
	CvPlot* site = NULL; // the free place on another island with the most land to improve
	int mostLand = -1;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->area() == home->area() || plot->getNumUnits() > 0 || plot->isOwned() || !player(1).canFound(plot->getX(), plot->getY()))
			continue;
		int land = 0;
		for (int j = 0; j < NUM_CITY_PLOTS; j++)
		{
			const CvPlot* near = plotCity(plot->getX(), plot->getY(), j);
			land += near && near->area() == plot->area() && !near->isPeak();
		}
		if (land > mostLand)
		{
			mostLand = land;
			site = plot;
		}
	}
	CHECK(site != NULL);
	player(1).found(site->getX(), site->getY());
	CvCity* colony = site->getPlotCity();
	CHECK(colony != NULL);
	home->setNumRealBuilding(type<BuildingTypes>("BUILDING_AIRPORT"), 0);
	const auto unit = [&](const char* name, UnitAITypes role) { return player(1).initUnit(type<UnitTypes>(name), home->getX(), home->getY(), role); };

	player(1).setTurnActive(true, false); // Orders wait for the turn of the player.

	// Only the colony is without any guard.
	for (int i = 0; i < 6; i++)
		unit("UNIT_INFANTRY", UNITAI_CITY_DEFENSE);
	int loop;
	for (CvCity* city = player(1).firstCity(&loop); city; city = player(1).nextCity(&loop))
		if (city != colony && city != home)
			for (int i = 0; i < 4; i++)
				player(1).initUnit(type<UnitTypes>("UNIT_INFANTRY"), city->getX(), city->getY(), UNITAI_CITY_DEFENSE);
	CvUnit* guard = unit("UNIT_INFANTRY", UNITAI_CITY_DEFENSE);
	CHECK(!Airlifts::guard(guard));
	home->setNumRealBuilding(type<BuildingTypes>("BUILDING_AIRPORT"), 1);
	CHECK(Airlifts::guard(guard));
	CHECK(guard->plot() == colony->plot());

	home->setCurrAirlift(0);
	colony->setAirliftTargeted(false);
	for (CvCity* city = player(1).firstCity(&loop); city; city = player(1).nextCity(&loop))
		static_cast<CvCityAI*>(city)->AI_updateBestBuild();
	CvUnit* worker = unit("UNIT_WORKER", UNITAI_WORKER);
	CHECK(colony->AI_totalBestBuildValue(colony->area()) > 0);
	CHECK(Airlifts::improve(worker));
	CHECK(worker->plot() != home->plot());
	CHECK(worker->plot()->getPlotCity() != NULL);

	// Attackers only fly to where there's a city to conquer and a war on land.
	home->setCurrAirlift(0);
	for (CvCity* city = player(1).firstCity(&loop); city; city = player(1).nextCity(&loop))
		city->setAirliftTargeted(false);
	CvUnit* attacker = unit("UNIT_INFANTRY", UNITAI_ATTACK);
	home->area()->setTargetCity((PlayerTypes)1, NULL);
	colony->area()->setTargetCity((PlayerTypes)1, NULL);
	CHECK(!Airlifts::attack(attacker));
	CvCity* enemy = NULL;
	for (int i = 0; i < GC.getMap().numPlots() && !enemy; i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->area() == colony->area() && plot->getNumUnits() == 0 && player(2).canFound(plot->getX(), plot->getY()))
		{
			player(2).found(plot->getX(), plot->getY());
			enemy = plot->getPlotCity();
		}
	}
	CHECK_USUAL(enemy != NULL);
	if (!enemy)
	{
		player(1).setTurnActive(false, false);
		return;
	}
	team(1).declareWar((TeamTypes)2, true, WARPLAN_TOTAL);
	colony->area()->setAreaAIType((TeamTypes)1, AREAAI_OFFENSIVE);
	colony->area()->setTargetCity((PlayerTypes)1, enemy);
	CHECK(Airlifts::attack(attacker));
	CHECK(attacker->plot() == colony->plot());
	player(1).setTurnActive(false, false);
	checkTotals("airlifts of the AI");
}

// Units on an island without cities wait at the coast until a ship fetches them.
TEST(ships_rescue_stranded_units)
{
	start("ERA_RENAISSANCE", 1, ISLANDS);
	const int ocean = GC.getMIN_WATER_SIZE_FOR_OCEAN();
	const CvArea* land = player(1).getCapitalCity()->area();
	CvCity* port = NULL;
	const CvPlot* island = NULL;
	CvMap& map = GC.getMap();
	for (int i = 0; i < map.numPlots() && !port; i++)
	{
		CvPlot* plot = map.plotByIndex(i);
		if (plot->area() == land && plot->isCoastalLand(ocean) && plot->getNumUnits() == 0 && player(1).canFound(plot->getX(), plot->getY()))
		{
			player(1).found(plot->getX(), plot->getY());
			port = plot->getPlotCity();
		}
	}
	CHECK_USUAL(port != NULL);
	if (!port)
		return;
	const auto distance = [&](const CvPlot* plot) { return plotDistance(plot->getX(), plot->getY(), port->getX(), port->getY()); };
	for (int i = 0; i < map.numPlots(); i++)
	{
		const CvPlot* plot = map.plotByIndex(i);
		if (!plot->isWater() && !plot->isImpassable() && plot->area() != land && plot->area()->getNumCities() == 0 && plot->isCoastalLand(ocean) && plot->getNumUnits() == 0)
			if (!island || distance(plot) < distance(island))
				island = plot;
	}
	CHECK_USUAL(island != NULL);
	if (!island)
		return;
	for (int i = 0; i < 2; i++)
		player(1).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), port->getX(), port->getY(), UNITAI_CITY_DEFENSE);
	std::vector<IDInfo> stranded;
	for (const UnitAITypes role : {UNITAI_ATTACK, UNITAI_COUNTER, UNITAI_WORKER})
		stranded.push_back(player(1).initUnit(type<UnitTypes>(role == UNITAI_WORKER ? "UNIT_WORKER" : "UNIT_MUSKETMAN"), island->getX(), island->getY(), role)->getIDInfo());
	player(1).initUnit(type<UnitTypes>("UNIT_GALLEON"), port->getX(), port->getY(), UNITAI_SETTLER_SEA);
	player(1).initUnit(type<UnitTypes>("UNIT_GALLEON"), port->getX(), port->getY(), UNITAI_ASSAULT_SEA);
	size_t waited = 0, home = 0;
	for (int turn = 0; turn < 25 && home < stranded.size(); turn++)
	{
		playTurns(1);
		home = 0;
		for (const IDInfo& id : stranded)
			if (const CvUnit* unit = getUnit(id))
			{
				waited += turn == 0 && unit->getGroup()->isStranded();
				home += unit->area() == land;
			}
	}
	CHECK_USUAL(waited == stranded.size());
	CHECK_USUAL(home == stranded.size());
	checkTotals("a rescue");
}

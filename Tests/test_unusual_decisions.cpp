#include "engine/WholeGame.h"

// Decisions of the AI that hardly ever come up in the other tests.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM(player(i).getTeam()); }

struct UnitAccess : CvUnitAI
{
	static bool heal(CvUnit* unit) { return (static_cast<CvUnitAI*>(unit)->*&UnitAccess::AI_heal)(0, MAX_INT); }
};

struct CityAccess : CvCityAI
{
	static int pirateValue(CvCity* city) { return (static_cast<CvCityAI*>(city)->*&CityAccess::AI_pirateValue)(); }
};

static void twoPlayers(const char* civilization, const char* era = "ERA_ANCIENT")
{
	TestEngine::newGame({"CIVILIZATION_ZULU", civilization, "CIVILIZATION_INCA"}, era);
	player(0).initCity(4, 4, true, true);
	player(1).initCity(7, 7, true, true);
	player(2).initCity(15, 15, true, true);
	for (int i = 0; i < 3; i++)
		for (int j = i + 1; j < 3; j++)
			team(i).meet(player(j).getTeam(), false);
}

static void createArmy(int owner, int units)
{
	const CvPlot* home = player(owner).getCapitalCity()->plot();
	for (int i = 0; i < units; i++)
		player(owner).initUnit(type<UnitTypes>("UNIT_AXEMAN"), home->getX(), home->getY());
}

static bool staysVassal(TradeableItems kind)
{
	TradeData item;
	setTradeItem(&item, kind);
	CLinkList<TradeData> ours, theirs;
	ours.insertAtEnd(item);
	return player(1).AI_considerOffer((PlayerTypes)0, &theirs, &ours, -1);
}

TEST(strong_vassals_want_to_be_free)
{
	twoPlayers("CIVILIZATION_CHINA");
	for (int i : {0, 2})
		player(i).getCapitalCity()->setPopulation(10); // A vassal with a third of the world's people would hope for a victory.
	createArmy(0, 20);
	team(0).assignVassal(player(1).getTeam(), false);
	CHECK(team(1).isVassal(player(0).getTeam()));
	CHECK(staysVassal(TRADE_VASSAL));
	CHECK(staysVassal(TRADE_SURRENDER));
	createArmy(1, 100);
	CHECK(!staysVassal(TRADE_VASSAL));
	CHECK(!staysVassal(TRADE_SURRENDER));
}

TEST(only_strong_players_go_to_war_over_a_refused_demand)
{
	twoPlayers("CIVILIZATION_CHINA");
	const auto countWars = [] {
		int wars = 0;
		for (int i = 0; i < 300; i++)
			wars += player(1).AI_demandRebukedWar((PlayerTypes)0);
		return wars;
	};
	GC.getInitCore().setLeader((PlayerTypes)1, type<LeaderHeadTypes>("LEADER_MONTEZUMA"));
	CHECK(GC.getLeaderHeadInfo(player(1).getPersonalityType()).getDemandRebukedWarProb() > 0);
	createArmy(0, 20);
	CHECK_EQUAL(0, countWars());
	createArmy(1, 100);
	const int wars = countWars();
	CHECK(wars > 0);
	CHECK(wars < 300);
}

TEST(liberals_value_defensive_pacts_more)
{
	twoPlayers("CIVILIZATION_CHINA", "ERA_MODERN");
	createArmy(0, 20);
	createArmy(1, 20);
	const int before = team(1).AI_defensivePactTradeVal(player(0).getTeam());
	CHECK(before > 0);
	team(1).setHasTech((TechTypes)GC.getIdeologyInfo(IDEOLOGY_LIBERALISM).getTechPrereq(), true, (PlayerTypes)1, false, false);
	player(1).changeIdeologyInfluence(IDEOLOGY_LIBERALISM, 1000);
	player(1).updateIdeology();
	CHECK_EQUAL(IDEOLOGY_LIBERALISM, player(1).getIdeology());
	CHECK(team(1).AI_defensivePactTradeVal(player(0).getTeam()) >= 2 * before - 1);
}

TEST(a_wounded_mongol_pillages_instead_of_resting)
{
	for (const char* civilization : {"CIVILIZATION_MONGOL", "CIVILIZATION_CHINA"})
	{
		twoPlayers(civilization);
		team(1).declareWar(player(0).getTeam(), false, NO_WARPLAN);
		CvPlot* farm = GC.getMap().plot(4, 5);
		CHECK_EQUAL(0, (int)farm->getOwner());
		farm->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
		CvUnit* unit = player(1).initUnit(type<UnitTypes>("UNIT_AXEMAN"), 4, 5, UNITAI_PILLAGE);
		CHECK(!UnitAccess::heal(unit)); // healthy
		unit->setDamage(50);
		const bool mongol = !strcmp(civilization, "CIVILIZATION_MONGOL");
		player(1).setTurnActive(true, false);
		CHECK_EQUAL(mongol, UnitAccess::heal(unit));
		CHECK_EQUAL(mongol, farm->getImprovementType() == NO_IMPROVEMENT);
		CHECK_EQUAL(mongol, unit->getDamage() < 50);
	}
}

// Player 0 lives in the south, player 1 has a city at the coast.
static void vikingsAtTheCoast(const char* civilization)
{
	TestEngine::newGame({"CIVILIZATION_ZULU", civilization, "CIVILIZATION_PERSIA", "CIVILIZATION_INCA"}, "ERA_MEDIEVAL");
	CvMap& map = GC.getMap();
	for (int x = 0; x < map.getGridWidth(); x++)
		for (int y = 8; y < map.getGridHeight(); y++)
			map.plot(x, y)->setPlotType(PLOT_OCEAN, false, false);
	for (int x = 0; x < map.getGridWidth(); x++)
		map.plot(x, 8)->setTerrainType(type<TerrainTypes>("TERRAIN_COAST"), false, false);
	map.recalculateAreas();
	player(0).initCity(4, 7, true, true);
	player(1).initCity(13, 7, true, true);
	player(2).initCity(1, 1, true, true); // not at the coast
	player(3).initCity(18, 1, true, true);
	for (int i : {0, 2, 3})
		team(1).meet(player(i).getTeam(), false);
	const TechTypes guilds = type<TechTypes>("TECH_GUILDS");
	for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
		if (tech == guilds || GC.getTechInfo((TechTypes)tech).getEra() < type<EraTypes>("ERA_MEDIEVAL"))
			team(1).setHasTech((TechTypes)tech, true, (PlayerTypes)1, false, false);
}

TEST(what_ships_can_not_raid)
{
	vikingsAtTheCoast("CIVILIZATION_VIKING");
	CvPlot* farm = GC.getMap().plot(5, 7);
	CHECK_EQUAL(0, (int)farm->getOwner());
	farm->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
	CvUnit* ship = player(1).initUnit(type<UnitTypes>("UNIT_PIRATE"), 5, 8);
	const auto canRaid = [&](int x, int y) { return ship->canCoastalRaidAt(ship->plot(), x, y); };
	CHECK(canRaid(5, 7));
	CHECK(!canRaid(4, 7)); // a city
	CHECK(!canRaid(6, 8)); // water
	CHECK(!canRaid(6, 7)); // nothing there
	CHECK(!canRaid(5, 6)); // too far away
	CHECK(!canRaid(-5, -5)); // outside of the map
	CHECK(!ship->canCoastalRaidAt(GC.getMap().plot(5, 18), 5, 17)); // can't be seen

	ship->setMadeAttack(true);
	CHECK(!canRaid(5, 7));
	ship->setMadeAttack(false);
	ship->setMoves(ship->maxMoves());
	CHECK(!canRaid(5, 7));
	ship->setMoves(0);
	CHECK(canRaid(5, 7));

	CHECK(!player(1).initUnit(type<UnitTypes>("UNIT_GALLEY"), 5, 8)->canCoastalRaid()); // everybody sees whose ship it is
	CHECK(!player(1).initUnit(type<UnitTypes>("UNIT_AXEMAN"), 13, 7)->canCoastalRaid());
}

// The AI used to count itself as a rival that it can't rob.
TEST(pirates_are_worth_it_if_the_others_have_weaker_ships)
{
	vikingsAtTheCoast("CIVILIZATION_VIKING");
	CvCity* city = player(1).getCapitalCity();
	CHECK_EQUAL(100, CityAccess::pirateValue(city));
	player(0).setBestUnitPower(DOMAIN_SEA, 1000);
	CHECK_EQUAL(0, CityAccess::pirateValue(city));
	player(2).initCity(8, 7, true, true);
	CHECK_EQUAL(50, CityAccess::pirateValue(city));
}

// The unique power is worth it even if most rivals are strong.
static int countPirates(const char* civilization)
{
	int pirates = 0;
	for (int seed = 1; seed <= 20; seed++)
	{
		vikingsAtTheCoast(civilization);
		CvCity* city = player(1).getCapitalCity();
		city->setPopulation(6);
		player(2).initCity(8, 7, true, true);
		player(3).initCity(17, 7, true, true);
		for (int i : {2, 3}) // Only one of three rivals has weaker ships.
			player(i).setBestUnitPower(DOMAIN_SEA, 1000);
		for (int i = 0; i < 4; i++)
			player(1).initUnit(type<UnitTypes>("UNIT_LONGBOWMAN"), 13, 7, UNITAI_CITY_DEFENSE);
		for (int i = 0; i < 3; i++)
			player(1).initUnit(type<UnitTypes>("UNIT_WORKER"), 13, 7, UNITAI_WORKER);
		for (int i = 0; i < 16; i++) // Cities complete their army first.
			player(1).initUnit(type<UnitTypes>("UNIT_AXEMAN"), 13, 7, i % 4 ? UNITAI_ATTACK : UNITAI_ATTACK_CITY);
		player(1).changeGoldPerTurnByPlayer((PlayerTypes)0, 50);
		player(1).AI_updateAvailableIncome();
		CHECK(!player(1).AI_isFinancialTrouble());
		for (const UnitAITypes task : {UNITAI_SETTLER_SEA, UNITAI_EXPLORE_SEA, UNITAI_ESCORT_SEA, UNITAI_WORKER_SEA})
			player(1).initUnit(type<UnitTypes>("UNIT_GALLEY"), 13, 7, task);
		player(1).changeBaseFreeUnits(100);
		player(1).changeBaseFreeMilitaryUnits(100);
		team(1).AI_updateAreaStragies();
		GC.getGame().getSorenRand().reseed(seed);
		static_cast<CvCityAI*>(city)->AI_chooseProduction();
		pirates += city->isProductionUnit() && city->getProductionUnitAI() == UNITAI_PIRATE_SEA;
	}
	return pirates;
}

TEST(vikings_build_pirates_even_with_strong_rivals)
{
	const int vikings = countPirates("CIVILIZATION_VIKING"), others = countPirates("CIVILIZATION_CHINA");
	CHECK(vikings > 4);
	CHECK_EQUAL(0, others);
}

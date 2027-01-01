#include "Testing.h"

// Promises of the unique powers about trade, wonders, votes, governments, colonies and combat.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }
static CvPlot* at(int x, int y) { return GC.getMap().plot(x, y); }

static CvCity* found(int owner, int x, int y)
{
	player(owner).found(x, y);
	CHECK(at(x, y)->isCity());
	return at(x, y)->getPlotCity();
}

static void learn(int i, const char* tech) { team(i).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)i, false, false); }

// An ocean divides the map. The first civilization lives in the south, the second one in the south or in the north.
static CvCity* start(const char* civilization, bool overseas = false, const char* era = "ERA_ANCIENT")
{
	TestEngine::newGame({civilization, "CIVILIZATION_ETHIOPIA"}, era, 24);
	for (int x = 0; x < GC.getMap().getGridWidth(); x++)
		for (int y = 10; y <= 12; y++)
			at(x, y)->setPlotType(PLOT_OCEAN, false, false);
	GC.getMap().recalculateAreas();
	found(0, 5, 5);
	found(1, 16, overseas ? 17 : 5);
	team(0).meet((TeamTypes)1, false);
	return player(0).getCapitalCity();
}

static void adopt(int owner, const char* option, const char* civic) { player(owner).setCivics(type<CivicOptionTypes>(option), type<CivicTypes>(civic)); }

static void adoptReligion(int owner, const char* religion)
{
	adopt(owner, "CIVICOPTION_RELIGION", "CIVIC_ORGANIZED_RELIGION");
	player(owner).getCapitalCity()->setHasReligion(type<ReligionTypes>(religion), true, false, false);
	player(owner).setLastStateReligion(type<ReligionTypes>(religion));
	CHECK_EQUAL(type<ReligionTypes>(religion), player(owner).getStateReligion());
}

TEST(america_builds_world_wonders_and_sends_executives_faster)
{
	CvCity* city = start("CIVILIZATION_AMERICA", false, "ERA_RENAISSANCE");
	adopt(0, "CIVICOPTION_GOVERNMENT", "CIVIC_DYNASTICISM"); // Autocracy also gets stronger in a new era.
	player(0).setCurrentEra(ERA_RENAISSANCE);
	std::vector<int> buildings, units;
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
		buildings.push_back(city->getProductionModifier((BuildingTypes)i));
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
		units.push_back(city->getProductionModifier((UnitTypes)i));
	player(0).setCurrentEra(ERA_INDUSTRIAL);
	int wonders = 0, executives = 0;
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
	{
		const bool wonder = isWorldWonderClass((BuildingClassTypes)GC.getBuildingInfo((BuildingTypes)i).getBuildingClassType());
		wonders += wonder;
		if (city->getProductionModifier((BuildingTypes)i) != buildings[i] + (wonder ? 100 : 0))
			failTest(__FILE__, __LINE__, std::string(GC.getBuildingInfo((BuildingTypes)i).getType()) + ": " + std::to_string(buildings[i]) + " -> " + std::to_string(city->getProductionModifier((BuildingTypes)i)));
	}
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
	{
		const int gain = city->getProductionModifier((UnitTypes)i) - units[i];
		const bool executive = std::string(GC.getUnitInfo((UnitTypes)i).getType()).find("UNIT_EXECUTIVE_") == 0;
		executives += gain == 100;
		CHECK(gain == 0 || (gain == 100 && executive));
	}
	CHECK(wonders > 10);
	CHECK_EQUAL(8, executives); // not for the three old trading companies
}

TEST(america_trades_with_cities_of_its_corporations)
{
	CvCity* city = start("CIVILIZATION_AMERICA");
	player(0).setCurrentEra(ERA_INDUSTRIAL);
	CvCity* second = found(0, 5, 8);
	CvCity* foreign = player(1).getCapitalCity();
	const char* corporations[] = {"CORPORATION_7", "CORPORATION_6"}; // which don't compete
	const int before = city->totalTradeModifier(foreign), domestic = city->totalTradeModifier(second);
	for (const char* name : corporations)
	{
		const CorporationTypes corporation = type<CorporationTypes>(name);
		for (int i = 0; i < GC.getNUM_CORPORATION_PREREQ_BONUSES(); i++)
			if (GC.getCorporationInfo(corporation).getPrereqBonus(i) != NO_BONUS)
				for (CvCity* user : {foreign, second})
					user->changeFreeBonus((BonusTypes)GC.getCorporationInfo(corporation).getPrereqBonus(i), 1);
		foreign->setHasCorporation(corporation, true, false, false);
		second->setHasCorporation(corporation, true, false, false);
		CHECK(foreign->isActiveCorporation(corporation));
	}
	const int others = city->totalTradeModifier(foreign);
	CHECK_EQUAL(before, others);
	for (const char* name : corporations)
	{
		GC.getGame().setHeadquarters(type<CorporationTypes>(name), city, false);
		CHECK_EQUAL(before + 600, city->totalTradeModifier(foreign)); // once, not for each corporation
	}
	CHECK_EQUAL(domestic, city->totalTradeModifier(second));
}

TEST(english_admirals_and_former_colonies)
{
	CvCity* city = start("CIVILIZATION_ENGLAND", true);
	CvUnit* ship = player(0).initUnit(type<UnitTypes>("UNIT_GALLEY"), 5, 0);
	CvUnit* warrior = player(0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 5, 5);
	int gained[2];
	for (int i = 0; i < 2; i++)
	{
		const int before = player(0).getCombatExperience();
		(i ? ship : warrior)->changeExperience(2, -1, true, false, true);
		gained[i] = player(0).getCombatExperience() - before;
	}
	CHECK_EQUAL(gained[0] + 4, gained[1]);

	CvCity* foreign = player(1).getCapitalCity();
	CHECK(city->area() != foreign->area());
	const int asStranger = city->totalTradeModifier(foreign);
	player(0).setCurrentEra(ERA_INDUSTRIAL);
	CHECK_EQUAL(asStranger, city->totalTradeModifier(foreign));

	start("CIVILIZATION_ENGLAND", true);
	city = player(0).getCapitalCity();
	foreign = player(1).getCapitalCity();
	team(1).setVassal((TeamTypes)0, true, false);
	const int asVassal = city->totalTradeModifier(foreign);
	player(0).setCurrentEra(ERA_INDUSTRIAL);
	CHECK_EQUAL(asVassal + 400, city->totalTradeModifier(foreign));
}

TEST(portugal_trades_overseas)
{
	CvCity* city = start("CIVILIZATION_PORTUGAL", true);
	CvCity* second = found(0, 5, 8);
	const int overseas = city->totalTradeModifier(player(1).getCapitalCity()), home = city->totalTradeModifier(second);
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(overseas + 200, city->totalTradeModifier(player(1).getCapitalCity()));
	CHECK_EQUAL(home, city->totalTradeModifier(second));
}

TEST(greek_governments_bring_four_great_people)
{
	start("CIVILIZATION_GREECE");
	const struct { const char *civic, *unit; } governments[] = {
		{"CIVIC_AUTOCRACY", "UNIT_GREAT_GENERAL"}, {"CIVIC_ONE_PARTY_STATE", "UNIT_ENGINEER"}, {"CIVIC_CITY_STATES", "UNIT_MERCHANT"},
		{"CIVIC_DYNASTICISM", "UNIT_ARTIST"}, {"CIVIC_THEOCRACY", "UNIT_PROPHET"}, {"CIVIC_REPUBLIC", "UNIT_SCIENTIST"}};
	const int turns = 40 * GC.getGameSpeedInfo(GC.getGame().getGameSpeedType()).getResearchPercent() / 100;
	int born = 0;
	for (const auto& government : governments)
	{
		const UnitClassTypes great = (UnitClassTypes)GC.getUnitInfo(type<UnitTypes>(government.unit)).getUnitClassType();
		adopt(0, "CIVICOPTION_GOVERNMENT", government.civic);
		const int before = player(0).getUnitClassCount(great), units = player(0).getNumUnits();
		for (int i = 0; i < turns - 1; i++)
			player(0).updateEffectFromStayingAtCivic();
		CHECK_EQUAL(units, player(0).getNumUnits());
		for (int i = 0; i < turns; i++)
			player(0).updateEffectFromStayingAtCivic();
		CHECK_EQUAL(player(0).getNumUnits() - units, player(0).getUnitClassCount(great) - before);
		born += player(0).getNumUnits() - units;
	}
	CHECK_EQUAL(4, born);
}

TEST(spanish_colonies_with_the_state_religion_are_cheaper)
{
	start("CIVILIZATION_SPAIN");
	CvCity* faithful = found(0, 5, 17);
	CvCity* heretics = found(0, 10, 17);
	CvCity* home = found(0, 9, 5);
	adoptReligion(0, "RELIGION_CHRISTIANITY");
	for (CvCity* city : {faithful, home})
		city->setHasReligion(type<ReligionTypes>("RELIGION_CHRISTIANITY"), true, false, false);
	CHECK(faithful->isColony() && heretics->isColony() && !home->isColony());
	const int before[] = {faithful->calculateDistanceMaintenanceTimes100(), heretics->calculateDistanceMaintenanceTimes100(), home->calculateDistanceMaintenanceTimes100()};
	const int total = faithful->getMaintenanceTimes100();
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK(before[0] > 1);
	CHECK_EQUAL(before[0] / 2, faithful->calculateDistanceMaintenanceTimes100());
	CHECK_EQUAL(before[1], heretics->calculateDistanceMaintenanceTimes100());
	CHECK_EQUAL(before[2], home->calculateDistanceMaintenanceTimes100());
	CHECK(faithful->getMaintenanceTimes100() < total); // It is updated at once.
	const int cheap = faithful->getMaintenanceTimes100();
	faithful->setHasReligion(type<ReligionTypes>("RELIGION_CHRISTIANITY"), false, false, false);
	CHECK(faithful->getMaintenanceTimes100() > cheap);
	heretics->setHasReligion(type<ReligionTypes>("RELIGION_CHRISTIANITY"), true, false, false);
	CHECK_EQUAL(before[1] / 2, heretics->calculateDistanceMaintenanceTimes100());
}

TEST(arabia_fights_better_against_other_religions)
{
	start("CIVILIZATION_ARABIA");
	CvUnit* attacker = player(0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 15, 5);
	CvUnit* defender = player(1).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 16, 5);
	CvUnit* outside = player(1).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 17, 5);
	const auto faith = [&](CvUnit* unit) { CombatDetails details; unit->maxCombatStr(unit->plot(), attacker, &details); return details.iFaithModifier; };
	adoptReligion(0, "RELIGION_ISLAM");
	adoptReligion(1, "RELIGION_CHRISTIANITY");
	CHECK_EQUAL(0, faith(defender));
	learn(0, "TECH_DIVINE_RIGHT");
	CHECK_EQUAL(-20, faith(defender));
	CHECK_EQUAL(0, faith(outside));
	adoptReligion(1, "RELIGION_ISLAM");
	CHECK_EQUAL(0, faith(defender));
}

TEST(native_americans_at_a_lake_and_with_horses)
{
	start("CIVILIZATION_NATIVE_AMERICA");
	at(10, 5)->setPlotType(PLOT_OCEAN, false, false);
	GC.getMap().recalculateAreas();
	CHECK(at(10, 5)->isLake());
	for (int round = 0; round < 2; round++) // only once
	{
		found(0, 9, 5 + 3 * round);
		CHECK_EQUAL(-25, player(0).getDistanceMaintenanceModifier());
	}
	at(5, 8)->setBonusType(type<BonusTypes>("BONUS_DEER"));
	found(0, 5, 8);
	CHECK_EQUAL(50, player(0).getDomainExperienceGainModifier(DOMAIN_LAND));
	CHECK_EQUAL(0, player(0).getDomainExperienceGainModifier(DOMAIN_SEA));
}

// The palace may stand before or after the Holy Roman Empire enters the Medieval Era.
TEST(holy_romans_and_the_pope)
{
	const ReligionTypes christianity = type<ReligionTypes>("RELIGION_CHRISTIANITY");
	const UnitTypes warrior = type<UnitTypes>("UNIT_WARRIOR");
	const VoteTypes election = type<VoteTypes>("VOTE_POPE");
	for (int early = 0; early < 2; early++)
	{
		CvCity* city = start("CIVILIZATION_HOLY_ROMAN");
		adopt(0, "CIVICOPTION_GOVERNMENT", "CIVIC_DYNASTICISM"); // Autocracy also gets stronger in a new era.
		CvCity* heretics = found(0, 5, 8);
		for (int i = 0; i < 2; i++)
			adoptReligion(i, "RELIGION_CHRISTIANITY");
		const int before = city->getProductionModifier(warrior);
		if (early)
			player(0).setCurrentEra(ERA_MEDIEVAL);
		const BuildingTypes palace = type<BuildingTypes>("BUILDING_APOSTOLIC_PALACE");
		const VoteSourceTypes source = (VoteSourceTypes)GC.getBuildingInfo(palace).getVoteSourceType();
		CvGame& game = GC.getGame();
		player(1).getCapitalCity()->setNumRealBuilding(palace, 1);
		CHECK(game.isDiploVote(source));
		CHECK_EQUAL(christianity, game.getVoteSourceReligion(source));
		VoteTriggeredData result;
		result.iId = 0;
		result.eVoteSource = source;
		result.kVoteOption.eVote = election;
		game.setVoteOutcome(result, (PlayerVoteTypes)1);
		CHECK_EQUAL((TeamTypes)1, game.getSecretaryGeneral(source));
		player(1).AI_changeAttitudeExtra((PlayerTypes)0, 20);
		CHECK(player(0).hasGoodRelationsWithPope());
		const int friendly = player(0).getVotes(election, source);
		player(1).AI_changeAttitudeExtra((PlayerTypes)0, -40);
		CHECK(!player(0).hasGoodRelationsWithPope());
		const int votes = player(0).getVotes(election, source);
		CHECK_EQUAL(before, city->getProductionModifier(warrior));
		player(1).AI_changeAttitudeExtra((PlayerTypes)0, 40);
		CHECK_EQUAL(early ? 2 * votes : votes, friendly);
		if (!early)
			player(0).setCurrentEra(ERA_MEDIEVAL);
		CHECK_EQUAL(2 * votes, player(0).getVotes(election, source));
		CHECK_EQUAL(before + 75, city->getProductionModifier(warrior));
		CHECK_EQUAL(heretics->getProductionModifier(warrior), before);
		heretics->setHasReligion(christianity, true, false, false);
		CHECK_EQUAL(before + 75, heretics->getProductionModifier(warrior));
		heretics->setHasReligion(christianity, false, false, false);
		CHECK_EQUAL(0, heretics->getVoteSourceStateReligionUnitProductionModifier());
		player(0).setLoyalMember(source, false);
		CHECK_EQUAL(before, city->getProductionModifier(warrior));
		player(0).setLoyalMember(source, true);
		CHECK_EQUAL(before + 75, city->getProductionModifier(warrior));
		player(1).getCapitalCity()->setNumRealBuilding(palace, 0);
		CHECK_EQUAL(0, city->getVoteSourceStateReligionUnitProductionModifier());
	}
}

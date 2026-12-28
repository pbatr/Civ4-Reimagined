#include "Testing.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

TEST(england_gets_cheaper_corporations_in_the_renaissance)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	const int before = player(0).getCorporationMaintenanceModifier();
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(before, player(0).getCorporationMaintenanceModifier());
	player(0).setCurrentEra(ERA_RENAISSANCE);
	CHECK_EQUAL(before - 50, player(0).getCorporationMaintenanceModifier());
}

TEST(skipped_eras_still_grant_their_powers_once)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND"});
	const int before = player(0).getCorporationMaintenanceModifier();
	player(0).setCurrentEra(ERA_INDUSTRIAL);
	CHECK_EQUAL(before - 50, player(0).getCorporationMaintenanceModifier());
	player(0).setCurrentEra(ERA_MODERN);
	CHECK_EQUAL(before - 50, player(0).getCorporationMaintenanceModifier());
}

TEST(other_civilizations_do_not_get_englands_power)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	const int before = player(1).getCorporationMaintenanceModifier();
	player(0).setCurrentEra(ERA_RENAISSANCE);
	player(1).setCurrentEra(ERA_RENAISSANCE);
	CHECK_EQUAL(before, player(1).getCorporationMaintenanceModifier());
}

TEST(aztecs_capture_slaves_from_the_start)
{
	TestEngine::newGame({"CIVILIZATION_AZTEC", "CIVILIZATION_FRANCE"});
	CHECK(player(0).isCaptureSlaves());
	CHECK_EQUAL(100, player(0).getPillageGainModifier());
	CHECK(!player(1).isCaptureSlaves());
}

TEST(inca_use_peaks_and_hills_from_the_start)
{
	TestEngine::newGame({"CIVILIZATION_INCA", "CIVILIZATION_FRANCE"});
	CHECK(player(0).isCanFarmHills());
	CHECK_EQUAL(player(1).getPeakYield(YIELD_PRODUCTION) + 3, player(0).getPeakYield(YIELD_PRODUCTION));
}

TEST(holy_roman_anarchy_changes_in_the_medieval_era)
{
	TestEngine::newGame({"CIVILIZATION_HOLY_ROMAN"});
	const int before = player(0).getAnarchyModifier();
	player(0).setCurrentEra(ERA_CLASSICAL);
	CHECK_EQUAL(before, player(0).getAnarchyModifier());
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(before + 100, player(0).getAnarchyModifier());
}

TEST(malian_merchants_give_food_in_the_classical_era)
{
	TestEngine::newGame({"CIVILIZATION_MALI"});
	const SpecialistTypes merchant = type<SpecialistTypes>("SPECIALIST_MERCHANT");
	const int before = player(0).getSpecialistExtraYield(merchant, YIELD_FOOD);
	player(0).setCurrentEra(ERA_CLASSICAL);
	CHECK_EQUAL(before + 1, player(0).getSpecialistExtraYield(merchant, YIELD_FOOD));
}

TEST(byzantine_religious_buildings_give_espionage_in_the_medieval_era)
{
	TestEngine::newGame({"CIVILIZATION_BYZANTIUM"});
	const int before = player(0).getStateReligionBuildingCommerce(COMMERCE_ESPIONAGE);
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(before + 2, player(0).getStateReligionBuildingCommerce(COMMERCE_ESPIONAGE));
}

TEST(greece_unlocks_government_civics_with_writing)
{
	TestEngine::newGame({"CIVILIZATION_GREECE", "CIVILIZATION_FRANCE"});
	const CivicOptionTypes government = type<CivicOptionTypes>("CIVICOPTION_GOVERNMENT");
	for (int i = 0; i < 2; i++)
	{
		CHECK(!player(i).isHasCivicOption(government));
		GET_TEAM(player(i).getTeam()).setHasTech(type<TechTypes>("TECH_WRITING"), true, (PlayerTypes)i, false, false);
	}
	CHECK(player(0).isHasCivicOption(government));
	CHECK(!player(1).isHasCivicOption(government));
}

// The game adds a player like this when an empire releases a colony.
static CvPlayerAI& addPlayerMidGame(int slot, const char* civilization)
{
	const CivilizationTypes civ = type<CivilizationTypes>(civilization);
	LeaderHeadTypes leader = NO_LEADER;
	for (int i = 0; i < GC.getNumLeaderHeadInfos() && leader == NO_LEADER; i++)
		if (GC.getCivilizationInfo(civ).isLeaders(i))
			leader = (LeaderHeadTypes)i;
	GC.getGame().addPlayer((PlayerTypes)slot, leader, civ);
	return player(slot);
}

TEST(civs_added_mid_game_get_their_power_from_the_start)
{
	TestEngine::newGame({"CIVILIZATION_FRANCE"});
	CvPlayer& aztecs = addPlayerMidGame(1, "CIVILIZATION_AZTEC");
	CHECK(aztecs.isAlive());
	CHECK(aztecs.isCaptureSlaves());
	CHECK_EQUAL(100, aztecs.getPillageGainModifier());
}

TEST(civs_added_mid_game_get_the_powers_of_all_eras_once)
{
	TestEngine::newGame({"CIVILIZATION_BYZANTIUM"});
	CvPlayer& byzantium = addPlayerMidGame(1, "CIVILIZATION_BYZANTIUM");
	player(0).setCurrentEra(ERA_MEDIEVAL);
	byzantium.setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(2, player(0).getCapitalCultureAttitudeBonus());
	CHECK_EQUAL(2, byzantium.getCapitalCultureAttitudeBonus());
	CHECK_EQUAL(player(0).getStateReligionBuildingCommerce(COMMERCE_ESPIONAGE), byzantium.getStateReligionBuildingCommerce(COMMERCE_ESPIONAGE));
}

TEST(civs_added_mid_game_do_not_keep_the_power_of_the_civ_before_them)
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_AZTEC"});
	CHECK(player(1).isCaptureSlaves());
	player(1).setAlive(false);
	CvPlayer& inca = addPlayerMidGame(1, "CIVILIZATION_INCA");
	CHECK(!inca.isCaptureSlaves());
	CHECK_EQUAL(0, inca.getPillageGainModifier());
	CHECK(inca.isCanFarmHills());
}

#include "engine/WholeGame.h"

// Small rules that no other test would miss if somebody deleted them. Found by switching off one line of the DLL after the other.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

TEST(the_first_state_religion_takes_over_the_classical_temples)
{
	startGame("ERA_CLASSICAL", 5);
	playTurns(3);
	CvPlayerAI& owner = player(0);
	CvCity& city = *owner.getCapitalCity();
	const BuildingTypes classical = (BuildingTypes)GC.getCivilizationInfo(owner.getCivilizationType()).getCivilizationBuildings(type<BuildingClassTypes>("BUILDINGCLASS_CLASSICAL_TEMPLE"));
	const BuildingTypes temples[] = {type<BuildingTypes>("BUILDING_HINDU_TEMPLE"), type<BuildingTypes>("BUILDING_BUDDHIST_TEMPLE")};
	const ReligionTypes religions[] = {type<ReligionTypes>("RELIGION_HINDUISM"), type<ReligionTypes>("RELIGION_BUDDHISM")};
	const auto start = [&](ReligionTypes state)
	{
		owner.setLastStateReligion(state);
		city.setNumRealBuilding(classical, 1);
		for (BuildingTypes temple : temples)
			city.setNumRealBuilding(temple, 0);
	};
	start(NO_RELIGION);
	owner.setLastStateReligion(religions[0]);
	CHECK_EQUAL(0, city.getNumRealBuilding(classical));
	CHECK_EQUAL(1, city.getNumRealBuilding(temples[0]));
	CHECK_EQUAL(0, city.getNumRealBuilding(temples[1]));

	start(religions[0]); // Those who change their religion later keep them.
	owner.setLastStateReligion(religions[1]);
	CHECK_EQUAL(1, city.getNumRealBuilding(classical));
	CHECK_EQUAL(0, city.getNumRealBuilding(temples[1]));

	start(NO_RELIGION); // There's a temple already.
	city.setNumRealBuilding(temples[1], 1);
	owner.setLastStateReligion(religions[1]);
	CHECK_EQUAL(1, city.getNumRealBuilding(classical));
	CHECK_EQUAL(1, city.getNumRealBuilding(temples[1]));
	checkTotals("after new state religions");
}

TEST(the_strongest_land_unit_can_be_trained)
{
	for (const char* era : {"ERA_ANCIENT", "ERA_MEDIEVAL", "ERA_INDUSTRIAL", "ERA_MODERN"})
	{
		startGame(era, 9);
		playTurns(3);
		for (int i = 0; i < 4; i++)
		{
			const CvCity* capital = player(i).getCapitalCity();
			const UnitTypes strongest = player(i).getStrongestPossibleLandUnit();
			CHECK(strongest != NO_UNIT);
			if (strongest == NO_UNIT)
				continue;
			CHECK(capital->canTrain(strongest));
			CHECK(!isNationalUnitClass((UnitClassTypes)GC.getUnitInfo(strongest).getUnitClassType()));
			for (int j = 0; j < GC.getNumUnitInfos(); j++)
			{
				const CvUnitInfo& info = GC.getUnitInfo((UnitTypes)j);
				if (info.getDomainType() == DOMAIN_LAND && info.getCombat() > GC.getUnitInfo(strongest).getCombat() && !isNationalUnitClass((UnitClassTypes)info.getUnitClassType()))
					CHECK(!capital->canTrain((UnitTypes)j));
			}
		}
	}
}

TEST(spies_steal_the_cheapest_technology_unless_they_choose)
{
	startGame("ERA_RENAISSANCE", 3);
	playTurns(3);
	connectEverybody();
	EspionageMissionTypes steal = NO_ESPIONAGEMISSION;
	for (int i = 0; i < GC.getNumEspionageMissionInfos(); i++)
		if (GC.getEspionageMissionInfo((EspionageMissionTypes)i).getBuyTechCostFactor() > 0)
			steal = (EspionageMissionTypes)i;
	CvPlot* plot = player(1).getCapitalCity()->plot();
	for (const char* tech : {"TECH_PRINTING_PRESS", "TECH_BANKING", "TECH_ASTRONOMY"})
	{
		team(1).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)1, false, false);
		team(0).setHasTech(type<TechTypes>(tech), false, (PlayerTypes)0, false, false);
	}
	CvUnit* spy = player(0).initUnit(type<UnitTypes>("UNIT_SPY"), plot->getX(), plot->getY());
	int cheapest = MAX_INT, choices = 0;
	for (int i = 0; i < GC.getNumTechInfos(); i++)
	{
		const int cost = player(0).getEspionageMissionBaseCost(steal, (PlayerTypes)1, plot, i, spy);
		if (cost < 0)
			continue;
		CHECK(team(1).isHasTech((TechTypes)i) && !team(0).isHasTech((TechTypes)i));
		choices++;
		cheapest = std::min(cheapest, cost);
	}
	CHECK(choices > 0);
	CHECK_EQUAL(cheapest, player(0).getEspionageMissionBaseCost(steal, (PlayerTypes)1, plot, -1, spy));
}

TEST(only_the_aluminum_corporation_helps_with_composites)
{
	startGame("ERA_MODERN", 6);
	playTurns(2);
	CvCity& city = *player(0).getCapitalCity();
	const TechTypes composites = type<TechTypes>("TECH_COMPOSITES");
	for (int i = 0; i < GC.getNumCorporationInfos(); i++)
	{
		team(0).setTechBoosted(composites, (PlayerTypes)0, false);
		city.setHasCorporation((CorporationTypes)i, false, false);
		city.setHasCorporation((CorporationTypes)i, true, false);
		CHECK_EQUAL((CorporationTypes)i == type<CorporationTypes>("CORPORATION_11"), team(0).isTechBoosted(composites));
		city.setHasCorporation((CorporationTypes)i, false, false);
	}
}

TEST(global_warming_helps_with_ecology)
{
	startGame("ERA_MODERN", 6);
	playTurns(2);
	CvGame& game = GC.getGame();
	const TechTypes ecology = type<TechTypes>("TECH_ECOLOGY");
	int mild = 0, severe = 0;
	for (int index = 0; index < 1000000; index = index * 3 / 2 + 10)
	{
		team(0).setTechBoosted(ecology, (PlayerTypes)0, false);
		game.setGlobalWarmingIndex(index);
		game.updateGwPercentAnger();
		CHECK_EQUAL(game.calculateGwSeverityRating() >= 30, team(0).isTechBoosted(ecology));
		(team(0).isTechBoosted(ecology) ? severe : mild)++;
	}
	CHECK(mild > 0 && severe > 0);
}

#include "engine/WholeGame.h"

// What the buttons of great people promise has to happen.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static void start(const char* era, int seed)
{
	startGame(era, seed + (getenv("SEED") ? atoi(getenv("SEED")) : 0));
	playTurns(5);
	for (int i = 0; i < GC.getMap().numPlots(); i++) // new borders would bring the rewards of villages
		if (GC.getMap().plotByIndex(i)->isGoody())
			GC.getMap().plotByIndex(i)->setImprovementType(NO_IMPROVEMENT);
	for (int i = 1; i < 4; i++)
	{
		team(0).meet((TeamTypes)i, false);
		team(0).setOpenBorders((TeamTypes)i, true);
		team(i).setOpenBorders((TeamTypes)0, true);
	}
}

static CvUnit* greatPerson(const char* name, CvPlot* plot) { return player(0).initUnit(type<UnitTypes>(name), plot->getX(), plot->getY()); }

TEST(trade_missions_bring_what_was_shown_at_home)
{
	start("ERA_RENAISSANCE", 41);
	CvPlot* home = player(0).getCapitalCity()->plot();
	std::map<int, int> goldByDistance;
	for (int i = 1; i < 4; i++)
	{
		CvCity* city = player(i).getCapitalCity();
		city->setPopulation(8);
		CvUnit* merchant = greatPerson("UNIT_MERCHANT", home);
		const int promised = merchant->getTradeGold(city->plot());
		merchant->setXY(city->getX(), city->getY());
		CHECK_EQUAL(promised, merchant->getTradeGold(city->plot()));
		const int gold = player(0).getGold();
		CHECK(merchant->trade());
		CHECK_EQUAL(promised, player(0).getGold() - gold);
		goldByDistance[plotDistance(home->getX(), home->getY(), city->getX(), city->getY())] = promised;
	}
	CHECK(goldByDistance.size() > 1);
	CHECK(goldByDistance.begin()->second < goldByDistance.rbegin()->second); // distant cities pay more
}

TEST(great_people_do_what_their_buttons_promise)
{
	for (const char* era : {"ERA_CLASSICAL", "ERA_INDUSTRIAL"})
	{
		start(era, 42);
		CvCity* city = player(0).getCapitalCity();
		CvPlot* plot = city->plot();

		int culture = city->getCulture((PlayerTypes)0), gold = player(0).getGold();
		CvUnit* artist = greatPerson("UNIT_ARTIST", plot);
		const int promisedCulture = artist->getGreatWorkCulture(plot), promisedGold = artist->getGreatWorkGold(plot);
		CHECK(artist->greatWork());
		CHECK_EQUAL(promisedCulture, city->getCulture((PlayerTypes)0) - culture);
		CHECK_EQUAL(promisedGold, player(0).getGold() - gold);

		city->clearOrderQueue();
		for (int i = GC.getNumBuildingInfos() - 1; i >= 0 && !city->isProduction(); i--)
			if (city->canConstruct((BuildingTypes)i))
				city->pushOrder(ORDER_CONSTRUCT, i, -1, false, false, true);
		CHECK(city->isProductionBuilding());
		const int production = city->getProduction();
		CvUnit* engineer = greatPerson("UNIT_ENGINEER", plot);
		const int promisedProduction = engineer->getHurryProduction(plot);
		CHECK(promisedProduction > 0);
		CHECK(engineer->hurry());
		CHECK_EQUAL(promisedProduction, city->getProduction() - production);

		const int points = team(0).getEspionagePointsAgainstTeam((TeamTypes)1), ever = team(0).getEspionagePointsEver();
		CvUnit* spy = greatPerson("UNIT_GREAT_SPY", player(1).getCapitalCity()->plot());
		const int promisedPoints = spy->getEspionagePoints(plot);
		CHECK(promisedPoints > 0);
		CHECK(spy->infiltrate());
		CHECK_EQUAL(promisedPoints, team(0).getEspionagePointsAgainstTeam((TeamTypes)1) - points);
		CHECK_EQUAL(promisedPoints, team(0).getEspionagePointsEver() - ever);

		// The research of a scientist can finish a tech and go on with the next one.
		CvUnit* scientist = greatPerson("UNIT_SCIENTIST", plot);
		if (scientist->getDiscoveryTech() != NO_TECH)
		{
			std::vector<int> left;
			for (int i = 0; i < GC.getNumTechInfos(); i++)
				left.push_back(team(0).isHasTech((TechTypes)i) ? 0 : team(0).getResearchLeft((TechTypes)i));
			const int promisedResearch = scientist->getDiscoverResearch(NO_TECH);
			CHECK(scientist->discover());
			int research = 0;
			for (int i = 0; i < GC.getNumTechInfos(); i++)
				research += left[i] - (team(0).isHasTech((TechTypes)i) ? 0 : team(0).getResearchLeft((TechTypes)i));
			CHECK_EQUAL(promisedResearch, research);
		}

		std::vector<CvUnit*> soldiers;
		CvPlot* camp = NULL;
		for (int i = 0; i < GC.getMap().numPlots() && !camp; i++)
			if (GC.getMap().plotByIndex(i)->getNumUnits() == 0 && !GC.getMap().plotByIndex(i)->isWater() && !GC.getMap().plotByIndex(i)->isPeak())
				camp = GC.getMap().plotByIndex(i);
		// Units without experience in the same place take nothing away.
		for (int i = 0; i < 3; i++)
			greatPerson("UNIT_WORKER", camp);
		CvUnit* general = greatPerson("UNIT_GREAT_GENERAL", camp);
		for (int i = 0; i < 7; i++)
			soldiers.push_back(greatPerson("UNIT_AXEMAN", camp));
		const int soldiersToLead = general->canGiveExperience(camp), promisedExperience = general->getStackExperienceToGive(soldiersToLead);
		std::vector<int> experience;
		for (CvUnit* soldier : soldiers)
			experience.push_back(soldier->getExperience());
		CHECK_EQUAL(7, soldiersToLead);
		CHECK(general->giveExperience());
		int given = 0;
		for (int i = 0; i < 7; i++)
			given += soldiers[i]->getExperience() - experience[i];
		CHECK_EQUAL(promisedExperience, given);
		checkTotals("after great people");
	}
}

// Starts golden ages one after the other and counts the great people that are gone each time.
static void payGoldenAges(bool samePeople)
{
	start("ERA_RENAISSANCE", 43);
	CvPlayerAI& owner = player(0);
	if (samePeople != owner.isCanGoldenAgeWithSamePeople())
		owner.setIsCanGoldenAgeWithSamePeople(samePeople);
	CvPlot* plot = owner.getCapitalCity()->plot();
	const char* const people[] = {"UNIT_ARTIST", "UNIT_SCIENTIST", "UNIT_MERCHANT", "UNIT_ENGINEER"};
	for (int age = 0; age < 3; age++)
	{
		const int required = owner.unitsRequiredForGoldenAge();
		CHECK(required <= 4);
		std::vector<int> ids;
		for (int i = 0; i < 4; i++)
			ids.push_back(greatPerson(samePeople ? people[0] : people[i], plot)->getID());
		const int turns = owner.getGoldenAgeTurns();
		CHECK(owner.getUnit(ids[0])->goldenAge());
		CHECK_EQUAL(owner.getGoldenAgeLength(), owner.getGoldenAgeTurns() - turns);
		int gone = 0;
		for (int id : ids)
			gone += owner.getUnit(id) == NULL || owner.getUnit(id)->isDelayedDeath();
		CHECK_EQUAL(required, gone);
		for (int id : ids)
			if (owner.getUnit(id) && !owner.getUnit(id)->isDelayedDeath())
				owner.getUnit(id)->kill(false);
	}
}

TEST(golden_ages_cost_different_great_people) { payGoldenAges(false); }
TEST(golden_ages_of_persia_cost_as_many_great_people) { payGoldenAges(true); }

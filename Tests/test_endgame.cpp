#include "engine/WholeGame.h"

// The AI is close to winning. Does it do the rest by itself?

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static void giveCities(int id, int count, int population)
{
	std::vector<CvCity*> cities;
	int loop;
	for (int i = 0; i < GC.getMap().numPlots() && player(id).getNumCities() < count; i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (!plot->isWater() && !plot->isPeak() && !plot->isOwned() && player(id).canFound(plot->getX(), plot->getY()))
			player(id).initCity(plot->getX(), plot->getY(), true, true);
	}
	CHECK(player(id).getNumCities() >= count);
	for (CvCity* city = player(id).firstCity(&loop); city; city = player(id).nextCity(&loop))
		city->setPopulation(std::max(population, city->getPopulation()));
	preventBankruptcy(300);
}

static void onlyVictory(const char* name)
{
	for (int i = 0; i < GC.getNumVictoryInfos(); i++)
		GC.getInitCore().setVictory((VictoryTypes)i, false);
	GC.getInitCore().setVictory(type<VictoryTypes>(name), true);
}

static void playUntilSomebodyWins(int turns)
{
	for (int i = 0; i < turns && GC.getGame().getVictory() == NO_VICTORY; i++)
	{
		preventBankruptcy(300);
		preventCrises();
		playTurns(1);
		if (getenv("SHOW_TURNS"))
			for (int k = 0; k < 4; k++)
				printf("turn %d player %d: cities %d, space %d, culture %d, culture rate %d, research %d%%, gold %d (%d), countdown %d\n", i, k, player(k).getNumCities(), player(k).AI_calculateSpaceVictoryStage(), player(k).AI_calculateCultureVictoryStage(),
					player(k).getCommercePercent(COMMERCE_CULTURE), player(k).getCommercePercent(COMMERCE_RESEARCH), player(k).getGold(), player(k).calculateGoldRate(), team(k).getVictoryCountdown(type<VictoryTypes>("VICTORY_SPACE_RACE")));
	}
}

TEST(the_ai_builds_and_launches_its_space_ship)
{
	startGame("ERA_MODERN", 6, ONE_CONTINENT);
	playTurns(5);
	onlyVictory("VICTORY_SPACE_RACE");
	giveCities(1, 6, 14);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (!GC.getTechInfo((TechTypes)i).isRepeat())
			team(1).setHasTech((TechTypes)i, true, (PlayerTypes)1, false, false);
	team(1).changeProjectCount(type<ProjectTypes>("PROJECT_APOLLO_PROGRAM"), 1);
	// New cities without factories would need very long for the whole ship.
	team(1).changeProjectCount(type<ProjectTypes>("PROJECT_SS_CASING"), 4);
	team(1).changeProjectCount(type<ProjectTypes>("PROJECT_SS_THRUSTERS"), 5);
	preventCrises();
	playTurns(1);
	CHECK_USUAL(player(1).AI_isDoVictoryStrategy(AI_VICTORY_SPACE4));
	playUntilSomebodyWins(180);
	CHECK_USUAL(GC.getGame().getVictory() == type<VictoryTypes>("VICTORY_SPACE_RACE"));
	CHECK_USUAL(GC.getGame().getWinner() == 1);
}

TEST(the_ai_finishes_its_legendary_cities)
{
	startGame("ERA_RENAISSANCE", 6, ONE_CONTINENT);
	playTurns(5);
	onlyVictory("VICTORY_CULTURAL");
	giveCities(1, 4, 10);
	const int legendary = CvCity::getCultureThreshold((CultureLevelTypes)GC.getVictoryInfo(type<VictoryTypes>("VICTORY_CULTURAL")).getCityCulture());
	int loop, cities = 0;
	for (CvCity* city = player(1).firstCity(&loop); city && cities < 3; city = player(1).nextCity(&loop), cities++)
		city->setCulture((PlayerTypes)1, legendary - 50, true, true);
	playTurns(2);
	CHECK_USUAL(player(1).AI_isDoVictoryStrategy(AI_VICTORY_CULTURE4));
	CHECK_USUAL(player(1).getCommercePercent(COMMERCE_CULTURE) >= 30);
	playUntilSomebodyWins(80);
	CHECK_USUAL(GC.getGame().getVictory() == type<VictoryTypes>("VICTORY_CULTURAL"));
	CHECK_USUAL(GC.getGame().getWinner() == 1);
}

// A Great Engineer can finish a part of the space ship. With the victory so close, there is hardly anything better.
TEST(the_ai_hurries_its_space_ship)
{
	startGame("ERA_MODERN", 6, ONE_CONTINENT);
	playTurns(5);
	onlyVictory("VICTORY_SPACE_RACE");
	giveCities(1, 6, 14);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (!GC.getTechInfo((TechTypes)i).isRepeat())
			team(1).setHasTech((TechTypes)i, true, (PlayerTypes)1, false, false);
	team(1).changeProjectCount(type<ProjectTypes>("PROJECT_APOLLO_PROGRAM"), 1);
	preventCrises();
	playTurns(1);
	int loop, engineers = 0;
	for (int i = 0; i < 6 && !engineers; i++)
	{
		preventCrises();
		for (CvCity* city = player(1).firstCity(&loop); city && !engineers; city = player(1).nextCity(&loop))
		{
			const ProjectTypes part = city->getProductionProject();
			if (part == NO_PROJECT || !GC.getProjectInfo(part).isSpaceship() || city->getProductionTurnsLeft() < 10)
				continue;
			engineers++;
			const int parts = team(1).getProjectCount(part), before = city->getProjectProduction(part);
			const IDInfo engineer = player(1).initUnit(type<UnitTypes>("UNIT_ENGINEER"), city->getX(), city->getY())->getIDInfo();
			const int help = getUnit(engineer)->getHurryProduction(city->plot());
			CHECK(help > 100);
			preventBankruptcy(300);
			playTurns(1);
			CHECK_USUAL(!getUnit(engineer));
			CHECK_USUAL(team(1).getProjectCount(part) > parts || city->getProjectProduction(part) >= before + help);
			break;
		}
		preventBankruptcy(300);
		if (!engineers)
			playTurns(1);
	}
	CHECK_USUAL(engineers == 1);
}

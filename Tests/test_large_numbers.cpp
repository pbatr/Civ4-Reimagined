#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

// In long games, cities collect so much culture that multiplying it exceeds the largest int. Only the shares may matter, not the amounts.

static std::vector<long long> cultureResults(const char* era, int seed, int scale)
{
	startGame(era, seed);
	playTurns(2);
	GC.getGame().setActivePlayer((PlayerTypes)0);
	CvPlayerAI& us = GET_PLAYER((PlayerTypes)0);
	CvTeamAI& ourTeam = GET_TEAM((TeamTypes)0);
	if (!ourTeam.isAtWar((TeamTypes)1))
		ourTeam.declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	CvCity* city = us.getCapitalCity();
	CvPlot* plot = city->plot();
	const int shares[] = {700, 1800, 900, 0};
	for (int i = 0; i < 4; i++)
		plot->setCulture((PlayerTypes)i, shares[i] * scale, false, false);
	ourTeam.setEspionagePointsAgainstTeam((TeamTypes)1, 0);

	std::vector<long long> results;
	for (int i = 0; i < 4; i++)
		results.push_back(plot->calculateCulturePercent((PlayerTypes)i));
	results.push_back(city->getCulturePercentAnger());
	results.push_back(city->unhappyLevel());
	results.push_back(city->culturePressureFactor());
	for (int i = 1; i < 3; i++) // the spies of the others in our capital
		results.push_back(GET_PLAYER((PlayerTypes)i).getEspionageMissionCostModifier(NO_ESPIONAGEMISSION, (PlayerTypes)0, plot));
	const int weariness = ourTeam.getWarWeariness((TeamTypes)1);
	ourTeam.changeWarWeariness((TeamTypes)1, *plot, 7);
	results.push_back(ourTeam.getWarWeariness((TeamTypes)1) - weariness);
	ourTeam.setWarWeariness((TeamTypes)1, weariness);
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
		results.push_back(us.AI_civicValue((CivicTypes)i));
	std::vector<NiColorA> colors;
	std::vector<CvPlotIndicatorData> symbols;
	us.getGlobeLayerColors(GLOBE_LAYER_CULTURE, 0, colors, symbols);
	const int perPlot = (int)colors.size() / GC.getMap().numPlots();
	for (int i = 0; i < perPlot; i++) // one colour for everybody who has a share
	{
		const NiColorA& color = colors[GC.getMap().plotNum(plot->getX(), plot->getY()) * perPlot + i];
		for (float part : {color.r, color.g, color.b})
			results.push_back((int)(part * 1000));
	}
	return results;
}

static void compareCulture(const char* era, int seed)
{
	const std::vector<long long> usual = cultureResults(era, seed, 1);
	CHECK(usual[1] > usual[0]);
	CHECK(usual[4] > 0);
	for (int scale : {1000, 50000})
	{
		const std::vector<long long> large = cultureResults(era, seed, scale);
		for (size_t i = 0; i < usual.size(); i++)
			if (usual[i] != large[i])
				failTest(__FILE__, __LINE__, "result " + std::to_string(i) + " is " + std::to_string(large[i]) + " instead of " + std::to_string(usual[i]) + " with " + std::to_string(scale) + " times the culture");
	}
}

TEST(only_shares_of_culture_matter_in_a_renaissance_game) { compareCulture("ERA_RENAISSANCE", 31); }
TEST(only_shares_of_culture_matter_in_a_modern_game) { compareCulture("ERA_MODERN", 32); }

struct GreatPerson : CvUnitAI
{
	static void move(CvUnit* unit) { (static_cast<CvUnitAI*>(unit)->*&GreatPerson::AI_greatPersonMove)(); }
};

static int slowValue;

// What a great person is worth in a city for the rest of the game. With many turns left and an extremely rich city, this was too much for an int.
TEST(great_people_are_valuable_for_rich_cities_in_long_games)
{
	TestEngine::GameRules rules;
	rules.speed = "GAMESPEED_MARATHON";
	startGame("ERA_RENAISSANCE", 33, ONE_CONTINENT, rules);
	playTurns(2);
	CvPlayerAI& ai = GET_PLAYER((PlayerTypes)1);
	CvCity* city = ai.getCapitalCity();
	TestEngine::onLog([](const char* line)
	{
		if (strstr(line, "GP slow modifier"))
			slowValue = atoi(strstr(line, "value: ") + 7);
	});
	int last = 0;
	for (int commerce : {0, 200, 400, 800, 1600, 3200})
	{
		city->changeBaseYieldRate(YIELD_COMMERCE, commerce);
		static_cast<CvCityAI*>(city)->AI_ClearConstructionValueCache();
		CvUnit* scientist = ai.initUnit(type<UnitTypes>("UNIT_SCIENTIST"), city->getX(), city->getY());
		slowValue = 0;
		GreatPerson::move(scientist);
		CHECK(slowValue > last);
		last = slowValue;
	}
	TestEngine::onLog(NULL);
}

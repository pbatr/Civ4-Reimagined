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

struct Defender : CvUnitAI
{
	static bool attack(CvUnit* unit) { return (static_cast<CvUnitAI*>(unit)->*&Defender::AI_defendTeritory)(55, 0, 2, true); }
	static int odds(CvUnit* unit, CvPlot* target) { return (static_cast<CvUnitAI*>(unit)->*&Defender::AI_getWeightedOdds)(target, false); }
};

// The more tanks stand in a city, the better for an attack on a single intruder. The strength of about 100 of them was too much for an int.
TEST(large_armies_attack_intruders)
{
	startGame("ERA_MODERN", 34);
	playTurns(2);
	connectEverybody();
	CvPlayerAI &ai = GET_PLAYER((PlayerTypes)1), &enemy = GET_PLAYER((PlayerTypes)2);
	if (!atWar(ai.getTeam(), enemy.getTeam()))
		GET_TEAM(ai.getTeam()).declareWar(enemy.getTeam(), true, WARPLAN_TOTAL);
	CvCity* city = ai.getCapitalCity();
	CvPlot* target = NULL;
	for (int i = 0; i < NUM_DIRECTION_TYPES; i++)
	{
		CvPlot* near = plotDirection(city->getX(), city->getY(), (DirectionTypes)i);
		if (near && !near->isWater() && !near->isImpassable() && near->getOwner() == ai.getID() && near->getNumUnits() == 0)
			target = near;
	}
	CHECK(target);
	if (!target)
		return;
	enemy.initUnit(type<UnitTypes>("UNIT_INFANTRY"), target->getX(), target->getY());
	for (int tanks = 1; tanks <= 200; tanks++) // It isn't their turn, so they only get the order.
	{
		CvUnit* tank = ai.initUnit(type<UnitTypes>("UNIT_TANK"), city->getX(), city->getY());
		if (tanks % 10)
			continue;
		const int odds = Defender::odds(tank, target);
		CHECK(odds > 0 && odds < 100);
		if (!Defender::attack(tank))
			failTest(__FILE__, __LINE__, std::to_string(tanks) + " tanks don't attack (" + std::to_string(odds) + "%)");
	}
}

// How much the AI would like to have land and cities of others, where it has a little more culture than they do
static std::pair<int, int> wishes(int culture)
{
	startGame("ERA_RENAISSANCE", 35);
	playTurns(2);
	CvPlayerAI &ai = GET_PLAYER((PlayerTypes)1), &other = GET_PLAYER((PlayerTypes)2);
	GET_TEAM(ai.getTeam()).meet(other.getTeam(), false);
	CvCity* city = other.getCapitalCity();
	city->setCulture(ai.getID(), culture + culture / 10, false, false);
	city->setCulture(other.getID(), culture, false, false);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		plot->setRevealed(ai.getTeam(), true, false, NO_TEAM, false);
		if (plot->getOwner() == other.getID())
		{
			plot->setCulture(ai.getID(), 10 * (culture + culture / 10), false, false);
			plot->setCulture(other.getID(), 10 * culture, false, false);
		}
	}
	int sites = 0;
	for (int x = -6; x <= 6; x++)
		for (int y = -6; y <= 6; y++)
			if (const CvPlot* plot = plotXY(city->getX(), city->getY(), x, y))
				sites += ai.AI_foundValue(plot->getX(), plot->getY());
	return std::make_pair(sites, ai.AI_cityTradeVal(city));
}

TEST(the_ai_rates_land_and_cities_with_a_lot_of_culture)
{
	const std::pair<int, int> usual = wishes(1000000), large = wishes(3000000);
	CHECK(usual.first > 0);
	CHECK(usual.second > 0);
	CHECK_EQUAL(usual.first, large.first);
	CHECK_EQUAL(usual.second, large.second);
}

// How much a warmonger without money wants peace after a long war. Only the ratio of both armies matters, not their size.
static int wishForPeace(int power, WarPlanTypes plan)
{
	startGame("ERA_MODERN", 36);
	playTurns(2);
	CvPlayerAI &ai = GET_PLAYER((PlayerTypes)1), &enemy = GET_PLAYER((PlayerTypes)2);
	CvTeamAI& ourTeam = GET_TEAM(ai.getTeam());
	LeaderHeadTypes warmonger = ai.getPersonalityType();
	const auto peaceful = [](LeaderHeadTypes leader)
	{
		const CvLeaderHeadInfo& info = GC.getLeaderHeadInfo(leader);
		return std::max(info.getMaxWarRand(), std::max(info.getLimitedWarRand(), info.getDogpileWarRand()));
	};
	for (int i = 0; i < GC.getNumLeaderHeadInfos(); i++)
		if (peaceful((LeaderHeadTypes)i) < peaceful(warmonger))
			warmonger = (LeaderHeadTypes)i;
	ai.setPersonalityType(warmonger);
	if (!ourTeam.isAtWar(enemy.getTeam()))
		ourTeam.declareWar(enemy.getTeam(), true, plan);
	ourTeam.AI_setWarPlan(enemy.getTeam(), plan);
	GET_TEAM(enemy.getTeam()).AI_setWarSuccess(ai.getTeam(), 500);
	ai.setGold(0);
	ai.changeGoldPerTurnByPlayer(enemy.getID(), -10000);
	CHECK(ai.AI_isFinancialTrouble());
	ai.changePower(3 * power / 2 - ourTeam.getPower(true));
	enemy.changePower(power - GET_TEAM(enemy.getTeam()).getPower(true));
	return ourTeam.AI_endWarVal(enemy.getTeam());
}

TEST(large_armies_do_not_change_the_wish_for_peace)
{
	for (WarPlanTypes plan : {WARPLAN_TOTAL, WARPLAN_LIMITED, WARPLAN_DOGPILE})
	{
		const int usual = wishForPeace(2000, plan), large = wishForPeace(20000, plan);
		CHECK(usual > 0);
		if (abs(large - usual) > usual / 50)
			failTest(__FILE__, __LINE__, "plan " + std::to_string(plan) + ": " + std::to_string(usual) + ", but " + std::to_string(large) + " with ten times as many units");
	}
}

// The stronger the enemy, the more a war costs. Between large industrial countries this was too much for an int, and a war
// against somebody four times as strong seemed to cost nothing.
TEST(a_war_costs_more_against_a_stronger_enemy)
{
	for (WarPlanTypes plan : {WARPLAN_TOTAL, WARPLAN_LIMITED})
	{
		startGame("ERA_MODERN", 37);
		playTurns(2);
		CvPlayerAI &ai = GET_PLAYER((PlayerTypes)1), &enemy = GET_PLAYER((PlayerTypes)2);
		const int turn = GC.getGame().getGameTurn();
		for (int i = 1; i <= 5; i++) // large industrial countries
		{
			ai.updateIndustryHistory(turn - i, 800);
			ai.updateEconomyHistory(turn - i, 2000);
			enemy.updateIndustryHistory(turn - i, 1500);
		}
		int last = 0;
		for (int strength = 1; strength <= 64; strength *= 2)
		{
			enemy.changePower(strength * ai.getPower() - enemy.getPower());
			const int cost = GET_TEAM(ai.getTeam()).AI_warCommitmentCost(enemy.getTeam(), plan);
			if (cost <= last)
				failTest(__FILE__, __LINE__, "plan " + std::to_string(plan) + ", " + std::to_string(strength) + " times as strong: " + std::to_string(cost) + " after " + std::to_string(last));
			last = cost;
		}
	}
}

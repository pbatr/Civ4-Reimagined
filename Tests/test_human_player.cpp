#include "engine/HumanPlayer.h"

// One of every unit whose tech is known
static void giveUnits(CvPlayer& player)
{
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
	{
		const DomainTypes domain = (DomainTypes)GC.getUnitInfo((UnitTypes)i).getDomainType();
		int loop;
		CvCity* city = player.firstCity(&loop);
		while (city && domain == DOMAIN_SEA && !city->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			city = player.nextCity(&loop);
		if (city && player.canTrain((UnitTypes)i, false, false, true))
			player.initUnit((UnitTypes)i, city->getX(), city->getY())->changeExperience(20);
	}
}

static void playAsHuman(const char* era, int turns, int clicks, int seed, MapKind mapKind = ONE_CONTINENT,
	const TestEngine::GameRules& rules = TestEngine::GameRules())
{
	startGame(era, seed, mapKind, rules);
	playTurns(2);
	CvTeam& team = GET_TEAM((TeamTypes)0);
	for (int i = 1; i < GC.getGame().countCivTeamsAlive(); i++)
		team.meet((TeamTypes)i, false);
	if (team.canDeclareWar((TeamTypes)1))
	{
		team.declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
		startInvasion(GET_PLAYER((PlayerTypes)0), 15, seed);
	}
	giveUnits(GET_PLAYER((PlayerTypes)0));
	chooseOptions(GET_PLAYER((PlayerTypes)0), seed);
	HumanPlayer human(seed);
	human.playTurns(turns, clicks);
	if (getenv("SHOW_TURNS"))
		for (const auto& entry : human.done)
			printf("%s: %d\n", entry.first.c_str(), entry.second);
}

static void remove(CvUnit* unit)
{
	if (!unit)
		return;
	CvSelectionGroup* group = unit->getGroup();
	unit->kill(true);
	group->doDelayedDeath();
}

// Clicks on every button of every unit once, in a city, in the wilderness and in the land of an enemy.
static void clickEveryButton(const char* era, int seed, MapKind mapKind)
{
	startGame(era, seed, mapKind);
	playTurns(2);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	CvTeam& team = GET_TEAM((TeamTypes)0);
	for (int i = 1; i < GC.getGame().countCivTeamsAlive(); i++)
		team.meet((TeamTypes)i, false);
	team.declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	player.setGold(100000);
	HumanPlayer human(seed);
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
	{
		const UnitTypes type = (UnitTypes)i;
		if (GC.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(GC.getUnitInfo(type).getUnitClassType()) != type)
			continue; // another civilization's unique unit
		const bool ship = GC.getUnitInfo(type).getDomainType() == DOMAIN_SEA;
		const CvPlot* places[3] = {};
		for (int j = 0; j < GC.getMap().numPlots(); j++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(j);
			if (plot->isVisibleEnemyUnit((PlayerTypes)0) || plot->isPeak())
				continue;
			const bool harbor = plot->isCity() && plot->getOwner() == 0 && plot->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN());
			if (ship ? harbor : plot->isCity() && plot->getOwner() == 0)
				places[0] = plot;
			else if (plot->isWater() == ship && !plot->isCity())
				places[plot->getOwner() == 1 ? 2 : 1] = plot;
		}
		for (const CvPlot* place : places)
		{
			CvUnit* unit = NULL;
			for (int action = 0; place && action < GC.getNumActionInfos(); action++)
			{
				if (!unit)
				{
					unit = player.initUnit(type, place->getX(), place->getY());
					unit->changeExperience(5);
				}
				if (!human.canClick(unit, action))
					continue;
				const int id = unit->getID();
				human.click(unit, action);
				remove(player.getUnit(id)); // the next click gets a new one
				unit = NULL;
			}
			remove(unit);
		}
	}
	CHECK(human.done.size() > 60);
	checkTotals("after every button");
	if (getenv("SHOW_TURNS"))
		for (const auto& entry : human.done)
			printf("%s: %d\n", entry.first.c_str(), entry.second);
	human.playTurns(2, 0);
}

TEST(every_button_of_every_unit_in_the_renaissance) { clickEveryButton("ERA_RENAISSANCE", 4, ONE_CONTINENT); }
TEST(every_button_of_every_unit_in_the_modern_era) { clickEveryButton("ERA_MODERN", 6, ISLANDS); }

TEST(a_human_plays_from_the_ancient_era) { playAsHuman("ERA_ANCIENT", 30, 30, 1); }
TEST(a_human_plays_from_the_modern_era) { playAsHuman("ERA_MODERN", 8, 60, 6, ISLANDS); }
TEST(a_human_plays_from_the_future_era) { playAsHuman("ERA_FUTURE", 3, 120, 6, ISLANDS); }

// For example: HUMAN="ERA_MODERN 20 60 6 1" (era, turns, clicks in each turn, seed, islands). RANDOM_RULES=1 adds random rules.
TEST(human_on_demand)
{
	char era[50];
	int turns, clicks, seed, islands;
	if (getenv("HUMAN") && sscanf(getenv("HUMAN"), "%49s %d %d %d %d", era, &turns, &clicks, &seed, &islands) == 5)
		playAsHuman(era, turns, clicks, seed, islands ? ISLANDS : ONE_CONTINENT,
			getenv("RANDOM_RULES") ? TestEngine::GameRules::random(seed) : TestEngine::GameRules());
}

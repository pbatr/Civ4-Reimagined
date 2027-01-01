#include "engine/WholeGame.h"
#include "CvTeamAI.h"

// The options that players choose when they start a game.

static TestEngine::GameRules with(std::initializer_list<GameOptionTypes> options)
{
	TestEngine::GameRules rules;
	rules.options = options;
	return rules;
}

struct EventAccess : CvPlayerAI
{
	static void askForEvents(CvPlayer& player) { (player.*(&EventAccess::doEvents))(); }
};

static CvPlayerAI& player(int id)
{
	return GET_PLAYER((PlayerTypes)id);
}

static CvPlot* at(int x, int y)
{
	return GC.getMap().plot(x, y);
}

static void startFlatGame(const char* era, const TestEngine::GameRules& rules)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_GREECE", "CIVILIZATION_EGYPT"}, era, 20, 1, rules);
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			if (i != j)
				GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
}

static bool canTrade(int from, int to, TradeableItems type, int data = -1)
{
	TradeData item;
	setTradeItem(&item, type, data);
	return player(from).canTradeItem((PlayerTypes)to, item, false);
}

struct Barbarians
{
	int warriors, others; // summed up over the first 90 turns of two games
};

static Barbarians countBarbarians(const TestEngine::GameRules& rules)
{
	Barbarians count = {0, 0};
	for (int seed : {51, 52}) // A single game depends too much on luck.
	{
		startGame("ERA_ANCIENT", seed, ONE_CONTINENT, rules);
		for (int turn = 0; turn < 90; turn++)
		{
			preventCrises(); // Civil wars bring rebels in every game.
			preventBankruptcy();
			playTurns(1);
			const CvPlayer& barbarians = GET_PLAYER(BARBARIAN_PLAYER);
			int loop;
			for (CvUnit* unit = barbarians.firstUnit(&loop); unit; unit = barbarians.nextUnit(&loop))
				(unit->isAnimal() || unit->plot()->isCity() ? count.others : count.warriors)++;
			count.others += barbarians.getNumCities();
		}
	}
	return count;
}

TEST(games_without_barbarians_and_with_more_of_them)
{
	const Barbarians none = countBarbarians(with({GAMEOPTION_NO_BARBARIANS}));
	CHECK_EQUAL(0, none.warriors);
	CHECK_EQUAL(0, none.others);
	const Barbarians usual = countBarbarians(TestEngine::GameRules());
	CHECK(usual.warriors > 0);
	CHECK(usual.others > 0);
	const Barbarians raging = countBarbarians(with({GAMEOPTION_RAGING_BARBARIANS}));
	CHECK_USUAL(raging.warriors > usual.warriors * 5 / 4); // on average 65% more
}

TEST(games_without_villages)
{
	for (bool villages : {true, false})
	{
		startGame("ERA_ANCIENT", 52, ONE_CONTINENT, villages ? TestEngine::GameRules() : with({GAMEOPTION_NO_GOODY_HUTS}));
		int found = 0;
		for (int i = 0; i < GC.getMap().numPlots(); i++)
			found += GC.getMap().plotByIndex(i)->isGoody();
		CHECK_EQUAL(villages, found > 0);
	}
}

TEST(games_without_events)
{
	for (bool events : {true, false})
	{
		startGame("ERA_CLASSICAL", 53, ONE_CONTINENT, events ? TestEngine::GameRules() : with({GAMEOPTION_NO_EVENTS}));
		GC.getGame().initEvents(); // The game does this after creating the map.
		playTurns(5);
		int active = 0;
		for (int i = 0; i < GC.getNumEventTriggerInfos(); i++)
			active += GC.getGame().isEventActive((EventTriggerTypes)i);
		CHECK_EQUAL(events, active > 0);
		for (int i = 0; i < GC.getGameSpeedInfo(GC.getGame().getGameSpeedType()).getEventDelayTurns(); i++)
			GC.getGame().incrementElapsedGameTurns();
		int happened = 0;
		for (int i = 0; i < 300; i++)
			EventAccess::askForEvents(player(1));
		for (int i = 0; i < GC.getNumEventTriggerInfos(); i++)
			happened += player(1).isTriggerFired((EventTriggerTypes)i);
		CHECK_EQUAL(events, happened > 0);
	}
}

TEST(vassals_can_be_forbidden)
{
	for (bool vassals : {true, false})
	{
		startFlatGame("ERA_RENAISSANCE", vassals ? TestEngine::GameRules() : with({GAMEOPTION_NO_VASSAL_STATES}));
		for (int i = 0; i < 3; i++)
			player(i).found(4 + 5 * i, 8);
		GET_TEAM((TeamTypes)0).changeVassalTradingCount(1);
		CHECK_EQUAL(vassals, GET_TEAM((TeamTypes)0).isVassalStateTrading());
		CHECK(!canTrade(1, 0, TRADE_VASSAL)); // Only after a war
		GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
		CHECK_EQUAL(vassals, canTrade(1, 0, TRADE_SURRENDER));
	}
}

TEST(war_and_peace_can_be_fixed)
{
	for (bool changes : {true, false})
	{
		startFlatGame("ERA_RENAISSANCE", changes ? TestEngine::GameRules() : with({GAMEOPTION_NO_CHANGING_WAR_PEACE}));
		for (int i = 0; i < 3; i++)
			player(i).found(4 + 5 * i, 8);
		CvTeamAI& team = GET_TEAM((TeamTypes)0);
		CHECK_EQUAL(changes, team.AI_isWarPossible());
		CHECK_EQUAL(changes, team.canChangeWarPeace((TeamTypes)1));
		CHECK_EQUAL(changes, team.canDeclareWar((TeamTypes)1));
		CHECK_EQUAL(changes, canTrade(2, 0, TRADE_WAR, 1));
		team.declareWar((TeamTypes)1, false, WARPLAN_TOTAL); // for example by the scenario
		CHECK_EQUAL(changes, player(0).canContact((PlayerTypes)1));
		CHECK(player(0).canContact((PlayerTypes)2));
	}
}

TEST(nothing_ends_permanent_war_or_peace)
{
	for (GameOptionTypes option : {GAMEOPTION_NO_CHANGING_WAR_PEACE, GAMEOPTION_ALWAYS_PEACE})
	{
		startGame("ERA_RENAISSANCE", 54, ONE_CONTINENT, with({option}));
		connectEverybody();
		if (option == GAMEOPTION_NO_CHANGING_WAR_PEACE)
			GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL); // like a scenario
		for (int turn = 0; turn < 60; turn++)
		{
			playTurns(1);
			for (int i = 0; i < MAX_CIV_TEAMS; i++)
				for (int j = 0; j < i; j++)
				{
					const CvTeam &first = GET_TEAM((TeamTypes)i), &second = GET_TEAM((TeamTypes)j);
					if (first.isAlive() && second.isAlive() && !first.isAVassal() && !second.isAVassal())
						CHECK_EQUAL(option == GAMEOPTION_NO_CHANGING_WAR_PEACE && i == 1 && j == 0, first.isAtWar((TeamTypes)j));
				}
		}
	}
}

// A civilization may not sell what it has bought itself. Without the option, this only lasts until its next turn.
TEST(traded_technologies_can_be_sold_again)
{
	for (bool again : {true, false})
	{
		startFlatGame("ERA_CLASSICAL", again ? TestEngine::GameRules() : with({GAMEOPTION_NO_TECH_BROKERING}));
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			for (int j = 0; j < 3; j++)
				if (GC.getTechInfo((TechTypes)i).getEra() < type<EraTypes>("ERA_MEDIEVAL"))
					GET_TEAM((TeamTypes)j).setHasTech((TechTypes)i, true, (PlayerTypes)j, false, false);
		for (int i = 0; i < 3; i++)
		{
			player(i).found(4 + 5 * i, 8);
			GET_TEAM((TeamTypes)i).changeTechTradingCount(1);
		}
		GC.getGame().setOption(GAMEOPTION_NO_TECH_TRADING, false); // It's on by default.
		TechTypes tech = NO_TECH, own = NO_TECH;
		for (int i = 0; i < GC.getNumTechInfos(); i++)
		{
			if (!GC.getTechInfo((TechTypes)i).isTrade() || !player(0).canResearch((TechTypes)i))
				continue;
			own = tech;
			tech = (TechTypes)i;
		}
		CHECK(tech != NO_TECH && own != NO_TECH);
		GET_TEAM((TeamTypes)0).setHasTech(tech, true, (PlayerTypes)0, false, false);
		GET_TEAM((TeamTypes)1).setHasTech(own, true, (PlayerTypes)1, false, false);
		CHECK(canTrade(0, 1, TRADE_TECHNOLOGIES, tech));
		CHECK(canTrade(1, 2, TRADE_TECHNOLOGIES, own));
		TradeData item;
		setTradeItem(&item, TRADE_TECHNOLOGIES, tech);
		CLinkList<TradeData> gift, nothing;
		gift.insertAtEnd(item);
		GC.getGame().implementDeal((PlayerTypes)0, (PlayerTypes)1, &gift, &nothing);
		CHECK(GET_TEAM((TeamTypes)1).isHasTech(tech));
		CHECK(!canTrade(1, 2, TRADE_TECHNOLOGIES, tech));
		GET_TEAM((TeamTypes)1).doTurn();
		CHECK_EQUAL(again, canTrade(1, 2, TRADE_TECHNOLOGIES, tech));
		CHECK(canTrade(1, 2, TRADE_TECHNOLOGIES, own));
		CHECK(canTrade(0, 2, TRADE_TECHNOLOGIES, tech));
	}
}

TEST(one_city_challenge)
{
	for (bool challenge : {false, true})
	{
		startFlatGame("ERA_INDUSTRIAL", challenge ? with({GAMEOPTION_ONE_CITY_CHALLENGE}) : TestEngine::GameRules());
		const UnitTypes settler = type<UnitTypes>("UNIT_SETTLER");
		CHECK(player(0).isHuman());
		CHECK(player(0).canFound(4, 8));
		player(0).found(4, 8);
		player(1).found(10, 8);
		player(1).found(10, 14);
		CvCity *own = player(0).getCapitalCity(), *other = player(1).getCapitalCity();
		own->setPopulation(5);
		own->setFood(0);
		CHECK_EQUAL(!challenge, player(0).canFound(4, 14));
		CHECK_EQUAL(!challenge, player(0).canTrain(settler));
		CHECK_EQUAL(!challenge, player(0).canReceiveTradeCity());
		// Computer players may still have several cities.
		CHECK(player(1).canFound(16, 14));
		CHECK(player(1).canTrain(settler));
		CHECK(player(1).canReceiveTradeCity());

		// There's no limit for wonders, except for more national ones.
		own->changeNumNationalWonders(2);
		other->changeNumNationalWonders(2);
		CHECK_EQUAL(!challenge, own->isNationalWondersMaxed());
		CHECK(other->isNationalWondersMaxed());
		own->changeNumNationalWonders(3);
		CHECK(own->isNationalWondersMaxed());

		// Conquered cities are destroyed.
		GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
		CvPlot* plot = at(10, 14);
		plot->getPlotCity()->setPopulation(6);
		plot->getPlotCity()->setHighestPopulation(6);
		plot->getPlotCity()->setCultureTimes100((PlayerTypes)1, 100000, true, true);
		player(0).acquireCity(plot->getPlotCity(), true, false, true);
		CHECK_EQUAL(challenge ? 1 : 2, player(0).getNumCities());
		CHECK_EQUAL(!challenge, plot->isCity());
	}
}

// A city that has been conquered can only return to its previous owner through culture with this option.
TEST(conquered_cities_can_return_to_their_previous_owner)
{
	for (bool returns : {true, false})
	{
		startFlatGame("ERA_CLASSICAL", returns ? with({GAMEOPTION_FLIPPING_AFTER_CONQUEST}) : TestEngine::GameRules());
		player(1).found(10, 8);
		CvCity* city = player(1).getCapitalCity();
		const CivicTypes dynasticism = type<CivicTypes>("CIVIC_DYNASTICISM"); // No city leaves an Autocracy.
		player(1).setCivics((CivicOptionTypes)GC.getCivicInfo(dynasticism).getCivicOptionType(), dynasticism);
		for (int i = 0; i < 20; i++)
			city->changeNumRevolts((PlayerTypes)2, 1);
		CHECK(city->canCultureFlip((PlayerTypes)2));
		city->setPreviousOwner((PlayerTypes)2);
		CHECK_EQUAL(returns, city->canCultureFlip((PlayerTypes)2));
		city->setPreviousOwner((PlayerTypes)0);
		CHECK(city->canCultureFlip((PlayerTypes)2));
	}
}

#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"
#include "CvReplayInfo.h"

// Only the game's .exe asks these questions, to draw the map, the diplomacy screen and the replay.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static void startWarGame(const char* era, int seed)
{
	startGame(era, seed);
	playTurns(6);
	if (!GET_TEAM((TeamTypes)0).isAtWar((TeamTypes)1))
		GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
}

TEST(soldiers_of_a_unit_die_one_after_the_other)
{
	startWarGame("ERA_MODERN", 16);
	std::map<int, int> priorities;
	int loop, units = 0;
	for (int i = 0; i < 4; i++)
		for (CvUnit* unit = player(i).firstUnit(&loop); unit; unit = player(i).nextUnit(&loop))
		{
			units++;
			CHECK_EQUAL(unit->getSubUnitCount(), unit->getSubUnitsAlive(0));
			CHECK_EQUAL(0, unit->getSubUnitsAlive(unit->maxHitPoints()));
			for (int damage = 1; damage < unit->maxHitPoints(); damage++)
			{
				CHECK(unit->getSubUnitsAlive(damage) >= 1);
				CHECK(unit->getSubUnitsAlive(damage) <= unit->getSubUnitsAlive(damage - 1));
			}
			CHECK_EQUAL(unit->getSubUnitsAlive(unit->getDamage()), unit->getSubUnitsAlive());
			CHECK(std::abs(unit->maxCombatStrFloat(NULL, NULL) * 100 - unit->maxCombatStr(NULL, NULL)) < 0.01);
			CHECK(std::abs(unit->airCurrCombatStrFloat(NULL) * 100 - unit->airCurrCombatStr(NULL)) < 0.01);
			CHECK(std::abs(unit->airMaxCombatStrFloat(NULL) * 100 - unit->airMaxCombatStr(NULL)) < 0.01);
			CHECK(!unit->isDefending());
			CHECK_EQUAL(unit->isFound(), unit->shouldShowFoundBorders());
			// Two kinds of units never share a priority, otherwise they flicker.
			const int kind = i * GC.getNumUnitInfos() + unit->getUnitType();
			CHECK_EQUAL(kind, priorities.emplace(unit->getRenderPriority(UNIT_SUB_ENTITY_NORMAL, 0, 10), kind).first->second);
		}
	CHECK(units > 20);
}

TEST(enemies_glow_in_our_land)
{
	startWarGame("ERA_MODERN", 17);
	const CvCity* capital = player(0).getCapitalCity();
	CvPlot* ours = plotXY(capital->getX(), capital->getY(), 1, 1);
	CHECK_EQUAL(0, (int)ours->getTeam());
	const CvCity* other = player(1).getCapitalCity();
	const UnitTypes infantry = type<UnitTypes>("UNIT_INFANTRY");
	CvUnit* enemy = player(1).initUnit(infantry, ours->getX(), ours->getY());
	CHECK(enemy->shouldShowEnemyGlow((TeamTypes)0));
	CHECK(!enemy->shouldShowEnemyGlow((TeamTypes)1));
	CHECK(!player(0).initUnit(infantry, capital->getX(), capital->getY())->shouldShowEnemyGlow((TeamTypes)0));
	CHECK(!player(1).initUnit(infantry, other->getX(), other->getY())->shouldShowEnemyGlow((TeamTypes)0));
	CHECK(!player(1).initUnit(type<UnitTypes>("UNIT_WORKER"), ours->getX(), ours->getY())->shouldShowEnemyGlow((TeamTypes)0));
	enemy->kill(true);
	CHECK(!enemy->shouldShowEnemyGlow((TeamTypes)0));
}

TEST(the_map_shows_cities_and_their_queues)
{
	startWarGame("ERA_RENAISSANCE", 18);
	GC.getGame().setActivePlayer((PlayerTypes)0);
	int loop, stars = 0;
	for (int i = 0; i < 4; i++)
		for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
		{
			stars += city->isStarCity();
			CHECK_EQUAL(GET_TEAM((TeamTypes)i).isAtWar((TeamTypes)0), city->getBarBackgroundColor().r > 0);
			CHECK_EQUAL(city->getOrderQueueLength(), city->getNumOrdersQueued());
			for (int j = 0; j < city->getNumOrdersQueued(); j++)
				CHECK(city->getOrderData(j).eOrderType != NO_ORDER);
			CHECK_EQUAL(NO_ORDER, city->getOrderData(city->getNumOrdersQueued()).eOrderType);
			CHECK_EQUAL(NO_ORDER, city->getOrderData(-1).eOrderType);
			CvWStringBuffer size;
			GAMETEXT.buildCityBillboardCitySizeString(size, city, NiColorA(1, 1, 1, 1));
			CHECK(std::wstring(size.getCString()).find(std::to_wstring(city->getPopulation())) != std::wstring::npos);
			std::vector<NiColorA> food, production;
			GAMETEXT.getCityBillboardFoodbarColors(city, food);
			GAMETEXT.getCityBillboardProductionbarColors(city, production);
			CHECK_EQUAL((int)NUM_INFOBAR_TYPES, (int)food.size());
			CHECK_EQUAL((int)NUM_INFOBAR_TYPES, (int)production.size());
		}
	CHECK_EQUAL(4, stars);
}

TEST(rivers_flow_around_their_plots)
{
	startGame("ERA_ANCIENT", 19);
	CvMap& map = GC.getMap();
	int rivers = 0;
	for (int i = 0; i < map.numPlots(); i++)
	{
		const CvPlot* plot = map.plotByIndex(i);
		rivers += plot->isRiverMask();
		if (plot->isNOfRiver() || plot->isWOfRiver())
			CHECK(plot->isRiverMask());
		// A river between two plots flows clockwise around one of them and counterclockwise around the other.
		const CvPlot* south = plotDirection(plot->getX(), plot->getY(), DIRECTION_SOUTH);
		const CvPlot* east = plotDirection(plot->getX(), plot->getY(), DIRECTION_EAST);
		if (south && plot->isNOfRiver())
			CHECK(plot->isRiverCrossingFlowClockwise(DIRECTION_SOUTH) != south->isRiverCrossingFlowClockwise(DIRECTION_NORTH));
		if (east && plot->isWOfRiver())
			CHECK(plot->isRiverCrossingFlowClockwise(DIRECTION_EAST) != east->isRiverCrossingFlowClockwise(DIRECTION_WEST));
		CHECK(plot->getAqueductSourceWeight() >= 0 && plot->getAqueductSourceWeight() <= 1);
	}
	CHECK_USUAL(rivers > 0);
}

TEST(the_diplomacy_screen_shows_civics_religion_and_enemies)
{
	startWarGame("ERA_RENAISSANCE", 20);
	const ReligionTypes religion = (ReligionTypes)0;
	player(1).getCapitalCity()->setHasReligion(religion, true, false);
	for (bool religious : {true, false})
	{
		player(1).setLastStateReligion(religious ? religion : NO_RELIGION);
		CvString button;
		CvWidgetDataStruct widget;
		GAMETEXT.getTradeScreenTitleIcon(button, widget, (PlayerTypes)1);
		CHECK_EQUAL(religious, !button.empty());
		if (religious)
			CHECK_EQUAL((int)religion, widget.m_iData1);
		CHECK(std::wstring(player(1).getStateReligionKey()) == (religious ? GC.getReligionInfo(religion).getTextKeyWide() : L"TXT_KEY_MISC_NO_STATE_RELIGION"));
	}
	std::vector<std::pair<CvString, CvWidgetDataStruct>> icons;
	GAMETEXT.getTradeScreenIcons(icons, (PlayerTypes)1);
	CHECK_EQUAL(GC.getNumCivicOptionInfos(), (int)icons.size());
	for (size_t i = 0; i < icons.size(); i++)
		CHECK_EQUAL((int)player(1).getCivics((CivicOptionTypes)i), icons[i].second.m_iData1);
	for (int i = 0; i < 4; i++)
	{
		const TeamTypes enemy = GET_TEAM((TeamTypes)i).AI_getWorstEnemy();
		CHECK(player(i).getWorstEnemyName() == (enemy == NO_TEAM ? CvWString(L"") : GET_TEAM(enemy).getName()));
		CHECK(!player(i).getBestAttackUnitName(0).empty());
	}
	// Each kind of item that can be in a list needs its own heading.
	std::set<std::wstring> headings;
	for (TradeableItems item : {TRADE_TECHNOLOGIES, TRADE_RESOURCES, TRADE_CITIES, TRADE_PEACE, TRADE_WAR, TRADE_EMBARGO, TRADE_CIVIC, TRADE_RELIGION})
	{
		CvWString heading;
		CvString icon;
		CHECK(player(0).getHeadingTradeString((PlayerTypes)1, item, heading, icon));
		CHECK(!heading.empty() && headings.insert(heading).second);
	}
}

TEST(a_replay_tells_the_story_of_the_game)
{
	startWarGame("ERA_CLASSICAL", 21);
	CvGame& game = GC.getGame();
	game.setActivePlayer((PlayerTypes)2);
	CvReplayInfo info;
	info.createInfo((PlayerTypes)2);
	CHECK_EQUAL(2, info.getActivePlayer());
	CHECK_EQUAL((int)player(2).getLeaderType(), (int)info.getLeader(-1));
	CHECK_EQUAL((int)NO_LEADER, (int)info.getLeader(info.getNumPlayers()));
	CHECK_EQUAL((int)player(2).getHandicapType(), (int)info.getDifficulty());
	CHECK_EQUAL((int)game.getStartEra(), (int)info.getEra());
	CHECK_EQUAL((int)game.getGameSpeedType(), (int)info.getGameSpeed());
	CHECK_EQUAL((int)GC.getMap().getWorldSize(), (int)info.getWorldSize());
	CHECK_EQUAL((int)NO_VICTORY, (int)info.getVictoryType());
	CHECK_EQUAL(GC.getMap().getGridWidth(), info.getMapWidth());
	CHECK_EQUAL(GC.getMap().getGridHeight(), info.getMapHeight());
	CHECK(!info.isMultiplayer());
	CHECK(info.getCivDescription() == player(2).getCivilizationDescription());
	CHECK_EQUAL(player(2).calculateScore(true, false), info.getNormalizedScore());
	for (int i = 0; i < NUM_GAMEOPTION_TYPES; i++)
		CHECK_EQUAL(game.isOption((GameOptionTypes)i), info.isGameOption((GameOptionTypes)i));
	for (int i = 0; i < GC.getNumVictoryInfos(); i++)
		CHECK_EQUAL(game.isVictoryValid((VictoryTypes)i), info.isVictoryCondition((VictoryTypes)i));
	for (int i = 0; i < 4; i++)
		for (int turn = info.getInitialTurn(); turn <= info.getFinalTurn(); turn++)
		{
			CHECK_EQUAL(player(i).getScoreHistory(turn), info.getPlayerScore(i, turn));
			CHECK_EQUAL(player(i).getIndustryHistory(turn), info.getPlayerIndustry(i, turn));
		}
	CHECK_EQUAL(0, info.getPlayerScore(0, info.getFinalTurn() + 1));
	CHECK_EQUAL(info.getPlayerScore(2, info.getFinalTurn()), info.getFinalScore());
	CHECK(info.getFinalScore() > 0);
	const uint messages = info.getNumReplayMessages();
	CHECK_EQUAL((int)game.getNumReplayMessages(), (int)messages);
	int last = 0;
	for (uint i = 0; i < messages; i++)
	{
		CHECK(info.getReplayMessageTurn(i) >= last);
		last = info.getReplayMessageTurn(i);
		CHECK_EQUAL((int)game.getReplayMessageType(i), (int)info.getReplayMessageType(i));
		CHECK_EQUAL((int)game.getReplayMessagePlayer(i), (int)info.getReplayMessagePlayer(i)); // nobody is missing in this game
		CHECK(std::wstring(info.getReplayMessageText(i)) == std::wstring(game.getReplayMessageText(i)));
	}
	// The war began last.
	CHECK_EQUAL(0, (int)info.getReplayMessagePlayer(messages - 1));
	CHECK_EQUAL(info.getFinalTurn(), info.getReplayMessageTurn(messages - 1));
	CHECK_EQUAL(-1, info.getReplayMessageTurn(messages));
	CHECK(info.getReplayMessageText(messages) == NULL);
	info.clearReplayMessageMap();
	CHECK_EQUAL(0, (int)info.getNumReplayMessages());
}

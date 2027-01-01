#include "engine/WholeGame.h"
#include "AI_Defines.h"

// How the AI chooses its long-term plans

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

struct Plans : CvPlayerAI
{
	static int strategies(CvPlayerAI& ai, int victories)
	{
		ai.*&Plans::m_iVictoryStrategyHash = victories;
		(ai.*&Plans::AI_updateStrategyHash)();
		return ai.*&Plans::m_iStrategyHash;
	}
};

// Every player gets one random number at the start. All its later "random" preferences come from it, a different one for every shift.
TEST(all_preferences_of_the_ai_are_random)
{
	startGame("ERA_ANCIENT", 3);
	const int players = 400;
	std::vector<int> odd(24);
	std::vector<std::set<int> > percentages(24);
	for (int i = 0; i < players; i++)
	{
		player(1).AI_initStrategyRand();
		for (int shift = 0; shift < 24; shift++)
		{
			const int number = player(1).AI_getStrategyRand(shift);
			CHECK(number >= 0);
			CHECK_EQUAL(number, player(1).AI_getStrategyRand(shift));
			odd[shift] += number % 2;
			percentages[shift].insert(number % 100);
		}
	}
	for (int shift = 0; shift < 24; shift++)
	{
		CHECK(odd[shift] > players * 35 / 100 && odd[shift] < players * 65 / 100);
		CHECK(percentages[shift].size() > 85); // of 100
	}
}

// At the end of the technology tree, those who can only win by force prepare their last war. (Those with a strong army do it anyway.)
TEST(cultural_players_dont_need_a_final_war)
{
	startGame("ERA_FUTURE", 4);
	playTurns(2);
	for (int i = 0; i < GC.getNumVictoryInfos(); i++)
		GC.getInitCore().setVictory((VictoryTypes)i, false);
	GC.getInitCore().setVictory(type<VictoryTypes>("VICTORY_CULTURAL"), true);
	GC.getInitCore().setVictory(type<VictoryTypes>("VICTORY_DOMINATION"), true);
	TechTypes future = NO_TECH;
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).isRepeat())
			future = (TechTypes)i;
		else
			team(1).setHasTech((TechTypes)i, true, (PlayerTypes)1, false, false);
	player(1).clearResearchQueue();
	CHECK(player(1).pushResearch(future));
	CHECK(player(1).isCurrentResearchRepeat());
	// Player 1 has the most land, but not the strength for a conquest.
	for (int other : {0, 2, 3})
		for (int i = 0; i < 60; i++)
			player(other).initUnit(type<UnitTypes>("UNIT_INFANTRY"), player(other).getCapitalCity()->getX(), player(other).getCapitalCity()->getY());
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (!plot->isOwned() && !plot->isWater())
			plot->setOwner((PlayerTypes)1, false, false);
	}
	CHECK(Plans::strategies(player(1), 0) & AI_STRATEGY_FINAL_WAR);
	CHECK(!(Plans::strategies(player(1), AI_VICTORY_CULTURE1) & AI_STRATEGY_FINAL_WAR));
}

// With the option Random Personalities, a leader behaves like another one. That goes for spying, too.
TEST(the_personality_decides_how_much_is_spent_on_espionage)
{
	const LeaderHeadTypes never = type<LeaderHeadTypes>("LEADER_BARBARIAN"), often = type<LeaderHeadTypes>("LEADER_STALIN");
	CHECK_EQUAL(0, GC.getLeaderHeadInfo(never).getEspionageWeight());
	for (LeaderHeadTypes leader : {never, often})
		for (LeaderHeadTypes personality : {never, often})
		{
			startGame("ERA_RENAISSANCE", 6);
			playTurns(5);
			team(1).meet((TeamTypes)2, false);
			team(2).changeEspionagePointsAgainstTeam((TeamTypes)1, 50000);
			team(1).AI_setWarPlan((TeamTypes)2, WARPLAN_PREPARING_TOTAL);
			player(1).setGold(5000);
			GC.getInitCore().setLeader((PlayerTypes)1, leader);
			player(1).setPersonalityType(personality);
			player(1).AI_doCommerce();
			CHECK_EQUAL(personality == often, player(1).getCommercePercent(COMMERCE_ESPIONAGE) > 0);
		}
}

// Units desert because there's no gold left. Then cities don't train any more of them, but look for buildings that bring gold.
TEST(bankrupt_ai_builds_what_brings_gold)
{
	for (bool strike : {false, true})
	{
		int units = 0, forGold = 0, all = 0;
		for (int seed = 1; seed <= 2; seed++)
		{
			startGame("ERA_MEDIEVAL", seed);
			playTurns(25);
			for (int i = 0; i < 4; i++)
			{
				CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
				if (strike)
					player.setGold(0);
				player.setStrike(strike);
				int loop;
				for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
				{
					if (city->isOccupation())
						continue;
					city->clearOrderQueue();
					((CvCityAI*)city)->AI_chooseProduction();
					all++;
					units += city->getProductionUnit() != NO_UNIT;
					if (city->getProductionBuilding() == NO_BUILDING)
						continue;
					const CvBuildingInfo& info = GC.getBuildingInfo(city->getProductionBuilding());
					forGold += info.getMaintenanceModifier() < 0 || info.getCommerceModifier(COMMERCE_GOLD) > 0 || info.getCommerceChange(COMMERCE_GOLD) > 0;
				}
			}
		}
		CHECK(all > 5);
		if (strike)
		{
			CHECK_EQUAL(0, units);
			CHECK_USUAL(forGold > all * 3 / 4);
		}
		else
			CHECK_USUAL(units > all / 4);
	}
}

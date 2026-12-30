#include "engine/HumanPlayer.h"
#include <algorithm>
#include <map>
#include <set>

// A human player who leaves all units, the production and the citizens to the computer.
class LazyPlayer
{
public:
	int improvementsBroughtBack; // plots that got an improvement again which had been replaced before
	int improvementsReplaced;
	int forestsRemoved;
	int improvementsBuilt;

	LazyPlayer(const char* era, int seed, int turnsBefore, bool careful)
		: improvementsBroughtBack(0), improvementsReplaced(0), forestsRemoved(0), improvementsBuilt(0), player(startGameFor(era, seed, turnsBefore)), human(seed)
	{
		player.setOption(PLAYEROPTION_SAFE_AUTOMATION, careful);
		player.setOption(PLAYEROPTION_LEAVE_FORESTS, careful);
	}

	void playTurns(int turns)
	{
		for (int i = 0; i < turns && player.isAlive(); i++)
		{
			automateEverything();
			std::map<CvPlot*, std::pair<int, int>> before;
			for (int j = 0; j < GC.getMap().numPlots(); j++)
			{
				CvPlot* plot = GC.getMap().plotByIndex(j);
				if (plot->getOwner() == player.getID() && !plot->isCity())
					before[plot] = std::make_pair(plot->getImprovementType(), plot->getFeatureType());
			}
			human.playTurns(1, 0);
			for (const auto& entry : before)
				if (entry.first->getOwner() == player.getID() && !entry.first->isCity())
					compare(*entry.first, (ImprovementTypes)entry.second.first, (FeatureTypes)entry.second.second);
		}
	}

private:
	CvPlayerAI& player;
	HumanPlayer human;
	std::map<CvPlot*, std::set<int>> replaced;

	static CvPlayerAI& startGameFor(const char* era, int seed, int turnsBefore)
	{
		startGame(era, seed, ONE_CONTINENT);
		::playTurns(turnsBefore);
		GC.getGame().setAIAutoPlay(0);
		return GET_PLAYER((PlayerTypes)0);
	}

	void automateEverything()
	{
		int loop;
		for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
		{
			std::vector<AutomateTypes> possible;
			for (int i = 0; i < NUM_AUTOMATE_TYPES; i++)
				if (unit->canAutomate((AutomateTypes)i))
					possible.push_back((AutomateTypes)i);
			if (!unit->isAutomated() && !possible.empty())
				unit->automate(possible[unit->getID() / 8192 % possible.size()]);
		}
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		{
			if (!city->isProductionAutomated())
				city->setProductionAutomated(true, false);
			if (!city->isCitizensAutomated())
				city->setCitizensAutomated(true);
		}
		if (player.getCurrentResearch() == NO_TECH && player.AI_bestTech(3) != NO_TECH)
			player.pushResearch(player.AI_bestTech(3), true);
		for (int percent = 0; percent <= 100; percent += 10)
		{
			player.setCommercePercent(COMMERCE_RESEARCH, 100 - percent);
			player.setCommercePercent(COMMERCE_GOLD, percent);
			if (player.calculateGoldRate() >= 0)
				break;
		}
	}

	void compare(CvPlot& plot, ImprovementTypes oldImprovement, FeatureTypes oldFeature)
	{
		const ImprovementTypes improvement = plot.getImprovementType();
		if (oldFeature != NO_FEATURE && plot.getFeatureType() == NO_FEATURE && GC.getFeatureInfo(oldFeature).getYieldChange(YIELD_PRODUCTION) > 0)
			forestsRemoved++;
		if (improvement == oldImprovement || improvement == NO_IMPROVEMENT)
			return;
		improvementsBuilt++;
		if (oldImprovement == NO_IMPROVEMENT || GC.getImprovementInfo(oldImprovement).getImprovementUpgrade() == improvement || oldImprovement == GC.getDefineINT("RUINS_IMPROVEMENT"))
			return;
		improvementsReplaced++;
		if (replaced[&plot].count(improvement))
			improvementsBroughtBack++;
		replaced[&plot].insert(oldImprovement);
	}
};

// Workers without other work replaced farms by workshops although the farm was better, and the other way round a few turns later.
// It still happens now and then when the city needs more or less food: 9 times in these games, and 22 times before.
TEST(automated_workers_rarely_undo_their_work)
{
	int built = 0, broughtBack = 0;
	for (int seed : {7, 14, 15})
	{
		LazyPlayer player("ERA_MODERN", seed, 20, false);
		player.playTurns(40);
		built += player.improvementsBuilt;
		broughtBack += player.improvementsBroughtBack;
	}
	if (getenv("SHOW_TURNS"))
		printf("built %d, brought back %d\n", built, broughtBack);
	CHECK(built > 60);
	CHECK(broughtBack < 15);
}

TEST(automated_workers_respect_the_options_of_the_player)
{
	for (const char* era : {"ERA_CLASSICAL", "ERA_RENAISSANCE"})
	{
		LazyPlayer player(era, 7, 5, true);
		player.playTurns(30);
		if (getenv("SHOW_TURNS"))
			printf("%s built %d, replaced %d, removed %d\n", era, player.improvementsBuilt, player.improvementsReplaced, player.forestsRemoved);
		CHECK(player.improvementsBuilt > 0);
		CHECK_EQUAL(0, player.improvementsReplaced);
		CHECK_EQUAL(0, player.forestsRemoved);
	}
}

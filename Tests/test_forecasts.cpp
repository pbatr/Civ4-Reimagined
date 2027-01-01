#include "engine/WholeGame.h"

// The city screen and the research bar say what happens in the next turn. It has to happen.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct Access : CvPlayer
{
	static void research(CvPlayer& p) { (p.*&Access::doResearch)(); }
	static void gold(CvPlayer& p) { (p.*&Access::doGold)(); }
};

struct PlotAccess : CvPlot
{
	static void grow(CvPlot& plot) { (plot.*&PlotAccess::doImprovementUpgrade)(); }
};

struct CityForecast
{
	int id, population, food, foodDifference, growthTurns, productionTurns, builtBefore;
	bool mayGrow, disorder, newChoice;
	OrderData order;
};

static int countBuilt(const CvCity& city, const OrderData& order)
{
	const CvPlayer& owner = GET_PLAYER(city.getOwner());
	switch (order.eOrderType)
	{
	case ORDER_TRAIN: return GC.getGame().getUnitCreatedCount((UnitTypes)order.iData1);
	case ORDER_CONSTRUCT: return city.getNumRealBuilding((BuildingTypes)order.iData1);
	case ORDER_CREATE: return GET_TEAM(owner.getTeam()).getProjectCount((ProjectTypes)order.iData1);
	default: return 0;
	}
}

static void checkForecasts(const char* era, int seed, int before, int turns, const TestEngine::GameRules& rules = TestEngine::GameRules())
{
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0;
	startGame(era, seed, ONE_CONTINENT, rules);
	playTurns(before);
	int grown = 0, finished = 0;
	for (int turn = 0; turn < turns; turn++)
	{
		playTurns(1);
		for (int i = 0; i < 4; i++)
		{
			CvPlayerAI& p = player(i);
			if (!p.isAlive())
				continue;

			const std::string who = "seed " + std::to_string(seed) + ", turn " + std::to_string(GC.getGame().getGameTurn()) + ", player " + std::to_string(i);
			const TechTypes tech = p.getCurrentResearch();
			if (turn == 0 && tech != NO_TECH && !p.isAnarchy() && !GC.getTechInfo(tech).isRepeat())
			{
				const int forecast = p.getResearchTurnsLeft(tech, true);
				int needed = 0;
				while (!GET_TEAM(p.getTeam()).isHasTech(tech) && needed < 1000)
				{
					for (int member = 0; member < 4; member++)
						if (player(member).isAlive() && player(member).getTeam() == p.getTeam() && player(member).getCurrentResearch() == tech)
							Access::research(player(member));
					needed++;
				}
				if (needed != forecast)
					failTest(__FILE__, __LINE__, who + ", " + GC.getTechInfo(tech).getType() + " needed " + std::to_string(needed) + " turns, but the forecast was " + std::to_string(forecast));
			}
			const int expectedGold = p.getGold() + p.calculateGoldRate();
			if (expectedGold >= 0)
			{
				Access::gold(p);
				CHECK_EQUAL(expectedGold, p.getGold());
			}

			// Every city of the player gets its turn on its own, so that nothing else changes in between.
			std::vector<int> ids;
			int loop;
			for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
				ids.push_back(city->getID());
			for (const int id : ids)
			{
				CvCity* city = p.getCity(id);
				if (!city || !city->headOrderQueueNode())
					continue;
				city->AI_doTurn(); // An AI may move its citizens before its city grows.
				CityForecast f;
				f.population = city->getPopulation();
				f.food = city->getFood();
				f.foodDifference = city->foodDifference();
				f.growthTurns = city->getFoodTurnsLeft();
				f.mayGrow = !city->AI_isEmphasizeAvoidGrowth() && city->angryPopulation(1) == 0;
				f.order = city->headOrderQueueNode()->m_data;
				f.productionTurns = city->isProductionProcess() ? INT_MAX : city->getProductionTurnsLeft();
				f.builtBefore = countBuilt(*city, f.order);
				f.disorder = city->isDisorder();
				f.newChoice = city->AI_isChooseProductionDirty() || (city->getProduction() == 0 && p.getNumCities() <= 2); // The AI may start something else first, also when a small empire grows.
				const bool full = f.food >= city->growthThreshold(); // The AI has waited for happiness.
				const std::string name = who + ", city " + std::to_string(id) + ": ";
				const int gold = p.getGold();
				const int anger = city->getHurryAngerTimer();
				city->doTurn();
				city = p.getCity(id);
				if (!city)
					continue;
				const bool hurried = city->getHurryAngerTimer() > anger || p.getGold() < gold;
				if (f.foodDifference > 0 && f.growthTurns == 1 && f.mayGrow && !hurried)
				{
					grown++;
					if (city->getPopulation() <= f.population)
						failTest(__FILE__, __LINE__, name + "should have grown");
				}
				if (city->getPopulation() > f.population && !full && !(f.foodDifference > 0 && f.growthTurns == 1))
					failTest(__FILE__, __LINE__, name + "has grown, but the forecast was " + std::to_string(f.growthTurns) + " turns");
				const bool built = countBuilt(*city, f.order) > f.builtBefore;
				if (f.productionTurns == 1 && !f.disorder && !f.newChoice)
				{
					finished++;
					if (!built)
						failTest(__FILE__, __LINE__, name + "should have finished order " + std::to_string(f.order.eOrderType) + "/" + std::to_string(f.order.iData1));
				}
				if (built && f.productionTurns != 1 && !hurried && f.order.eOrderType != ORDER_TRAIN) // units can also come from elsewhere
					failTest(__FILE__, __LINE__, name + "has finished order " + std::to_string(f.order.eOrderType) + "/" + std::to_string(f.order.iData1) + ", but the forecast was " + std::to_string(f.productionTurns) + " turns");
			}
		}
	}
	CHECK_USUAL(grown > 0);
	CHECK_USUAL(finished > 0);
}

TEST(forecasts_in_an_ancient_game) { checkForecasts("ERA_ANCIENT", 2, 30, 15); }
TEST(forecasts_in_a_medieval_game) { checkForecasts("ERA_MEDIEVAL", 5, 3, 15); }
TEST(forecasts_for_teams)
{
	TestEngine::GameRules rules;
	rules.playersPerTeam = 2;
	checkForecasts("ERA_CLASSICAL", 5, 3, 10, rules);
}
TEST(forecasts_in_a_modern_game) { checkForecasts("ERA_MODERN", 8, 2, 8); }

// A cottage says how many turns it needs to become a hamlet, also after nobody owns the land anymore.
TEST(growing_improvements_need_the_announced_turns)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	CvPlayerAI& china = player(0);
	china.changeImprovementUpgradeRateModifier(-china.getImprovementUpgradeRateModifier()); // Autocracy
	CvCity* city = china.initCity(8, 8, true, true);
	CvPlot* plot = GC.getMap().plot(9, 8);
	for (int modifier : {0, 50, -50, 33})
	{
		china.changeImprovementUpgradeRateModifier(modifier);
		plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_COTTAGE"));
		city->setWorkingPlot(plot, true);
		CHECK(plot->isBeingWorked());
		while (GC.getImprovementInfo(plot->getImprovementType()).getImprovementUpgrade() != NO_IMPROVEMENT)
		{
			const ImprovementTypes before = plot->getImprovementType();
			for (int turns = plot->getUpgradeTimeLeft(before, china.getID()); turns > 0; turns--)
			{
				CHECK_EQUAL(plot->getUpgradeTimeLeft(before, china.getID()), turns);
				CHECK(plot->getImprovementType() == before);
				PlotAccess::grow(*plot);
			}
			CHECK(plot->getImprovementType() == GC.getImprovementInfo(before).getImprovementUpgrade());
		}
		china.changeImprovementUpgradeRateModifier(-modifier);
	}

	const ImprovementTypes cottage = type<ImprovementTypes>("IMPROVEMENT_COTTAGE");
	plot->setImprovementType(cottage);
	for (int turn = 0; turn < 5; turn++)
		PlotAccess::grow(*plot);
	CHECK_EQUAL(plot->getUpgradeTimeLeft(cottage, china.getID()), GC.getGame().getImprovementUpgradeTime(cottage) - 5);
	CHECK_EQUAL(plot->getUpgradeTimeLeft(cottage, NO_PLAYER), GC.getGame().getImprovementUpgradeTime(cottage) - 5);
}

// Two members of a team research the same technology. One of them learns faster because other teams already know it.
TEST(research_left_over_by_a_partner)
{
	TestEngine::GameRules rules;
	rules.playersPerTeam = 2;
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE", "CIVILIZATION_INCA", "CIVILIZATION_ETHIOPIA"}, "ERA_ANCIENT", 20, 1, rules);
	const TechTypes tech = type<TechTypes>("TECH_AGRICULTURE");
	for (int i = 0; i < 2; i++)
		GET_TEAM((TeamTypes)i).setHasTech(tech, false, (PlayerTypes)(2 * i), false, false);
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	GET_TEAM((TeamTypes)1).setHasTech(tech, true, (PlayerTypes)2, false, false);
	player(1).changeCatchUpTechModifier(100);
	CHECK(player(1).calculateResearchModifier(tech) > player(0).calculateResearchModifier(tech));
	for (int i = 0; i < 2; i++)
	{
		player(i).found(5 + 8 * i, 5);
		player(i).pushResearch(tech, true);
		player(i).setOverflowResearch(i * GET_TEAM((TeamTypes)0).getResearchCost(tech) / 3);
		CHECK_EQUAL(tech, player(i).getCurrentResearch());
	}
	const int forecast = player(0).getResearchTurnsLeft(tech, true);
	CHECK_EQUAL(forecast, player(1).getResearchTurnsLeft(tech, true));
	int needed = 0;
	while (!GET_TEAM((TeamTypes)0).isHasTech(tech) && needed < 1000)
	{
		for (int i = 0; i < 2; i++)
			Access::research(player(i));
		needed++;
	}
	CHECK_EQUAL(needed, forecast);
}

// Financial leaders get more commerce from Currency on, no matter who in the team discovers it.
TEST(a_partner_discovers_the_technology_of_a_trait)
{
	const TraitTypes financial = type<TraitTypes>("TRAIT_FINANCIAL");
	const TechTypes tech = (TechTypes)GC.getTraitInfo(financial).getPrereqTech();
	CHECK_EQUAL(type<TechTypes>("TECH_CURRENCY"), tech);
	const char* civilization = NULL;
	for (int i = 0; i < GC.getNumCivilizationInfos() && !civilization; i++)
		for (int j = 0; j < GC.getNumLeaderHeadInfos(); j++)
			if (GC.getCivilizationInfo((CivilizationTypes)i).isPlayable() && GC.getCivilizationInfo((CivilizationTypes)i).isLeaders(j))
			{
				if (GC.getLeaderHeadInfo((LeaderHeadTypes)j).hasTrait(financial))
					civilization = GC.getCivilizationInfo((CivilizationTypes)i).getType();
				break;
			}
	CHECK(civilization != NULL);
	for (int discoverer = 0; discoverer < 2; discoverer++)
	{
		TestEngine::GameRules rules;
		rules.playersPerTeam = 2;
		TestEngine::newGame({"CIVILIZATION_INCA", civilization, "CIVILIZATION_ETHIOPIA", "CIVILIZATION_ZULU"}, "ERA_ANCIENT", 20, 1, rules);
		CHECK(player(1).hasTrait(financial));
		CHECK_EQUAL(0, player(1).getExtraYieldThreshold(YIELD_COMMERCE));
		GET_TEAM((TeamTypes)0).setHasTech(tech, true, (PlayerTypes)discoverer, false, false);
		CHECK_EQUAL(GC.getTraitInfo(financial).getExtraYieldThreshold(YIELD_COMMERCE), player(1).getExtraYieldThreshold(YIELD_COMMERCE));
		CHECK_EQUAL(player(0).hasTrait(financial), player(0).getExtraYieldThreshold(YIELD_COMMERCE) > 0);
	}
}

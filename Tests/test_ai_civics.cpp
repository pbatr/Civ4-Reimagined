#include "engine/WholeGame.h"

// To compare civics, the AI applies them for a moment. As long as it doesn't adopt any, nothing may be left of that.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct Access : CvPlayerAI
{
	static void considerCivics(CvPlayerAI& p) { (p.*&Access::AI_doCivics)(); }
};

static std::string civics(const CvPlayer& p)
{
	std::string result;
	for (int option = 0; option < GC.getNumCivicOptionInfos(); option++)
		result += std::string(GC.getCivicInfo(p.getCivics((CivicOptionTypes)option)).getType()) + " ";
	return result;
}

static void adopt(CvPlayer& p, const char* name)
{
	const CivicTypes civic = type<CivicTypes>(name);
	p.setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
}

// Returns whether the AI has kept its civics.
static bool considerCivics(int i)
{
	CvPlayerAI& p = player(i);
	const std::string before = civics(p);
	p.changeRevolutionTimer(-p.getRevolutionTimer());
	p.AI_setCivicTimer(0);
	SavedGame old, now;
	GC.getGame().updateTradeRoutes(); // Trying out a civic updates them too.
	calculateCityRanks(); // which are only calculated when somebody needs them
	saveGame(old);
	Access::considerCivics(p);
	if (before != civics(p) || p.getRevolutionTimer() > 0 || p.isAnarchy())
		return false;
	p.AI_setCivicTimer(0);
	calculateCityRanks();
	saveGame(now);
	checkEqual(old, now, "player " + std::to_string(i) + " with " + before);
	return true;
}

static void compareCivics(const char* era, int seed, int turns)
{
	startGame(era, seed);
	int kept = 0;
	for (int turn = 0; turn < turns; turn++)
	{
		playTurns(2);
		for (int i = 0; i < 4; i++)
			if (player(i).isAlive() && player(i).getNumCities() > 0 && !player(i).isAnarchy())
				kept += considerCivics(i);
	}
	CHECK(kept > turns);
}

TEST(comparing_civics_changes_nothing_in_a_classical_game) { compareCivics("ERA_CLASSICAL", 3, 15); }
TEST(comparing_civics_changes_nothing_in_a_renaissance_game) { compareCivics("ERA_RENAISSANCE", 4, 12); }
TEST(comparing_civics_changes_nothing_in_a_modern_game) { compareCivics("ERA_MODERN", 5, 8); }

// Applies a civic the way the AI does while it compares civics.
struct Trial : CvPlayerAI
{
	static void set(CvPlayerAI& p, bool comparing) { p.*&Trial::m_bComparingCivics = comparing; }
	static void process(CvPlayerAI& p, CivicTypes civic, int change) { (p.*&Trial::processCivics)(civic, change); }
};

static void tryOut(CvPlayerAI& p, const char* name)
{
	const CivicTypes civic = type<CivicTypes>(name);
	const CivicTypes current = p.getCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType());
	Trial::set(p, true);
	Trial::process(p, current, -1);
	Trial::process(p, civic, 1);
	Trial::process(p, civic, -1);
	Trial::process(p, current, 1);
	Trial::set(p, false);
}

static std::vector<int> units(const CvPlayer& p)
{
	std::vector<int> result;
	int loop;
	for (CvUnit* unit = p.firstUnit(&loop); unit; unit = p.nextUnit(&loop))
		result.push_back(unit->getID());
	return result;
}

TEST(comparing_civics_neither_frees_slaves_nor_replaces_workers)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ROME"});
	CvPlayerAI& rome = player(1);
	CvCity* city = rome.initCity(12, 12, true, true);
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_PALACE"), 1);
	adopt(rome, "CIVIC_SLAVERY");
	adopt(rome, "CIVIC_BUREAUCRACY");
	rome.initUnit(type<UnitTypes>("UNIT_SLAVE"), 12, 12);
	rome.setSlaveThreshold(777);
	int workers = 0, loop;
	for (CvUnit* unit = rome.firstUnit(&loop); unit; unit = rome.nextUnit(&loop))
		workers += unit->isFreeWorker();
	CHECK_EQUAL(2, workers);
	const TechTypes liberalism = type<TechTypes>("TECH_LIBERALISM");
	GET_TEAM(rome.getTeam()).setTechBoosted(liberalism, (PlayerTypes)1, false); // The AI usually starts with all of them.
	const std::vector<int> before = units(rome);
	for (const char* civic : {"CIVIC_TRIBALISM", "CIVIC_VASSALAGE", "CIVIC_DIRECT_RULE", "CIVIC_AGRARIANISM"})
		tryOut(rome, civic);
	CHECK(before == units(rome));
	CHECK_EQUAL(777, rome.getNewSlaveThreshold());
	CHECK(!GET_TEAM(rome.getTeam()).isTechBoosted(liberalism));
	CHECK_EQUAL(2, rome.getFreeWorkers());

	// If the AI really adopts the civics, the slaves are free and the workers leave.
	adopt(rome, "CIVIC_TRIBALISM");
	adopt(rome, "CIVIC_DIRECT_RULE");
	CHECK_EQUAL((int)before.size() - 3, rome.getNumUnits());
	CHECK(GET_TEAM(rome.getTeam()).isTechBoosted(liberalism));
}

TEST(france_has_no_revolution_while_it_compares_civics)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	CvPlayerAI& france = player(1);
	france.initCity(12, 12, true, true)->setNumRealBuilding(type<BuildingTypes>("BUILDING_PALACE"), 1);
	for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
		if (GC.getTechInfo((TechTypes)tech).getEra() <= type<EraTypes>("ERA_INDUSTRIAL"))
			for (int i = 0; i < 2; i++)
				GET_TEAM((TeamTypes)i).setHasTech((TechTypes)tech, true, (PlayerTypes)i, false, false);
	GC.getGame().enableIdeologies(true);
	france.setIsFrenchRevolution(true);
	for (const char* civic : {"CIVIC_DYNASTICISM", "CIVIC_REPRESENTATION", "CIVIC_TRIBALISM", "CIVIC_FREE_MARKET"})
		adopt(france, civic);
	CHECK_EQUAL(IDEOLOGY_CONSERVATISM, france.getIdeology());
	const std::vector<int> before = units(france);
	tryOut(france, "CIVIC_REPUBLIC");
	CHECK(before == units(france));
	CHECK(!france.isGoldenAge());
	CHECK(france.isFrenchRevolution());
	CHECK_EQUAL(IDEOLOGY_CONSERVATISM, france.getIdeology());

	adopt(france, "CIVIC_REPUBLIC");
	CHECK_EQUAL(IDEOLOGY_LIBERALISM, france.getIdeology());
	CHECK_EQUAL((int)before.size() + 1, france.getNumUnits());
	CHECK(france.isGoldenAge());
	CHECK(!france.isFrenchRevolution());
}

// The game caps the value of a resource at 100%, no matter how many of them there are.
TEST(the_ai_values_a_better_resource_ratio_only_up_to_the_cap)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_MEDIEVAL");
	CvPlayerAI& p = player(0);
	CvCity* city = p.initCity(5, 5, false, false);
	city->setPopulation(20);
	p.changeTechValue(20 * 50 - p.getTechValue());
	p.updateBonusRatio(true);
	CHECK_EQUAL(p.getBonusRatio(), 50);
	CHECK_EQUAL(p.AI_getBonusRatioModfierValue(100), 0); // no resources

	const std::vector<std::vector<const char*>> groups = {{"BONUS_IRON", "BONUS_HORSE", "BONUS_COPPER"}, {"BONUS_SILK", "BONUS_FUR", "BONUS_GEMS", "BONUS_WHEAT", "BONUS_CORN"}};
	for (const auto& group : groups)
	{
		for (const char* bonus : group)
			city->changeNumBonuses(type<BonusTypes>(bonus), 1);
		const int one = p.AI_getBonusRatioModfierValue(100);
		for (const char* bonus : group)
			city->changeNumBonuses(type<BonusTypes>(bonus), 1);
		const int two = p.AI_getBonusRatioModfierValue(100);
		for (const char* bonus : group)
			city->changeNumBonuses(type<BonusTypes>(bonus), -2);
		if (getenv("SHOW_TURNS"))
			printf("%s: one %d, two %d\n", group[0], one, two);
		CHECK(one > 0 || group[0] == std::string("BONUS_IRON")); // Strategic resources only count in larger empires.
		CHECK_EQUAL(two, 0); // Two of them already have the full value.
	}
}

// Great people come from the best cities. The AI used the three worst ones.
TEST(the_ai_looks_at_the_best_cities_for_great_people)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_RENAISSANCE", 40);
	CvPlayerAI& p = player(0);
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_CHRISTIANITY");
	std::vector<CvCity*> cities;
	for (int i = 0; i < 6; i++)
	{
		cities.push_back(p.initCity(5 + 5 * i, 5, false, false));
		cities.back()->setHasReligion(religion, true, false, false);
	}
	const CivicTypes scholasticism = type<CivicTypes>("CIVIC_SCHOLASTICISM"), autocracy = type<CivicTypes>("CIVIC_AUTOCRACY");
	const int before = p.AI_civicValue(scholasticism), autocracyBefore = p.AI_civicValue(autocracy);
	cities[4]->changeBaseGreatPeopleRate(40);
	if (getenv("SHOW_TURNS"))
		printf("scholasticism %d -> %d, autocracy %d -> %d\n", before, p.AI_civicValue(scholasticism), autocracyBefore, p.AI_civicValue(autocracy));
	CHECK(p.AI_civicValue(scholasticism) > before + 20); // more great people
	CHECK(p.AI_civicValue(autocracy) < autocracyBefore - 20); // no great people
}

TEST(mercenaries_do_not_replace_resources_of_the_future)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_CLASSICAL");
	CvPlayerAI& p = player(0);
	CvCity* city = p.initCity(5, 5, false, false);
	const TechTypes horses = (TechTypes)GC.getBonusInfo(type<BonusTypes>("BONUS_HORSE")).getTechReveal();
	GET_TEAM((TeamTypes)0).setHasTech(horses, true, (PlayerTypes)0, false, false);
	const CivicTypes mercenaries = type<CivicTypes>("CIVIC_MERCENARIES");
	const int before = p.AI_civicValue(mercenaries);
	for (const char* bonus : {"BONUS_OIL", "BONUS_URANIUM", "BONUS_ALUMINUM", "BONUS_COAL"})
	{
		CHECK(!GET_TEAM((TeamTypes)0).isHasTech((TechTypes)GC.getBonusInfo(type<BonusTypes>(bonus)).getTechReveal()));
		city->changeNumBonuses(type<BonusTypes>(bonus), 1);
	}
	CHECK_EQUAL(p.AI_civicValue(mercenaries), before);
	if (getenv("SHOW_TURNS"))
		printf("mercenaries %d, horses %d\n", before, p.AI_baseBonusVal(type<BonusTypes>("BONUS_HORSE"), true));
	city->changeNumBonuses(type<BonusTypes>("BONUS_HORSE"), 1);
	CHECK(p.AI_civicValue(mercenaries) < before);
}

// When the AI compares civics, it takes out the current one first. What it was must not matter for the value of the others.
static void compareValues(const char* era, int seed)
{
	startGame(era, seed);
	playTurns(3);
	connectEverybody();
	preventBankruptcy();
	int compared = 0;
	std::set<std::string> wrong;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& p = player(i);
		for (int option = 0; option < GC.getNumCivicOptionInfos(); option++)
		{
			const CivicTypes original = p.getCivics((CivicOptionTypes)option);
			std::map<int, std::pair<int, int>> first; // civic -> value, and the current civic at that time
			for (int current = 0; current < GC.getNumCivicInfos(); current++)
			{
				if (GC.getCivicInfo((CivicTypes)current).getCivicOptionType() != option)
					continue;
				p.setCivics((CivicOptionTypes)option, (CivicTypes)current);
				Trial::set(p, true);
				Trial::process(p, (CivicTypes)current, -1);
				for (int civic = 0; civic < GC.getNumCivicInfos(); civic++)
				{
					if (civic == current || GC.getCivicInfo((CivicTypes)civic).getCivicOptionType() != option)
						continue;
					const int value = p.AI_civicValue((CivicTypes)civic);
					compared++;
					if (!first.count(civic))
						first[civic] = {value, current};
					else if (first[civic].first != value)
						wrong.insert(std::string(GC.getCivicInfo((CivicTypes)civic).getType()) + " is worth " + std::to_string(value) + " instead of " + GC.getCivicInfo((CivicTypes)current).getType()
							+ ", but " + std::to_string(first[civic].first) + " instead of " + GC.getCivicInfo((CivicTypes)first[civic].second).getType());
				}
				Trial::process(p, (CivicTypes)current, 1);
				Trial::set(p, false);
			}
			p.setCivics((CivicOptionTypes)option, original);
		}
	}
	CHECK(compared > 100);
	for (const std::string& entry : wrong)
		failTest(__FILE__, __LINE__, entry);
}

TEST(values_of_civics_do_not_depend_on_the_current_one_in_an_ancient_game) { compareValues("ERA_ANCIENT", 3); }
TEST(values_of_civics_do_not_depend_on_the_current_one_in_a_renaissance_game) { compareValues("ERA_RENAISSANCE", 4); }
TEST(values_of_civics_do_not_depend_on_the_current_one_in_a_modern_game) { compareValues("ERA_MODERN", 5); }

// Dynasticism prevents all unhappiness in the capital. An unhappy capital makes it more valuable, even if it is already in use.
// The AI first rates the current civic while it has an effect, and then again without it.
TEST(ai_remembers_why_it_needs_dynasticism)
{
	const CivicTypes dynasticism = type<CivicTypes>("CIVIC_DYNASTICISM");
	const int happiness = GC.getCivicInfo(dynasticism).getExtraHappiness();
	int compared = 0;
	for (int seed = 4; seed < 8; seed++)
	{
		startGame("ERA_MEDIEVAL", seed);
		playTurns(5);
		for (int i = 1; i < 4; i++)
		{
			CvPlayerAI& p = player(i);
			CvCity* capital = p.getCapitalCity();
			adopt(p, "CIVIC_DYNASTICISM");
			if (!capital || capital->isNoUnhappiness() || p.getNoCapitalUnhappinessCount() != 1)
				continue;
			int inUse[2], without[2];
			for (int unhappy = 0; unhappy < 2; unhappy++)
			{
				capital->changeExtraHappiness(-10 * unhappy);
				inUse[unhappy] = p.AI_civicValue(dynasticism, false, true, happiness);
				Trial::set(p, true);
				Trial::process(p, dynasticism, -1);
				without[unhappy] = p.AI_civicValue(dynasticism, false, true, 0);
				Trial::process(p, dynasticism, 1);
				Trial::set(p, false);
			}
			CHECK(without[1] > without[0]);
			CHECK_EQUAL(without[1] - without[0], inUse[1] - inUse[0]);
			compared++;

			// Babylon's capital is never unhappy anyway.
			capital->changeExtraHappiness(10);
			p.changeNoCapitalUnhappinessCount(1);
			CHECK(p.AI_civicValue(dynasticism, false, true, happiness) <= inUse[0] - capital->getPopulation());
			Trial::set(p, true);
			Trial::process(p, dynasticism, -1);
			const int babylon = p.AI_civicValue(dynasticism, false, true, 0);
			CHECK(babylon <= without[0] - capital->getPopulation());
			capital->changeExtraHappiness(-10);
			CHECK_EQUAL(babylon, p.AI_civicValue(dynasticism, false, true, 0));
			capital->changeExtraHappiness(10);
			Trial::process(p, dynasticism, 1);
			Trial::set(p, false);
			p.changeNoCapitalUnhappinessCount(-1);
		}
	}
	CHECK(compared >= 6);
}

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
	const int goldTarget = p.AI_getExtraGoldTarget();
	SavedGame old, now;
	GC.getGame().updateTradeRoutes(); // Trying out a civic updates them too.
	calculateCityRanks(); // which are only calculated when somebody needs them
	GC.getGame().updateIdeologyCount(); // like this number
	saveGame(old);
	Access::considerCivics(p);
	if (before != civics(p) || p.getRevolutionTimer() > 0 || p.isAnarchy())
		return false;
	p.AI_setCivicTimer(0);
	p.AI_setExtraGoldTarget(goldTarget); // The AI may start to save gold for better civics.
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
	for (const char* civic : {"CIVIC_CASTE_SYSTEM", "CIVIC_VASSALAGE", "CIVIC_DIRECT_RULE", "CIVIC_MANORIALISM"})
		tryOut(rome, civic);
	CHECK(before == units(rome));
	CHECK_EQUAL(777, rome.getNewSlaveThreshold());
	CHECK(!GET_TEAM(rome.getTeam()).isTechBoosted(liberalism));
	CHECK_EQUAL(2, rome.getFreeWorkers());

	// If the AI really adopts the civics, the slaves are free and the workers leave.
	adopt(rome, "CIVIC_CASTE_SYSTEM");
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
	france.setIsFrenchRevolution(true);
	for (const char* civic : {"CIVIC_DYNASTICISM", "CIVIC_REPRESENTATION", "CIVIC_CASTE_SYSTEM", "CIVIC_FREE_MARKET"})
		adopt(france, civic);
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, france.getIdeology());
	const std::vector<int> before = units(france);
	tryOut(france, "CIVIC_REPUBLIC");
	CHECK(before == units(france));
	CHECK(!france.isGoldenAge());
	CHECK(france.isFrenchRevolution());
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, france.getIdeology());

	adopt(france, "CIVIC_REPUBLIC");
	france.checkFrenchRevolution(); // happens after the whole change of civics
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
	const CivicTypes scholasticism = type<CivicTypes>("CIVIC_SCHOLASTICISM"), oneParty = type<CivicTypes>("CIVIC_ONE_PARTY_STATE");
	const int before = p.AI_civicValue(scholasticism), onePartyBefore = p.AI_civicValue(oneParty);
	cities[4]->changeBaseGreatPeopleRate(40);
	if (getenv("SHOW_TURNS"))
		printf("scholasticism %d -> %d, one party %d -> %d\n", before, p.AI_civicValue(scholasticism), onePartyBefore, p.AI_civicValue(oneParty));
	CHECK(p.AI_civicValue(scholasticism) > before + 20); // more great people
	CHECK(p.AI_civicValue(oneParty) < onePartyBefore - 5); // fewer great people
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

// Copper and iron are mostly for the same units. If both are missing, mercenaries don't help twice.
TEST(mercenaries_replace_only_the_best_missing_resource)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_CLASSICAL");
	CvPlayerAI& p = player(0);
	CvCity* city = p.initCity(5, 5, false, false);
	int values[2];
	for (int i = 0; i < 2; i++)
	{
		const BonusTypes bonus = type<BonusTypes>(i == 0 ? "BONUS_COPPER" : "BONUS_IRON");
		GET_TEAM((TeamTypes)0).setHasTech((TechTypes)GC.getBonusInfo(bonus).getTechReveal(), true, (PlayerTypes)0, false, false);
	}
	city->changeNumBonuses(type<BonusTypes>("BONUS_HORSE"), 1);
	for (int i = 0; i < 2; i++)
		values[i] = p.AI_baseBonusVal(type<BonusTypes>(i == 0 ? "BONUS_COPPER" : "BONUS_IRON"), true);
	const BonusTypes best = type<BonusTypes>(values[0] > values[1] ? "BONUS_COPPER" : "BONUS_IRON");
	const BonusTypes other = type<BonusTypes>(values[0] > values[1] ? "BONUS_IRON" : "BONUS_COPPER");
	const CivicTypes mercenaries = type<CivicTypes>("CIVIC_MERCENARIES");
	const int before = p.AI_civicValue(mercenaries);
	if (getenv("SHOW_TURNS"))
		printf("copper %d, iron %d, mercenaries %d\n", values[0], values[1], before);
	CHECK(values[0] > 0 && values[1] > 0 && values[0] != values[1]);
	city->changeNumBonuses(other, 1);
	CHECK_EQUAL(p.AI_civicValue(mercenaries), before);
	city->changeNumBonuses(best, 1);
	CHECK(p.AI_civicValue(mercenaries) < before);
}

struct Victory : CvPlayerAI
{
	static void aim(CvPlayerAI& p, int strategy) { p.*&Victory::m_iVictoryStrategyHash = strategy; }
};

static CvCity* bigCity(int population)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	player(0).found(5, 5);
	CvCity* city = GC.getMap().plot(5, 5)->getPlotCity();
	city->setPopulation(population);
	return city;
}

TEST(the_ai_values_slots_that_a_civic_would_double)
{
	CvCity* city = bigCity(10);
	CvPlayerAI& p = player(0);
	const CivicTypes caste = type<CivicTypes>("CIVIC_CASTE_SYSTEM"), slavery = type<CivicTypes>("CIVIC_SLAVERY");
	const SpecialistTypes artist = type<SpecialistTypes>("SPECIALIST_ARTIST");
	const int before = p.AI_civicValue(caste), other = p.AI_civicValue(slavery);
	city->changeMaxSpecialistCount(artist, 1);
	CHECK_EQUAL(0, city->getSpecialistCount(artist)); // Nobody works there yet.
	const int one = p.AI_civicValue(caste);
	CHECK(one > before);
	city->changeMaxSpecialistCount(artist, 1);
	const int two = p.AI_civicValue(caste);
	CHECK(two > one);
	city->changeMaxSpecialistCount(artist, 5);
	CHECK_EQUAL(two, p.AI_civicValue(caste)); // not enough citizens for more
	CHECK_EQUAL(other, p.AI_civicValue(slavery));
}

TEST(great_people_count_more_for_some_victories_whether_a_civic_helps_or_hurts)
{
	bigCity(10);
	CvPlayerAI& p = player(0);
	const CivicTypes individualism = type<CivicTypes>("CIVIC_INDIVIDUALISM"), oneParty = type<CivicTypes>("CIVIC_ONE_PARTY_STATE");
	Victory::aim(p, 0);
	const int helps = p.AI_civicValue(individualism), hurts = p.AI_civicValue(oneParty);
	Victory::aim(p, AI_VICTORY_CULTURE2);
	CHECK(p.AI_civicValue(individualism) > helps);
	CHECK(p.AI_civicValue(oneParty) < hurts);
}

// A civ whose ideology the AI can choose, in the middle of a modern game
static CvPlayerAI& reformer(const std::vector<const char*>& names)
{
	startGame("ERA_MODERN", 5);
	playTurns(1);
	CvPlayerAI& p = player(0);
	for (const char* tech : {"TECH_UTOPIA", "TECH_LIBERALISM", "TECH_ASSEMBLY_LINE", "TECH_FASCISM", "TECH_MEDICINE"})
		GET_TEAM(p.getTeam()).setHasTech(type<TechTypes>(tech), true, p.getID(), false, false);
	for (const char* name : names)
		adopt(p, name);
	p.updateIdeology();
	p.setHasFreeCivicChange(true);
	return p;
}

static IdeologyTypes reform(CvPlayerAI& p)
{
	p.changeRevolutionTimer(-p.getRevolutionTimer());
	p.AI_setCivicTimer(0);
	Access::considerCivics(p);
	return p.getIdeology();
}

TEST(the_ai_gets_the_ideology_that_it_wants_after_a_crisis)
{
	const std::vector<const char*> monarchy = {"CIVIC_DYNASTICISM", "CIVIC_ABSOLUTISM", "CIVIC_MANORIALISM", "CIVIC_FREE_MARKET"};
	int changed = 0;
	for (int i = 0; i < 3; i++)
	{
		CvPlayerAI& p = reformer(monarchy);
		CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, p.getIdeology());
		p.changeYieldRateModifier(YIELD_COMMERCE, i * 50); // so that the ratings differ
		std::vector<int> values;
		std::vector<std::vector<CivicTypes> > sets;
		p.AI_bestCivicSets(values, NO_TECH, &sets);
		for (int k = 0; k < NUM_IDEOLOGY_TYPES; k++)
		{
			CHECK(values[k] != MIN_INT); // All of them are possible.
			CHECK_EQUAL(k, (int)p.computeIdeologyFromCivics(&sets[k][0]));
		}
		const IdeologyTypes wanted = p.AI_bestAdoptableIdeology();
		CHECK_EQUAL(*std::max_element(values.begin(), values.end()), values[wanted]);
		CHECK_EQUAL(wanted, reform(p));
		changed += wanted != IDEOLOGY_AUTHORITARIANISM;
	}
	CHECK(changed > 0);
}

TEST(without_a_reform_the_ai_keeps_its_ideology)
{
	CvPlayerAI& p = reformer({"CIVIC_DYNASTICISM", "CIVIC_ABSOLUTISM", "CIVIC_MANORIALISM", "CIVIC_FREE_MARKET"});
	p.setHasFreeCivicChange(false);
	p.setGold(100000);
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, p.AI_bestAdoptableIdeology());
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, reform(p));
}

TEST(a_new_ideology_counts_before_its_technology_is_known)
{
	CvPlayerAI& p = reformer({"CIVIC_DYNASTICISM", "CIVIC_ABSOLUTISM", "CIVIC_MANORIALISM", "CIVIC_FREE_MARKET"});
	const TechTypes utopia = type<TechTypes>("TECH_UTOPIA");
	GET_TEAM(p.getTeam()).setHasTech(utopia, false, p.getID(), false, false);
	std::vector<int> without, with;
	p.AI_bestCivicSets(without);
	p.AI_bestCivicSets(with, utopia);
	CHECK_EQUAL(MIN_INT, without[IDEOLOGY_COMMUNISM]);
	CHECK(with[IDEOLOGY_COMMUNISM] != MIN_INT);
	CHECK(with[IDEOLOGY_LIBERALISM] >= without[IDEOLOGY_LIBERALISM]);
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

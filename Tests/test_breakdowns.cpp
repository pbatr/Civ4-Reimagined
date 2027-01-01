#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"
#include <cwctype>
#include <map>

// The lists in the city screen that explain a number, such as "+3 from buildings, +2 from resources". They calculate every
// part once more, so they are wrong as soon as somebody adds a new effect to the rules only. The DLL checks most of the sums
// itself (FAssert). Here, the texts are shown in many different situations.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvRandom dice;
static int upTo(int end) { return dice.get((unsigned short)end); }

// Adds up the numbers at the start of the lines, up to the line below the list.
static int addLines(const std::wstring& text)
{
	int sum = 0;
	for (size_t line = 0; line < text.size() && text[line] != L'-'; line = text.find(L'\n', line) + 1)
		if (std::iswdigit(text[line]))
			sum += std::stoi(text.substr(line));
	return sum;
}

static void changeSomething(CvPlayerAI& player)
{
	for (int i = 0; i < GC.getNumCivicOptionInfos(); i++)
	{
		const CivicTypes civic = (CivicTypes)upTo(GC.getNumCivicInfos());
		if (GC.getCivicInfo(civic).getCivicOptionType() == i)
			player.setCivics((CivicOptionTypes)i, civic);
	}
	player.setLastStateReligion((ReligionTypes)(upTo(GC.getNumReligionInfos() + 1) - 1));
	player.setCommercePercent(COMMERCE_CULTURE, 5 * upTo(7));
	player.setGwPercentAnger(std::max(0, upTo(30) - 15));
	const TeamTypes other = (TeamTypes)((player.getID() + 1 + upTo(3)) % 4);
	if (other != player.getTeam() && GET_TEAM(other).isAlive())
	{
		CvTeam& team = GET_TEAM(player.getTeam());
		team.meet(other, false);
		if (team.isAtWar(other) && upTo(3) == 0)
			team.makePeace(other);
		else if (!team.isAtWar(other) && team.canDeclareWar(other))
			team.declareWar(other, false, WARPLAN_TOTAL);
		team.setWarWeariness(other, upTo(200) * 100);
		player.updateWarWearinessPercentAnger();
	}
	player.changeExtraHappiness(upTo(5) - 2 - player.getExtraHappiness());
	player.changeExtraHealth(upTo(5) - 2 - player.getExtraHealth());
	int loop;
	for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
	{
		city->setHasReligion((ReligionTypes)upTo(GC.getNumReligionInfos()), upTo(3) > 0, false, false);
		city->changeExtraHappiness(upTo(7) - 3 - city->getExtraHappiness());
		city->changeExtraHealth(upTo(7) - 3 - city->getExtraHealth());
		if (upTo(3) == 0)
			city->changeHurryAngerTimer(10);
		if (upTo(3) == 0)
			city->changeConscriptAngerTimer(10);
		if (upTo(3) == 0)
			city->changeDefyResolutionAngerTimer(10);
		city->changeEspionageHappinessCounter(std::max(0, upTo(6) - 3) - city->getEspionageHappinessCounter());
		city->setOverflowProduction(upTo(3) * 5);
		city->setPopulation(1 + upTo(20));
		for (int i = 0; i < 5; i++)
		{
			const BonusTypes bonus = (BonusTypes)upTo(GC.getNumBonusInfos());
			city->changeFreeBonus(bonus, upTo(4) - city->getFreeBonus(bonus));
			const BuildingTypes building = (BuildingTypes)GC.getCivilizationInfo(player.getCivilizationType()).getCivilizationBuildings(upTo(GC.getNumBuildingClassInfos()));
			if (building != NO_BUILDING && !isLimitedWonderClass((BuildingClassTypes)GC.getBuildingInfo(building).getBuildingClassType()))
				city->setNumRealBuilding(building, upTo(2));
			city->changeFreeSpecialistCount((SpecialistTypes)upTo(GC.getNumSpecialistInfos()), upTo(5) == 0);
		}
		city->AI_assignWorkingPlots();
		city->updateExtraSpecialistYield(); // A building that disappears and comes back at once isn't noticed otherwise.
	}
}

// With SEED=<number>, other civilizations and rules
static void startAnyGame(const char* era, int seed, TestEngine::GameRules rules = TestEngine::GameRules())
{
	const int other = getenv("SEED") ? atoi(getenv("SEED")) : 0;
	startGame(era, seed + other, ONE_CONTINENT, other ? TestEngine::GameRules::random(other) : rules);
}

static int shown = 0;

static void showProduction(CvCity& city, OrderTypes order, int item, const char* name)
{
	city.clearOrderQueue();
	city.pushOrder(order, item, -1, false, false, 0, true);
	CvWStringBuffer text;
	GAMETEXT.setProductionHelp(text, city);
	// Units that get more from chopped forests lose this part if they are finished early.
	const bool finishedEarly = city.getFeatureProduction() > 0 && city.getProductionNeeded() < 3 * city.getCurrentProductionDifference(false, true);
	if (std::wstring(text.getCString()).find(L"Maximal Production") != std::wstring::npos && !finishedEarly)
		failTest(__FILE__, __LINE__, std::string("the parts don't explain the production of ") + name + ": " + CvString(CvWString(text.getCString())).c_str());
	shown++;
}

static void showBreakdowns(CvCity& city)
{
	CvGameTextMgr& t = GAMETEXT;
	CvWStringBuffer good, bad, others;
	t.setGoodHealthHelp(good, city);
	t.setBadHealthHelp(bad, city);
	CHECK_EQUAL(city.goodHealth(), addLines(good.getCString()));
	CHECK_EQUAL(city.badHealth(), addLines(bad.getCString()));
	t.setHappyHelp(others, city);
	t.setAngerHelp(others, city);
	for (int i = 0; i < NUM_YIELD_TYPES; i++)
		t.setYieldHelp(others, city, (YieldTypes)i);
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		t.setCommerceHelp(others, city, (CommerceTypes)i);
	t.parseGreatPeopleHelp(others, city);
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
		if (city.canTrain((UnitTypes)i))
			showProduction(city, ORDER_TRAIN, i, GC.getUnitInfo((UnitTypes)i).getType());
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
		if (city.canConstruct((BuildingTypes)i))
			showProduction(city, ORDER_CONSTRUCT, i, GC.getBuildingInfo((BuildingTypes)i).getType());
	for (int i = 0; i < GC.getNumProjectInfos(); i++)
		if (city.canCreate((ProjectTypes)i))
			showProduction(city, ORDER_CREATE, i, GC.getProjectInfo((ProjectTypes)i).getType());
}

static TestEngine::GameRules withoutEspionage()
{
	TestEngine::GameRules rules;
	rules.options.push_back(GAMEOPTION_NO_ESPIONAGE);
	return rules;
}

// Reasons for anger, happiness and income that only a few civilizations and situations have
static void changeUniquePowers(CvPlayerAI& player)
{
	player.changeFatcrossPeakCulture(upTo(3) * 75 - player.getFatcrossPeakCulture());
	player.changeFatcrossPeakHappiness(upTo(3) - 1 - player.getFatcrossPeakHappiness());
	player.changeCivicHappiness(upTo(5) - 2 - player.getCivicHappiness());
	player.changeBuildingHappiness(upTo(5) - 2 - player.getBuildingHappiness());
	player.changeLargestCityHappiness(upTo(5) - 2 - player.getLargestCityHappiness());
	player.changeHappyPerMilitaryUnit(upTo(3) - 1 - player.getHappyPerMilitaryUnit());
	player.changeStateReligionHappiness(upTo(5) - 2 - player.getStateReligionHappiness());
	player.changeNonStateReligionHappiness(upTo(5) - 2 - player.getNonStateReligionHappiness());
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
	{
		const CommerceTypes commerce = (CommerceTypes)i;
		player.changeStateReligionCommercePerPopulationOverThreshold(commerce, upTo(2) * 50 - player.getStateReligionCommercePerPopulationOverThreshold(commerce));
		player.changeUniquePowerCommerceModifier(commerce, upTo(3) * 10 - player.getUniquePowerCommerceModifier(commerce));
		player.changeFreeCityCommerce(commerce, upTo(3) - player.getFreeCityCommerce(commerce));
		player.changeCommerceHappiness(commerce, upTo(3) * 10 - player.getCommerceHappiness(commerce));
	}
	for (int i = 0; i < GC.getNumFeatureInfos(); i++)
		player.changeFeatureHappiness((FeatureTypes)i, upTo(3) - 1 - player.getFeatureHappiness((FeatureTypes)i));
	int loop;
	for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
	{
		// Some citizens would rather belong to somebody else.
		const PlayerTypes other = (PlayerTypes)((player.getID() + 1 + upTo(3)) % 4);
		city->plot()->setCulture(other, upTo(3) * 1000, true, true);
		city->setHasReligion((ReligionTypes)upTo(GC.getNumReligionInfos()), true, false, false);
	}
	// Absolutism's income depends on happiness. If only the happiness of the whole empire changes, the game updates it
	// a bit later (see cities_know_their_income_under_absolutism). This is about the explanations, so do it at once.
	player.updateCommerce();
}

static void checkBreakdowns(const char* era, int turns, int seed, const TestEngine::GameRules& rules = TestEngine::GameRules(), bool uniquePowers = false)
{
	startAnyGame(era, seed, rules);
	playTurns(turns);
	dice.init(seed);
	shown = 0;
	for (int round = 0; round < 10; round++)
		for (int i = 0; i < 4; i++)
		{
			CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
			if (player.isAnarchy())
				player.changeAnarchyTurns(-player.getAnarchyTurns());
			if (round > 0)
				changeSomething(player);
			if (round > 0 && uniquePowers)
				changeUniquePowers(player);
			int loop;
			for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
				showBreakdowns(*city);
		}
	if (getenv("SHOW_TURNS"))
		printf("%d texts for the production\n", shown);
	CHECK(shown > 100);
}

// Everything that exists, also what the city can't build at the moment, with every kind of bonus.
TEST(breakdowns_of_the_production_of_everything)
{
	startAnyGame("ERA_FUTURE", 3);
	playTurns(1);
	shown = 0;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& p = player(i);
		for (int j = 0; j < GC.getNumTechInfos(); j++)
			GET_TEAM(p.getTeam()).setHasTech((TechTypes)j, true, (PlayerTypes)i, false, false);
		p.changeAnarchyTurns(-p.getAnarchyTurns());
		p.changeSpaceProductionModifier(15);
		p.changeMaxGlobalBuildingProductionModifier(20);
		p.changeMaxTeamBuildingProductionModifier(10);
		p.changeMaxPlayerBuildingProductionModifier(30);
		CvCity& city = *p.getCapitalCity();
		city.changeNuclearProductionModifier(25);
		city.changeSpaceProductionModifier(35);
		for (int bonus = 0; bonus < GC.getNumBonusInfos(); bonus++)
			city.changeFreeBonus((BonusTypes)bonus, bonus % 3);
		for (int forest : {0, 7, 40})
			for (int overflow : {0, 9})
			{
				city.setFeatureProduction(forest);
				city.setOverflowProduction(overflow);
				const CvCivilizationInfo& own = GC.getCivilizationInfo(p.getCivilizationType());
				for (int j = 0; j < GC.getNumUnitClassInfos(); j++)
				{
					const int unit = own.getCivilizationUnits(j);
					if (unit != NO_UNIT && GC.getUnitInfo((UnitTypes)unit).getProductionCost() > 0)
						showProduction(city, ORDER_TRAIN, unit, GC.getUnitInfo((UnitTypes)unit).getType());
				}
				for (int j = 0; j < GC.getNumBuildingClassInfos(); j++)
				{
					const int building = own.getCivilizationBuildings(j);
					if (building != NO_BUILDING && GC.getBuildingInfo((BuildingTypes)building).getProductionCost() > 0)
						showProduction(city, ORDER_CONSTRUCT, building, GC.getBuildingInfo((BuildingTypes)building).getType());
				}
				for (int j = 0; j < GC.getNumProjectInfos(); j++)
					if (GC.getProjectInfo((ProjectTypes)j).getProductionCost() > 0)
						showProduction(city, ORDER_CREATE, j, GC.getProjectInfo((ProjectTypes)j).getType());
			}
	}
	CHECK(shown > 1000);
}

TEST(breakdowns_in_an_ancient_game) { checkBreakdowns("ERA_ANCIENT", 40, 2); }
TEST(breakdowns_in_a_medieval_game) { checkBreakdowns("ERA_MEDIEVAL", 8, 5); }
TEST(breakdowns_in_a_modern_game) { checkBreakdowns("ERA_MODERN", 3, 11); }
TEST(breakdowns_without_espionage) { checkBreakdowns("ERA_RENAISSANCE", 5, 6, withoutEspionage()); }
TEST(breakdowns_with_the_powers_of_all_civilizations) { checkBreakdowns("ERA_MEDIEVAL", 8, 7, TestEngine::GameRules(), true); }
TEST(breakdowns_with_all_powers_in_a_modern_game) { checkBreakdowns("ERA_MODERN", 3, 8, TestEngine::GameRules(), true); }

// What the game says a building would give, and what it gives as soon as it's there

struct CityNumbers
{
	std::map<std::string, int> values;

	explicit CityNumbers(const CvCity& city)
	{
		values["happiness"] = city.happyLevel();
		values["unhappiness"] = city.unhappyLevel();
		values["health"] = city.goodHealth();
		values["bad health"] = city.badHealth();
		values["great people"] = city.getGreatPeopleRate();
		values["defense"] = city.getNaturalDefense() > city.getBuildingDefense() ? city.getNaturalDefense() : city.getBuildingDefense();
		for (int i = 0; i < NUM_YIELD_TYPES; i++)
			values[GC.getYieldInfo((YieldTypes)i).getType()] = city.getYieldRate((YieldTypes)i);
		for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
			values[GC.getCommerceInfo((CommerceTypes)i).getType()] = city.getBaseCommerceRateTimes100((CommerceTypes)i) * city.getTotalCommerceRateModifier((CommerceTypes)i) / 100;
		values["COMMERCE_RESEARCH"] -= 100 * city.getProductionFromResearch();
		if (GC.getGame().isOption(GAMEOPTION_NO_ESPIONAGE))
		{
			values["COMMERCE_CULTURE"] += values["COMMERCE_ESPIONAGE"];
			values["COMMERCE_ESPIONAGE"] = 0;
		}
	}
};

static bool onlyForSomeProduction(const CvBuildingInfo& info)
{
	bool result = info.getMilitaryProductionModifier() || info.getBuildingProductionModifier() || info.getNuclearProductionModifier() || info.getSpaceProductionModifier() || info.getGlobalSpaceProductionModifier();
	for (int i = 0; i < NUM_DOMAIN_TYPES; i++)
		result |= info.getDomainProductionModifier(i) != 0;
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
		result |= info.getBonusUnitProductionModifier(i) || info.getBonusBuildingProductionModifier(i);
	return result;
}

static void comparePredictions(CvCity& city, BuildingTypes building, std::map<std::string, std::string>& wrong)
{
	std::map<std::string, int> expected;
	city.getAdditionalHappinessByBuilding(building, expected["happiness"], expected["unhappiness"]);
	city.getAdditionalHealthByBuilding(building, expected["health"], expected["bad health"]);
	expected["great people"] = city.getAdditionalGreatPeopleRateByBuilding(building);
	expected["defense"] = city.getAdditionalDefenseByBuilding(building);
	for (int i = 0; i < NUM_YIELD_TYPES; i++)
		expected[GC.getYieldInfo((YieldTypes)i).getType()] = city.getAdditionalYieldByBuilding((YieldTypes)i, building);
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		expected[GC.getCommerceInfo((CommerceTypes)i).getType()] = city.getAdditionalCommerceTimes100ByBuilding((CommerceTypes)i, building);

	const CityNumbers before(city);
	city.setNumRealBuilding(building, 1);
	const CityNumbers after(city);
	city.setNumRealBuilding(building, 0);

	const CvBuildingInfo& info = GC.getBuildingInfo(building);
	const bool changesTrade = info.getTradeRoutes() || info.getTradeRouteModifier() || info.getForeignTradeRouteModifier() || info.getOverseaTradeRouteModifier();
	const std::string commerce = GC.getYieldInfo(YIELD_COMMERCE).getType();
	const bool changesCommerce = after.values.at(commerce) != before.values.at(commerce);
	for (const auto& value : before.values)
	{
		if (info.isCapital() || info.getFreeTechs() > 0)
			continue; // moves the capital, or the new technology changes something
		if (info.getFreeBuildingClass() != NO_BUILDINGCLASS || info.getAreaFreeBuildingClass() != NO_BUILDINGCLASS)
			continue; // The other building has its own text.
		if (value.first.find("ppiness") != std::string::npos && (info.getGlobalHappiness() || info.getFreeBonus() != NO_BONUS))
			continue; // The bonus for the whole civilization and the resource are listed separately.
		if (value.first.find("health") != std::string::npos && (info.getGlobalHealth() || info.getFreeBonus() != NO_BONUS))
			continue;
		if ((value.first == "bad health" || value.first == "YIELD_PRODUCTION") && info.getNoBonus() != NO_BONUS && city.hasBonus((BonusTypes)info.getNoBonus()))
			continue; // Without coal, the dirty power plant stops as well.
		if (changesTrade && (value.first == commerce || value.first == "great people"))
			continue; // The new trade routes are only estimated. Some civilizations get great people from them.
		if (info.getVoteSourceType() != NO_VOTESOURCE && value.first == commerce)
			continue; // The Holy Roman Empire trades more as soon as the Apostolic Palace has a religion.
		if (value.first == commerce && (info.getRiverPlotYieldChange(YIELD_COMMERCE) || info.getSeaPlotYieldChange(YIELD_COMMERCE)))
			continue; // Some civilizations get even more from plots with a lot of commerce.
		if (value.first == "COMMERCE_GOLD" && player(city.getOwner()).getGoldPerHappinessBonus() != 0)
			continue; // also counts the happiness from resources
		if (value.first == "COMMERCE_RESEARCH" && after.values.at("YIELD_PRODUCTION") != before.values.at("YIELD_PRODUCTION"))
			continue; // from culture, which can be produced
		if (value.first.find("COMMERCE_") == 0 && (after.values.at("happiness") != before.values.at("happiness") || after.values.at("unhappiness") != before.values.at("unhappiness")) && city.isCapital())
			continue; // Some civics give more commerce for every happy citizen in the capital.
		if (changesCommerce && value.first.find("COMMERCE_") == 0)
			continue; // The text shows more commerce as commerce, and not as what the player turns it into.
		if (value.first == "YIELD_PRODUCTION" && changesCommerce && player(city.getOwner()).getResearchToProductionPercent() != 0)
			continue; // Some of the commerce becomes research and then production.
		if (value.first == "YIELD_PRODUCTION" && onlyForSomeProduction(info))
			continue; // The text also counts bonuses that only apply to units or buildings.
		const int real = after.values.at(value.first) - value.second;
		if (real != expected[value.first])
			wrong.emplace(std::string(GC.getBuildingInfo(building).getType()) + " " + value.first, "expected " + std::to_string(expected[value.first]) + ", got " + std::to_string(real)
				+ " (" + GC.getCivilizationInfo(player(city.getOwner()).getCivilizationType()).getType() + ")");
	}
}

// What a further specialist changes, compared with what the help of the specialist says
static void compareSpecialist(CvCity& city, SpecialistTypes specialist, std::map<std::string, std::string>& wrong)
{
	std::map<std::string, std::pair<int, int> > values; // promised change and real change
	const auto measure = [&](int sign)
	{
		for (int i = 0; i < NUM_YIELD_TYPES; i++)
			values[GC.getYieldInfo((YieldTypes)i).getType()].second += sign * city.getYieldRate((YieldTypes)i);
		for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
			values[GC.getCommerceInfo((CommerceTypes)i).getType()].second += sign * city.getCommerceRateTimes100((CommerceTypes)i);
		values["great people"].second += sign * city.getGreatPeopleRate();
		values["happiness"].second += sign * city.happyLevel();
	};
	for (int i = 0; i < NUM_YIELD_TYPES; i++)
		values[GC.getYieldInfo((YieldTypes)i).getType()].first = city.getAdditionalYieldBySpecialist((YieldTypes)i, specialist);
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		values[GC.getCommerceInfo((CommerceTypes)i).getType()].first = city.getAdditionalCommerceTimes100BySpecialist((CommerceTypes)i, specialist);
	values["great people"].first = city.getAdditionalGreatPeopleRateBySpecialist(specialist);
	values["happiness"].first = GC.getSpecialistInfo(specialist).getHappiness() + GET_PLAYER(city.getOwner()).getExtraSpecialistHappiness(specialist);
	const auto change = [&](int count) { GC.getSpecialistInfo(specialist).isVisible() ? city.changeSpecialistCount(specialist, count) : city.changeFreeSpecialistCount(specialist, count); };
	measure(-1);
	change(1);
	measure(1);
	change(-1);
	for (const auto& value : values)
		if (value.first.find("COMMERCE_") == 0 && (values["YIELD_COMMERCE"].first != 0 || (values["YIELD_PRODUCTION"].first != 0 && city.isProductionProcess())))
			continue; // The text shows commerce and production, and not what they are turned into.
		else if (value.first == "YIELD_PRODUCTION" && values["YIELD_COMMERCE"].first != 0 && GET_PLAYER(city.getOwner()).getResearchToProductionPercent() != 0)
			continue; // Some of the commerce becomes research and then production.
		else if (value.first == "YIELD_PRODUCTION" && values["happiness"].first != 0 && GET_PLAYER(city.getOwner()).getProductionPerAngryCitizen() != 0)
			continue; // Fewer angry citizens have to work.
		else if (value.first.find("COMMERCE_") == 0 && values["happiness"].first != 0 && city.isCapital())
			continue; // Some civics give more commerce for every happy citizen in the capital.
		else if (value.second.first != value.second.second)
			wrong[std::string(GC.getSpecialistInfo(specialist).getType()) + " " + value.first + " " + GC.getCivilizationInfo(GET_PLAYER(city.getOwner()).getCivilizationType()).getType()]
				= "promised " + std::to_string(value.second.first) + ", got " + std::to_string(value.second.second);
}

static void checkSpecialists(const char* era, int turns, int seed, const TestEngine::GameRules& rules = TestEngine::GameRules())
{
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0;
	startAnyGame(era, seed, rules);
	playTurns(turns);
	dice.init(seed);
	std::map<std::string, std::string> wrong;
	for (int round = 0; round < 10; round++)
		for (int i = 0; i < 4; i++)
		{
			CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
			if (round > 0)
				changeSomething(player);
			if (player.isAnarchy())
				player.changeAnarchyTurns(-player.getAnarchyTurns());
			int loop;
			for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
				for (int j = 0; j < GC.getNumSpecialistInfos() && !city->isDisorder(); j++)
					if (!GC.getSpecialistInfo((SpecialistTypes)j).isVisible() || city->isSpecialistValid((SpecialistTypes)j, 1))
						compareSpecialist(*city, (SpecialistTypes)j, wrong);
		}
	for (const auto& entry : wrong)
		failTest(__FILE__, __LINE__, entry.first + ": " + entry.second);
}
TEST(specialists_give_what_was_promised_in_an_ancient_game) { checkSpecialists("ERA_ANCIENT", 40, 3); }
TEST(specialists_give_what_was_promised_in_a_renaissance_game) { checkSpecialists("ERA_RENAISSANCE", 5, 6); }
TEST(specialists_give_what_was_promised_in_a_modern_game) { checkSpecialists("ERA_MODERN", 3, 12); }
TEST(specialists_give_what_was_promised_without_espionage) { checkSpecialists("ERA_RENAISSANCE", 5, 6, withoutEspionage()); }

static void checkPredictions(const char* era, int turns, int seed, const TestEngine::GameRules& rules = TestEngine::GameRules())
{
	startAnyGame(era, seed, rules);
	playTurns(turns);
	dice.init(seed);
	std::map<std::string, std::string> wrong;
	int compared = 0;
	for (int round = 0; round < 6; round++)
		for (int i = 0; i < 4; i++)
		{
			CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
			if (player.isAnarchy())
				player.changeAnarchyTurns(-player.getAnarchyTurns());
			if (round > 0)
				changeSomething(player);
			int loop;
			for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
				for (int j = 0; j < GC.getNumBuildingInfos() && !city->isDisorder(); j++)
					if (city->getNumBuilding((BuildingTypes)j) == 0 && city->canConstruct((BuildingTypes)j))
					{
						comparePredictions(*city, (BuildingTypes)j, wrong);
						compared++;
					}
		}
	for (const auto& entry : wrong)
		failTest(__FILE__, __LINE__, entry.first + ": " + entry.second);
	if (getenv("SHOW_TURNS"))
		printf("%d buildings compared\n", compared);
	CHECK(compared > (getenv("SEED") ? 0 : 50));
}

// Hotels and odeons give more for every world wonder in the city, also for the next one.
TEST(the_forecast_of_a_wonder_includes_the_hotel)
{
	startGame("ERA_MODERN", 12, ONE_CONTINENT);
	playTurns(3);
	std::map<std::string, std::string> wrong;
	int wonders = 0;
	for (int i = 0; i < 4; i++)
	{
		CvCity& city = *GET_PLAYER((PlayerTypes)i).getCapitalCity();
		for (const char* name : {"BUILDING_HOTEL", "BUILDING_GREEK_ODEON"})
			city.setNumRealBuilding(type<BuildingTypes>(name), 1);
		for (int j = 0; j < GC.getNumBuildingInfos(); j++)
			if (isWorldWonderClass((BuildingClassTypes)GC.getBuildingInfo((BuildingTypes)j).getBuildingClassType()) && city.canConstruct((BuildingTypes)j))
			{
				comparePredictions(city, (BuildingTypes)j, wrong);
				wonders++;
			}
	}
	for (const auto& entry : wrong)
		failTest(__FILE__, __LINE__, entry.first + ": " + entry.second);
	CHECK(wonders > 0);
}

TEST(buildings_give_what_was_promised_in_an_ancient_game) { checkPredictions("ERA_ANCIENT", 40, 3); }
TEST(buildings_give_what_was_promised_in_a_renaissance_game) { checkPredictions("ERA_RENAISSANCE", 5, 6); }
TEST(buildings_give_what_was_promised_in_a_modern_game) { checkPredictions("ERA_MODERN", 3, 12); }
TEST(buildings_give_what_was_promised_without_espionage) { checkPredictions("ERA_RENAISSANCE", 5, 6, withoutEspionage()); }

// Every bonus for trade routes at the same time. The DLL checks itself that the explanation adds up to the real income.
TEST(explanations_of_trade_routes_add_up)
{
	startGame("ERA_RENAISSANCE", 8, ISLANDS);
	playTurns(25);
	int routes = 0;
	for (int step = 0; step < 2; step++)
	{
		if (step > 0 && GET_TEAM((TeamTypes)3).isAlive() && !GET_TEAM((TeamTypes)3).isAVassal())
			GET_TEAM((TeamTypes)3).setVassal((TeamTypes)0, true, false); // colonies and liberated colonies
		for (int i = 0; i < 4; i++)
		{
			CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
			int loop;
			for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
			{
				city->updateTradeRoutes();
				for (int route = 0; route < GC.getDefineINT("MAX_TRADE_ROUTES"); route++)
				{
					CvWStringBuffer buffer;
					GAMETEXT.setTradeRouteHelp(buffer, route, city);
					routes += city->getTradeCity(route) != NULL;
				}
			}
			if (step > 0 || !player.getCapitalCity())
				continue;
			player.changeTradeRoutes(3);
			player.changeDomesticTradeModifier(11);
			player.changeColonyTradeModifier(12);
			player.changeCapitalTradeModifier(13);
			player.changeTradeYieldModifier(YIELD_COMMERCE, 14);
			player.changeCoastalTradeRouteModifier(15);
			player.setSpecialTradeRoutePerPlayer(true);
			player.changeLiberatedColonyTradeRouteModifier(16);
			player.changeCorporationTraderouteModifier(17);
			player.changeOverseaTradeRouteModifier(18);
			for (int j = 0; j < GC.getNumIdeologyInfos(); j++)
				player.changeForeignTradeIdeologyModifier((IdeologyTypes)j, 19);
			player.getCapitalCity()->area()->changeTradeYieldModifier(player.getID(), YIELD_COMMERCE, 20);
			player.getCapitalCity()->changeForeignTradeRouteModifier(21);
			player.getCapitalCity()->changeOverseaTradeRouteModifier(22);
			GC.getGame().setHeadquarters((CorporationTypes)i, player.getCapitalCity(), false);
			for (int j = 0; j < 4; j++)
			{
				if (GET_PLAYER((PlayerTypes)j).getCapitalCity())
					GET_PLAYER((PlayerTypes)j).getCapitalCity()->setHasCorporation((CorporationTypes)i, true, false, false);
				if (j < i)
				{
					GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
					GET_TEAM((TeamTypes)i).setOpenBorders((TeamTypes)j, true);
					GET_TEAM((TeamTypes)j).setOpenBorders((TeamTypes)i, true);
				}
			}
			for (int j = 0; j < GC.getNumTechInfos(); j++)
				GET_TEAM(player.getTeam()).setHasTech((TechTypes)j, true, player.getID(), false, false);
		}
	}
	CHECK(routes > 20);
}

// Resources can give a part of a happy or healthy citizen. The game adds these parts up with every change.
TEST(parts_of_resources_add_up_after_many_changes)
{
	startGame("ERA_RENAISSANCE", 6);
	playTurns(1);
	CvCity& city = *player(0).getCapitalCity();
	for (int part = 1; part < 100; part++)
	{
		city.setBonusGoodHealth(0);
		city.setBonusBadHealth(0);
		city.setBonusGoodHappiness(0);
		city.setBonusBadHappiness(0);
		for (int count = 1; count <= 100; count++)
		{
			city.changeBonusGoodHealth(part / 100.0);
			city.changeBonusBadHealth(-part / 100.0);
			city.changeBonusGoodHappiness(part / 100.0);
			city.changeBonusBadHappiness(-part / 100.0);
			const int rounded = (part * count + 50) / 100;
			CHECK_EQUAL(rounded, city.getBonusGoodHealth());
			CHECK_EQUAL(-rounded, city.getBonusBadHealth());
			CHECK_EQUAL(rounded, city.getBonusGoodHappiness());
			CHECK_EQUAL(-rounded, city.getBonusBadHappiness());
		}
	}
}

// Cities remember their income. Every change that matters has to update it.
static void checkIncome(const char* era, int turns, int seed, const char* civic)
{
	startAnyGame(era, seed);
	std::map<std::string, int> wrong;
	for (int turn = 0; turn < turns; turn++)
	{
		for (int i = 0; i < 4; i++)
			if (civic && GET_PLAYER((PlayerTypes)i).isAlive())
				player(i).setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>(civic)).getCivicOptionType(), type<CivicTypes>(civic));
		preventBankruptcy();
		playTurns(1);
		for (int i = 0; i < 4; i++)
		{
			int loop;
			for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
				for (int j = 0; j < NUM_COMMERCE_TYPES; j++)
				{
					const CommerceTypes commerce = (CommerceTypes)j;
					const auto income = [&](CommerceTypes kind)
					{
						return city->isDisorder() ? 0 : city->getBaseCommerceRateTimes100(kind) * city->getTotalCommerceRateModifier(kind) / 100
							+ city->getYieldRate(YIELD_PRODUCTION) * city->getProductionToCommerceModifier(kind);
					};
					int real = income(commerce);
					if (GC.getGame().isOption(GAMEOPTION_NO_ESPIONAGE)) // Espionage counts as culture then.
						real = commerce == COMMERCE_ESPIONAGE ? 0 : commerce == COMMERCE_CULTURE ? real + income(COMMERCE_ESPIONAGE) : real;
					if (real != city->getCommerceRateTimes100(commerce))
						wrong[std::string(GC.getCommerceInfo(commerce).getType()) + (city->isCapital() ? " of a capital" : " of a city")]++;
				}
		}
	}
	for (const auto& entry : wrong)
		failTest(__FILE__, __LINE__, entry.first + " was outdated " + std::to_string(entry.second) + " times");
}

TEST(cities_know_their_income_in_an_ancient_game) { checkIncome("ERA_ANCIENT", 80, 4, NULL); }
TEST(cities_know_their_income_in_a_modern_game) { checkIncome("ERA_MODERN", 15, 5, NULL); }
TEST(cities_know_their_income_under_absolutism) { checkIncome("ERA_RENAISSANCE", 30, 6, "CIVIC_ABSOLUTISM"); }

// France's unique power gives engineer points for a cathedral of the state religion, once per city.
TEST(cathedrals_give_france_the_announced_points)
{
	startGame("ERA_RENAISSANCE", 6);
	playTurns(3);
	CvPlayerAI& france = player(0);
	france.changeAnarchyTurns(-france.getAnarchyTurns()); // The announced points are those after the anarchy.
	CvCity& city = *france.getCapitalCity();
	france.changeGreatEngineerPointsFromCathedrals(6 - france.getGreatEngineerPointsFromCathedrals());
	if (!france.isStateReligion())
		france.changeStateReligionCount(1);
	std::vector<BuildingTypes> cathedrals;
	for (const char* name : {"BUILDING_CHRISTIAN_CATHEDRAL", "BUILDING_JEWISH_CATHEDRAL"})
	{
		cathedrals.push_back(type<BuildingTypes>(name));
		city.setHasReligion((ReligionTypes)GC.getBuildingInfo(cathedrals.back()).getReligionType(), true, false, false);
		city.setNumRealBuilding(cathedrals.back(), 0);
	}
	int gains = 0;
	for (int state = -1; state < 2; state++)
	{
		france.setLastStateReligion(state < 0 ? NO_RELIGION : (ReligionTypes)GC.getBuildingInfo(cathedrals[state]).getReligionType());
		for (int first = 0; first < 2; first++)
			for (int already = 0; already < 2; already++)
			{
				city.setNumRealBuilding(cathedrals[1 - first], already);
				const int announced = city.getAdditionalGreatPeopleRateByBuilding(cathedrals[first]), before = city.getGreatPeopleRate();
				city.setNumRealBuilding(cathedrals[first], 1);
				CHECK_EQUAL(city.getGreatPeopleRate() - before, announced);
				gains += announced > 0;
				city.setNumRealBuilding(cathedrals[first], 0);
				city.setNumRealBuilding(cathedrals[1 - first], 0);
			}
	}
	CHECK(gains > 0 && gains < 12);
}

// Anger from different reasons is added up before it is rounded to angry citizens, and some cities don't know unhappiness at all.
TEST(the_happiness_from_a_jail_is_predicted_correctly)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_MODERN");
	player(0).found(4, 4);
	player(0).found(4, 12);
	player(1).found(15, 12);
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	GET_TEAM((TeamTypes)0).setWarWeariness((TeamTypes)1, 60000);
	player(0).updateWarWearinessPercentAnger();
	CvCity &capital = *GC.getMap().plot(4, 4)->getPlotCity(), &other = *GC.getMap().plot(4, 12)->getPlotCity();
	CHECK(capital.isCapital() && !other.isCapital());
	const BuildingTypes jail = type<BuildingTypes>("BUILDING_JAIL");
	const CivicTypes dynasticism = type<CivicTypes>("CIVIC_DYNASTICISM"), usual = player(0).getCivics((CivicOptionTypes)GC.getCivicInfo(dynasticism).getCivicOptionType());
	CHECK(usual != dynasticism);
	int calmed = 0;
	for (const CivicTypes civic : {usual, dynasticism})
	{
		player(0).setCivics((CivicOptionTypes)GC.getCivicInfo(dynasticism).getCivicOptionType(), civic);
		for (CvCity* city : {&capital, &other})
			for (int warming = 0; warming <= 9; warming += 3)
				for (int population = 1; population <= 20; population++)
				{
					player(0).setGwPercentAnger(warming);
					city->setPopulation(population);
					int good = 0, bad = 0;
					city->getAdditionalHappinessByBuilding(jail, good, bad);
					const int before = city->unhappyLevel();
					city->setNumRealBuilding(jail, 1);
					const int change = city->unhappyLevel() - before;
					city->setNumRealBuilding(jail, 0);
					if (bad != change)
						failTest(__FILE__, __LINE__, std::string(GC.getCivicInfo(civic).getType()) + (city->isCapital() ? ", capital" : ", other city") + ", population " + std::to_string(population)
							+ ", global warming " + std::to_string(warming) + ": promised " + std::to_string(bad) + ", got " + std::to_string(change));
					calmed -= change;
				}
	}
	CHECK(calmed > 100);
}

// What the list of buildings in the city screen shows, compared with what the city gets from the building
static void compareList(CvCity& city, BuildingTypes building, std::map<std::string, std::string>& wrong)
{
	const CvBuildingInfo& info = GC.getBuildingInfo(building);
	if (info.getFreeBuildingClass() != NO_BUILDINGCLASS || info.getAreaFreeBuildingClass() != NO_BUILDINGCLASS)
		return; // The other building has its own line.
	CvPlayer& owner = player(city.getOwner());
	owner.changeExtraBuildingHappiness(building, 2); // as civics and wonders do
	owner.changeExtraBuildingHealth(building, -1);
	// Resources, the area and the whole civilization are listed elsewhere in the city screen.
	const auto happiness = [&] { return city.happyLevel() - city.getBonusGoodHappiness() - std::max(0, city.area()->getBuildingHappiness(city.getOwner())) - std::max(0, owner.getBuildingHappiness()) + city.getBuildingBadHappiness(); };
	const auto health = [&] { return city.getBuildingGoodHealth() + city.getExtraBuildingGoodHealth() + (city.isBuildingOnlyHealthy() ? 0 : city.getBuildingBadHealth() + city.getExtraBuildingBadHealth()); };
	int before[2] = { happiness(), health() }, commerce[NUM_COMMERCE_TYPES];
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		commerce[i] = city.getBuildingCommerce((CommerceTypes)i);
	city.setNumRealBuilding(building, 1);
	std::map<std::string, std::pair<int, int> > values;
	if (city.getNumActiveBuilding(building) > 0)
	{
		values["happiness"] = std::make_pair(city.getBuildingHappiness(building), happiness() - before[0]);
		values["health"] = std::make_pair(city.getBuildingHealth(building), health() - before[1]);
		for (int i = 0; i < NUM_COMMERCE_TYPES && !isWorldWonderClass((BuildingClassTypes)info.getBuildingClassType()) && info.getAirlift() == 0; i++) // Other buildings give more for a wonder or an airport.
			values[GC.getCommerceInfo((CommerceTypes)i).getType()] = std::make_pair(city.getBuildingCommerceByBuilding((CommerceTypes)i, building), city.getBuildingCommerce((CommerceTypes)i) - commerce[i]);
	}
	city.setNumRealBuilding(building, 0);
	owner.changeExtraBuildingHappiness(building, -2);
	owner.changeExtraBuildingHealth(building, 1);
	for (const auto& value : values) // Happiness from the culture slider is rounded for all buildings together.
		if (std::abs(value.second.first - value.second.second) > (value.first == "happiness" && info.getCommerceHappiness(COMMERCE_CULTURE) != 0 ? 1 : 0))
			wrong[std::string(info.getType()) + " " + value.first] = "shown " + std::to_string(value.second.first) + ", got " + std::to_string(value.second.second) + " " + GC.getCivilizationInfo(player(city.getOwner()).getCivilizationType()).getType();
}

// The city screen shows hundredths for every resource. Together, they are what the city gets, apart from rounding.
static void compareResources(const CvCity& city)
{
	int happiness = 0, health = 0;
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
		if (city.hasBonus((BonusTypes)i))
		{
			happiness += city.getBonusHappiness((BonusTypes)i);
			health += city.getBonusHealth((BonusTypes)i);
		}
	CHECK(std::abs(happiness - 100 * (city.getBonusGoodHappiness() + city.getBonusBadHappiness())) < 100);
	CHECK(std::abs(health - 100 * (city.getBonusGoodHealth() + city.getBonusBadHealth())) < 100);
}

static void checkList(const char* era, int turns, int seed)
{
	startAnyGame(era, seed, TestEngine::GameRules());
	playTurns(turns);
	dice.init(seed);
	std::map<std::string, std::string> wrong;
	for (int round = 0; round < 6; round++)
		for (int i = 0; i < 4; i++)
		{
			CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
			if (player.isAnarchy())
				player.changeAnarchyTurns(-player.getAnarchyTurns());
			if (round > 0)
				changeSomething(player);
			int loop;
			for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
			{
				compareResources(*city);
				for (int j = 0; j < GC.getNumBuildingInfos() && !city->isDisorder(); j++)
					if (city->getNumBuilding((BuildingTypes)j) == 0 && city->canConstruct((BuildingTypes)j))
						compareList(*city, (BuildingTypes)j, wrong);
			}
		}
	for (const auto& entry : wrong)
		failTest(__FILE__, __LINE__, entry.first + ": " + entry.second);
}
TEST(the_list_of_buildings_is_right_in_an_ancient_game) { checkList("ERA_ANCIENT", 40, 3); }
TEST(the_list_of_buildings_is_right_in_a_renaissance_game) { checkList("ERA_RENAISSANCE", 5, 6); }
TEST(the_list_of_buildings_is_right_in_a_modern_game) { checkList("ERA_MODERN", 3, 12); }

// All kinds of anger are added up before they are rounded to whole citizens.
static void checkJail(bool dynasticism)
{
	startGame("ERA_MODERN", 5);
	playTurns(3);
	CvPlayer& owner = player(0);
	CvCity& capital = *owner.getCapitalCity();
	capital.setPopulation(15);
	const BuildingTypes jail = type<BuildingTypes>("BUILDING_JAIL");
	capital.setNumRealBuilding(jail, 0);
	owner.changeNoCapitalUnhappinessCount((dynasticism ? 1 : 0) - owner.getNoCapitalUnhappinessCount());
	for (int i = 1; i < 4; i++)
	{
		if (!GET_TEAM((TeamTypes)0).isAtWar((TeamTypes)i))
			GET_TEAM((TeamTypes)0).declareWar((TeamTypes)i, false, NO_WARPLAN);
		GET_TEAM((TeamTypes)0).setWarWeariness((TeamTypes)i, 20000);
	}
	owner.updateWarWearinessPercentAnger();
	CHECK(owner.getWarWearinessPercentAnger() > 0);
	std::set<int> changes;
	for (int warming = 0; warming <= 20; warming++)
	{
		owner.setGwPercentAnger(warming);
		int good = 0, bad = 0;
		capital.getAdditionalHappinessByBuilding(jail, good, bad);
		const int before = capital.unhappyLevel();
		capital.setNumRealBuilding(jail, 1);
		CHECK_EQUAL(capital.unhappyLevel() - before, bad);
		changes.insert(capital.unhappyLevel() - before);
		capital.setNumRealBuilding(jail, 0);
	}
	CHECK_EQUAL(dynasticism ? 1 : 2, (int)changes.size()); // depends on the rounding
	CHECK_EQUAL(dynasticism, changes.count(0) == 1 && changes.size() == 1);
}
TEST(the_forecast_of_a_jail_knows_the_anger_about_global_warming) { checkJail(false); }
TEST(a_jail_changes_nothing_where_nobody_can_be_unhappy) { checkJail(true); }

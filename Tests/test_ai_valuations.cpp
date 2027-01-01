#include "engine/WholeGame.h"

// The AI chooses buildings and civics by a number. Every bonus that they have should raise it, by a sensible amount.

struct Building : CvBuildingInfo
{
	typedef int CvBuildingInfo::*Number;
	static std::vector<std::pair<const char*, Number>> bonuses()
	{
#define BONUS(name) {#name, static_cast<Number>(&Building::m_i##name)}
		return {BONUS(Happiness), BONUS(AreaHappiness), BONUS(GlobalHappiness), BONUS(StateReligionHappiness), BONUS(Health), BONUS(AreaHealth), BONUS(GlobalHealth),
			BONUS(FoodKept), BONUS(Airlift), BONUS(AirUnitCapacity), BONUS(TradeRoutes), BONUS(CoastalTradeRoutes), BONUS(GlobalTradeRoutes), BONUS(TradeRouteModifier), BONUS(ForeignTradeRouteModifier),
			BONUS(FreeExperience), BONUS(GlobalFreeExperience), BONUS(StateReligionFreeExperience), BONUS(FreeSpecialist), BONUS(AreaFreeSpecialist), BONUS(GlobalFreeSpecialist), BONUS(FreeTechs),
			BONUS(GreatPeopleRateModifier), BONUS(GlobalGreatPeopleRateModifier), BONUS(GreatPeopleRateChange), BONUS(GreatGeneralRateModifier), BONUS(DomesticGreatGeneralRateModifier), BONUS(GoldenAgeModifier),
			BONUS(MilitaryProductionModifier), BONUS(BuildingProductionModifier), BONUS(SpaceProductionModifier), BONUS(GlobalSpaceProductionModifier), BONUS(WorkerSpeedModifier),
			BONUS(DefenseModifier), BONUS(AllCityDefenseModifier), BONUS(BombardDefenseModifier), BONUS(EspionageDefenseModifier), BONUS(HealRateChange), BONUS(EnemyWarWearinessModifier), BONUS(LootingModifier),
			BONUS(ReligionSpreadBoost), BONUS(GlobalPopulationChange)};
#undef BONUS
	}
	static int& corporationMaintenance(CvBuildingInfo& info) { return info.*static_cast<Number>(&Building::m_iAreaCorporationMaintenanceModifier); }
};

struct Civic : CvCivicInfo
{
	typedef int CvCivicInfo::*Number;
	typedef int* CvCivicInfo::*List;
	static std::vector<std::pair<const char*, Number>> bonuses()
	{
#define BONUS(name) {#name, static_cast<Number>(&Civic::m_i##name)}
		return {BONUS(GreatPeopleRateModifier), BONUS(GreatGeneralRateModifier), BONUS(ExtraHappiness), BONUS(ExtraHealth), BONUS(FreeExperience), BONUS(StateReligionFreeExperience), BONUS(WorkerSpeedModifier),
			BONUS(MilitaryProductionModifier), BONUS(StateReligionUnitProductionModifier), BONUS(StateReligionBuildingProductionModifier), BONUS(FreeWorkers), BONUS(LargestCityHappiness), BONUS(TradeRoutes),
			BONUS(StateReligionHappiness), BONUS(NonStateReligionHappiness), BONUS(WonderProductionBonus), BONUS(DomesticTradeModifier), BONUS(CapitalTradeModifier), BONUS(ResearchPerCulture)};
#undef BONUS
	}
	static Number freeExperience() { return &Civic::m_iFreeExperience; }
	static Number unitProduction() { return &Civic::m_iMilitaryProductionModifier; }
	static Number religiousExperience() { return &Civic::m_iStateReligionFreeExperience; }
	static Number religiousUnitProduction() { return &Civic::m_iStateReligionUnitProductionModifier; }
	static List domainExperience() { return &Civic::m_paiDomainExperienceModifiers; }
	static bool CvCivicInfo::*anyDomainExperience() { return &Civic::m_bAnyDomainExperienceModifier; }
};

struct Technology : CvTechInfo
{
	typedef int CvTechInfo::*Number;
	static std::vector<std::pair<const char*, Number>> bonuses()
	{
#define BONUS(name) {#name, static_cast<Number>(&Technology::m_i##name)}
		return {BONUS(Health), BONUS(Happiness), BONUS(TradeRoutes), BONUS(WorkerSpeedModifier), BONUS(FeatureProductionModifier), BONUS(CoastBonusCommerce), BONUS(FirstFreeTechs), BONUS(AIWeight)};
#undef BONUS
	}
};

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct Tally
{
	int more = 0, less = 0;
	std::string example;
};

template <class Info> static void tryBonuses(Info& info, const std::vector<std::pair<const char*, int Info::*>>& bonuses, const std::string& who, const std::function<int()>& value, std::map<std::string, Tally>& tally)
{
	for (const auto& bonus : bonuses)
	{
		int& number = info.*bonus.second;
		const int old = number;
		number = 0;
		const int before = value();
		number = 100;
		const int after = value();
		number = old;
		Tally& t = tally[bonus.first];
		t.more += after > before;
		if (after < before)
		{
			t.less++;
			t.example = who + ", " + std::to_string(before) + " -> " + std::to_string(after);
		}
	}
}

static void check(const std::map<std::string, Tally>& tally)
{
	for (const auto& t : tally)
	{
		if (t.second.more == 0 && !getenv("WORLD"))
			failTest(__FILE__, __LINE__, t.first + " never makes a difference");
		if (t.second.less > 0)
			failTest(__FILE__, __LINE__, t.first + " makes it worse in " + std::to_string(t.second.less) + " cases: " + t.second.example);
	}
}

static void playSomeGames(const std::function<void(CvPlayerAI&, const std::string&)>& look, MapKind mapKind = ONE_CONTINENT, int seed = 20, bool foreignTrade = false)
{
	const char* eras[] = {"ERA_ANCIENT", "ERA_MEDIEVAL", "ERA_INDUSTRIAL", "ERA_MODERN"};
	for (int game = 0; game < 4; game++)
	{
		startGame(eras[game], seed + game, mapKind);
		if (foreignTrade)
			allowForeignTrade();
		playTurns(game == 0 ? 60 : 12);
		for (int i = 0; i < 4; i++)
			if (player(i).isAlive() && !player(i).isAnarchy())
				look(player(i), std::string(eras[game]) + ", player " + std::to_string(i));
	}
}

TEST(every_bonus_makes_a_building_more_valuable_to_the_ai)
{
	const BuildingTypes walls = type<BuildingTypes>("BUILDING_WALLS");
	std::map<std::string, Tally> tally;
	for (int seed : {40, 50})
		playSomeGames([&](CvPlayerAI& p, const std::string& who) {
			int loop;
			for (CvCity* c = p.firstCity(&loop); c; c = p.nextCity(&loop))
			{
				CvCityAI* city = static_cast<CvCityAI*>(c);
				if (city->isDisorder())
					continue;
				for (int angry : {0, 20}) // More happiness only matters in crowded cities.
				{
					city->changeExtraHappiness(-angry);
					tryBonuses(GC.getBuildingInfo(walls), Building::bonuses(), who, [&]() { city->AI_ClearConstructionValueCache(); return city->AI_buildingValue(walls); }, tally);
					city->changeExtraHappiness(angry);
				}
			} }, ONE_CONTINENT, seed, seed == 50);
	check(tally);
}

static CivicTypes unusedCivic(const CvPlayer& p)
{
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
		if (!p.isCivic((CivicTypes)i) && GC.getCivicInfo((CivicTypes)i).getCivicOptionType() == GC.getInfoTypeForString("CIVICOPTION_MILITARY"))
			return (CivicTypes)i;
	return NO_CIVIC;
}

TEST(every_bonus_makes_a_civic_more_valuable_to_the_ai)
{
	std::map<std::string, Tally> tally;
	playSomeGames([&](CvPlayerAI& p, const std::string& who) {
		const CivicTypes civic = unusedCivic(p);
		tryBonuses(GC.getCivicInfo(civic), Civic::bonuses(), who, [&]() { return p.AI_civicValue(civic); }, tally); });
	check(tally);
}

TEST(every_bonus_makes_a_technology_more_valuable_to_the_ai)
{
	std::map<std::string, Tally> tally;
	playSomeGames([&](CvPlayerAI& p, const std::string& who) {
		const std::vector<int> none(GC.getNumBonusClassInfos(), 0);
		TechTypes tech = NO_TECH;
		for (int i = 0; i < GC.getNumTechInfos() && tech == NO_TECH; i++)
			if (p.canResearch((TechTypes)i))
				tech = (TechTypes)i;
		if (tech == NO_TECH)
			return;
		CvRandom& dice = GC.getGame().getSorenRand();
		const CvRandom before = dice;
		tryBonuses(GC.getTechInfo(tech), Technology::bonuses(), who, [&]() { dice = before; return p.AI_techValue(tech, 1, true, false, none, none, none); }, tally);
		dice = before; }, ISLANDS); // with cities on the coast
	check(tally);
}

// Fanaticism helps to build units in cities with the state religion, Vassalage gives experience to land units.
// Where that's the same as a bonus for all units, the AI should like it as much.
TEST(the_ai_likes_equal_bonuses_of_civics_equally)
{
	int compared = 0;
	playSomeGames([&](CvPlayerAI& p, const std::string& who) {
		const CivicTypes civic = unusedCivic(p);
		CvCivicInfo& info = GC.getCivicInfo(civic);
		int loop;
		for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
			for (int i = 0; i < GC.getNumReligionInfos(); i++)
				city->setHasReligion((ReligionTypes)i, i == 0, false);
		p.setLastStateReligion((ReligionTypes)0);

		int saved[] = {info.*Civic::freeExperience(), info.*Civic::unitProduction(), info.*Civic::religiousExperience(), info.*Civic::religiousUnitProduction()};
		int* savedList = info.*Civic::domainExperience();
		const bool savedAny = info.*Civic::anyDomainExperience();
		int domains[NUM_DOMAIN_TYPES] = {0};
		info.*Civic::domainExperience() = domains;
		info.*Civic::anyDomainExperience() = true;
		const auto valueWith = [&](int experience, int production, int religiousExperience, int religiousProduction, int domainExperience) {
			info.*Civic::freeExperience() = experience;
			info.*Civic::unitProduction() = production;
			info.*Civic::religiousExperience() = religiousExperience;
			info.*Civic::religiousUnitProduction() = religiousProduction;
			std::fill(domains, domains + NUM_DOMAIN_TYPES, domainExperience);
			return p.AI_civicValue(civic); };
		const int nothing = valueWith(0, 0, 0, 0, 0);
		const auto compare = [&](const char* what, int expected, int actual) {
			compared += expected > nothing + 3;
			if (std::abs(expected - actual) > 1 + (expected - nothing) / 10)
				failTest(__FILE__, __LINE__, who + ", " + what + ": worth " + std::to_string(actual - nothing) + " instead of " + std::to_string(expected - nothing)); };
		compare("experience by domain", valueWith(20, 0, 0, 0, 0), valueWith(0, 0, 0, 0, 20));
		compare("experience with the state religion", valueWith(20, 0, 0, 0, 0), valueWith(0, 0, 20, 0, 0));
		compare("unit production with the state religion", valueWith(0, 200, 0, 0, 0), valueWith(0, 0, 0, 200, 0));
		valueWith(saved[0], saved[1], saved[2], saved[3], 0);
		info.*Civic::domainExperience() = savedList;
		info.*Civic::anyDomainExperience() = savedAny; });
	CHECK(compared > 10);
}

// The Great Wall makes corporations cheaper on its continent, also for empires that have cities elsewhere.
TEST(the_ai_values_cheaper_corporations_with_cities_on_two_continents)
{
	startGame("ERA_MODERN", 23, ISLANDS);
	playTurns(3);
	const BuildingTypes wall = type<BuildingTypes>("BUILDING_GREAT_WALL");
	CvPlayerAI& p = player(0);
	CvCityAI* capital = static_cast<CvCityAI*>(p.getCapitalCity());
	const CorporationTypes corporation = (CorporationTypes)0;
	GC.getGame().setHeadquarters(corporation, capital, false);
	capital->setHasCorporation(corporation, true, false, false);
	int& modifier = Building::corporationMaintenance(GC.getBuildingInfo(wall));
	const int old = modifier;
	const auto gain = [&]() {
		const auto value = [&]() { capital->AI_ClearConstructionValueCache(); return capital->AI_buildingValue(wall); };
		modifier = 0;
		const int without = value();
		modifier = -100;
		const int with = value();
		modifier = old;
		return with - without; };
	CHECK(p.countTotalHasCorporation() > 0);
	CHECK(gain() > 0);
	int far = 0;
	for (int i = 0; i < GC.getMap().numPlots() && far == 0; i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (!plot->isWater() && !plot->isPeak() && !plot->isOwned() && plot->getArea() != capital->getArea())
		{
			p.initCity(plot->getX(), plot->getY(), true, true);
			far++;
		}
	}
	CHECK_EQUAL(far, 1);
	CHECK(gain() > 0);
}

struct EventValue : CvPlayerAI
{
	static int get(const CvPlayerAI& p, EventTypes event, const EventTriggeredData& data)
	{
		GC.getGame().getSorenRand().init(7);
		return (p.*&EventValue::AI_eventValue)(event, data);
	}
};

static EventTriggeredData somethingHappens(CvPlayerAI& p, CvPlot* plot = NULL)
{
	EventTriggeredData data;
	data.m_iId = 0;
	data.m_eTrigger = (EventTriggerTypes)0;
	data.m_iTurn = 0;
	data.m_ePlayer = p.getID();
	data.m_iCityId = p.getCapitalCity()->getID();
	data.m_iPlotX = plot ? plot->getX() : INVALID_PLOT_COORD;
	data.m_iPlotY = plot ? plot->getY() : INVALID_PLOT_COORD;
	data.m_iUnitId = -1;
	data.m_eOtherPlayer = NO_PLAYER;
	data.m_iOtherPlayerCityId = -1;
	data.m_eReligion = NO_RELIGION;
	data.m_eCorporation = NO_CORPORATION;
	data.m_eBuilding = NO_BUILDING;
	return data;
}

TEST(the_ai_sees_what_random_events_bring)
{
	startGame("ERA_INDUSTRIAL", 22);
	playTurns(5);
	CvPlayerAI& p = player(0);
	const auto value = [&](const char* event, CvPlot* plot = NULL) { return EventValue::get(p, type<EventTypes>(event), somethingHappens(p, plot)); };

	// Buildings in all cities, and a specialist that comes to the capital
	const char* events[] = {"EVENT_HARBORMASTER_DONE_2", "EVENT_SPORTS_LEAGUE_DONE_2", "EVENT_HORSE_WHISPERING_DONE_3", "EVENT_WARSHIPS_DONE_2", "EVENT_COMET_FRAGMENT_1"};
	for (const char* event : events)
		if (value(event) <= 0)
			failTest(__FILE__, __LINE__, std::string(event) + " is worth " + std::to_string(value(event)));
	CHECK(value("EVENT_OVERWHELM_DONE_2") > value("EVENT_WARSHIPS_DONE_2")); // 2 instead of 1 commerce per harbor
	CHECK(value("EVENT_CHILD_PRODIGY_2") > p.getNumCities() * 15 * 10 + 100); // more than the 15 happy turns

	// A better tile of the capital
	CvPlot* plot = plotXY(p.getCapitalCity()->getX(), p.getCapitalCity()->getY(), 1, 0);
	CHECK(plot->getWorkingCity() == p.getCapitalCity());
	CHECK(value("EVENT_TASTY_MUSHROOMS", plot) > 0);
	CHECK(value("EVENT_JADE_1", plot) > value("EVENT_PARROTS_1", plot));

	// A lost building isn't worth more than two or three times its costs
	const int loss = -value("EVENT_BROKEN_DAM_1");
	CHECK(loss > 0);
	CHECK(loss < 3000);
}

// Federal Reserve lowers the inflation by 5%, so the AI should compare it with 5% of what it pays for inflation.
TEST(the_ai_does_not_overrate_less_inflation)
{
	startGame("ERA_MODERN", 23);
	playTurns(5);
	CvPlayerAI& p = player(0);
	for (int i = 0; i < 100; i++)
		p.initUnit(type<UnitTypes>("UNIT_WARRIOR"), p.getCapitalCity()->getX(), p.getCapitalCity()->getY());
	GC.getGame().setGameTurn(400); // there is no inflation right after the start
	p.updateInflationRate();
	const EventTypes event = type<EventTypes>("EVENT_FEDERAL_RESERVE_1");
	const int inflation = p.calculateInflatedCosts() - p.calculatePreInflatedCosts();
	CHECK(inflation > 0);
	const int saved = 20 * inflation * 5 / 100 * GC.getGameSpeedInfo(GC.getGame().getGameSpeedType()).getVictoryDelayPercent() / 100;
	const int value = EventValue::get(p, event, somethingHappens(player(0)));
	CHECK(value >= saved);
	CHECK(value <= (saved + GC.getEventInfo(event).getAIValue()) * 6 / 5); // some of it is random
}

// The IDs of cities and players are different numbers, but the AI compared them. So it also took its own cities for foreign ones.
TEST(the_ai_only_likes_bonuses_for_foreign_trade_where_there_is_some)
{
	CvBuildingInfo& info = GC.getBuildingInfo(type<BuildingTypes>("BUILDING_MARKET"));
	int domestic = 0, foreign = 0;
	const auto look = [&](CvPlayerAI& ai, const std::string& who)
	{
		int loop;
		for (CvCity* city = ai.firstCity(&loop); city; city = ai.nextCity(&loop))
		{
			int routes = 0, foreignRoutes = 0;
			for (int i = 0; i < city->getTradeRoutes(); i++)
				if (const CvCity* other = city->getTradeCity(i))
				{
					routes++;
					foreignRoutes += other->getTeam() != city->getTeam();
				}
			if (routes == 0)
				continue;
			(foreignRoutes > 0 ? foreign : domestic)++;
			std::map<std::string, Tally> tally;
			for (const auto& bonus : Building::bonuses())
				if (std::string(bonus.first) == "ForeignTradeRouteModifier")
					tryBonuses<CvBuildingInfo>(info, {bonus}, who, [&]
					{
						static_cast<CvCityAI*>(city)->AI_ClearConstructionValueCache();
						return static_cast<CvCityAI*>(city)->AI_buildingValue(type<BuildingTypes>("BUILDING_MARKET"));
					}, tally);
			const Tally& result = tally["ForeignTradeRouteModifier"];
			CHECK_EQUAL(0, result.less);
			if (foreignRoutes == 0 && result.more > 0)
				failTest(__FILE__, __LINE__, who + ": a city that only trades with cities of its team wants a bonus for foreign trade");
			if (foreignRoutes > 0 && !ai.isNoForeignTrade())
				CHECK_USUAL(result.more > 0);
		}
	};
	for (int seed : {30, 50}) // Few cities have foreign trade in such small games.
	{
		playSomeGames(look, ISLANDS, seed, true);
		playSomeGames(look, ONE_CONTINENT, seed, true);
	}
	CHECK_USUAL(domestic > 0);
	CHECK_USUAL(foreign > 0);
	if (getenv("SHOW_TURNS"))
		printf("%d cities with domestic and %d with foreign trade\n", domestic, foreign);
}

// Bureaucracy gives two free workers. That's no disadvantage for an AI that already has too many.
TEST(free_workers_are_never_a_disadvantage)
{
	struct Access : CvCivicInfo { static int& freeWorkers(CvCivicInfo& info) { return info.*(&Access::m_iFreeWorkers); } };
	startGame("ERA_MEDIEVAL", 21);
	playTurns(6);
	CvPlayerAI& p = player(1);
	const CivicTypes civic = unusedCivic(p);
	int& workers = Access::freeWorkers(GC.getCivicInfo(civic));
	const int old = workers;
	const auto gain = [&]() {
		workers = 0;
		const int without = p.AI_civicValue(civic);
		workers = 2;
		return p.AI_civicValue(civic) - without;
	};
	const CvCity* city = p.getCapitalCity();
	for (int i = 0; i < 40; i++)
		p.initUnit(type<UnitTypes>("UNIT_WORKER"), city->getX(), city->getY(), UNITAI_WORKER);
	CHECK_EQUAL(0, gain());
	p.killUnits();
	CHECK(gain() > 0);
	workers = old;
}

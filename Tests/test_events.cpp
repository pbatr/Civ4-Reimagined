#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

// Lets every random event that is possible at the moment happen to every player, and then plays on.
static void letAllEventsHappen(const char* era, int turns, int seed)
{
	startGame(era, seed);
	playTurns(turns);
	std::set<int> happened;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
		for (int trigger = 0; trigger < GC.getNumEventTriggerInfos(); trigger++)
		{
			const CvEventTriggerInfo& info = GC.getEventTriggerInfo((EventTriggerTypes)trigger);
			for (int j = 0; j < info.getNumEvents() && player.isAlive(); j++)
			{
				const EventTypes event = (EventTypes)info.getEvent(j);
				EventTriggeredData* data = player.initTriggeredData((EventTriggerTypes)trigger);
				if (!data)
					break;
				const int id = data->getID();
				player.AI_chooseEvent(id);
				CvWStringBuffer text;
				GAMETEXT.setEventHelp(text, event, id, player.getID());
				if (player.canDoEvent(event, *data))
				{
					player.applyEvent(event, id);
					happened.insert(event);
				}
				player.deleteEventTriggered(id);
			}
		}
	}
	if (getenv("SHOW_TURNS"))
		printf("%d of %d events happened\n", (int)happened.size(), GC.getNumEventInfos());
	CHECK((int)happened.size() > GC.getNumEventInfos() / 10);
	for (const std::string& problem : TestEngine::textProblems())
		failTest(__FILE__, __LINE__, problem);
	playTurns(5);
}

TEST(events_of_an_ancient_game) { letAllEventsHappen("ERA_ANCIENT", 40, 1); }
TEST(events_of_a_renaissance_game) { letAllEventsHappen("ERA_RENAISSANCE", 10, 4); }
TEST(events_of_a_modern_game) { letAllEventsHappen("ERA_MODERN", 6, 6); }

// What the text of an event promises, by the part of the tag after TXT_KEY_EVENT_: the numbers in the text
typedef std::map<std::string, std::vector<int> > Promises;

static const char* const NUMBERS[] = {"GOLD_GAINED", "GOLD_LOST", "GOLD_FROM_PLAYER", "GOLD_TO_PLAYER", "TECH_GAINED_PERCENT", "HAPPY_CITY", "UNHAPPY_CITY", "HAPPY", "UNHAPPY",
	"HEALTH_CITY", "UNHEALTH_CITY", "HEALTH", "UNHEALTH", "FOOD_CITY", "FOOD", "REVOLT_TURNS", "PILLAGE_CITY", "POPULATION_CHANGE_CITY", "POPULATION_CHANGE", "CULTURE_CITY", "CULTURE",
	"FREE_SPECIALIST", "BONUS_UNIT", "FREE_UNIT_SUPPORT", "ESPIONAGE_COST"};
static const char* const RANGES[] = {"GOLD_RANGE_GAINED", "GOLD_RANGE_LOST", "GOLD_RANGE_FROM_PLAYER", "GOLD_RANGE_TO_PLAYER", "PILLAGE_RANGE_CITY"};

static Promises readPromises(EventTypes event, int trigger, PlayerTypes player)
{
	CvWStringBuffer buffer;
	GAMETEXT.setEventHelp(buffer, event, trigger, player);
	const std::wstring wide = buffer.getCString();
	std::string text;
	for (const wchar_t c : wide)
		text += (char)c;
	Promises result;
	std::istringstream words(text);
	std::string word;
	while (words >> word)
		if (word == "PROMISE")
		{
			std::string name;
			int count, value;
			words >> name >> count;
			while (count-- > 0 && words >> value)
				result[name].push_back(value);
		}
	return result;
}

struct State
{
	int gold, population, food, culture, happiness, health, occupation, specialists, units, freeUnits, improvements, points;
	explicit State(CvPlayer& player, CvCity* city, TeamTypes other)
	{
		gold = player.getGold();
		units = player.getNumUnits();
		freeUnits = player.getBaseFreeUnits();
		points = other == NO_TEAM ? 0 : GET_TEAM(player.getTeam()).getEspionagePointsAgainstTeam(other);
		population = city->getPopulation();
		food = city->getFood();
		culture = city->getCulture(city->getOwner());
		happiness = city->getExtraHappiness() + GET_PLAYER(city->getOwner()).getExtraHappiness();
		health = city->getExtraHealth() + GET_PLAYER(city->getOwner()).getExtraHealth();
		occupation = city->getOccupationTimer();
		specialists = improvements = 0;
		for (int i = 0; i < GC.getNumSpecialistInfos(); i++)
			specialists += city->getFreeSpecialistCount((SpecialistTypes)i);
		for (int i = 0; i < NUM_CITY_PLOTS; i++)
			improvements += city->getCityIndexPlot(i) && city->getCityIndexPlot(i)->getImprovementType() != NO_IMPROVEMENT;
	}
};

static int number(Promises& promises, const std::string& name) { return promises.count(name) ? promises[name].at(0) : 0; }

static void compareEvents(const char* era, int turns, int seed)
{
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0;
	for (const char* name : NUMBERS)
		gDLL->addText(("TXT_KEY_EVENT_" + std::string(name)).c_str(), std::wstring(name, name + strlen(name)).insert(0, L" PROMISE ").append(L" 1 %d1 ").c_str(), L"", L"");
	for (const char* name : RANGES)
		gDLL->addText(("TXT_KEY_EVENT_" + std::string(name)).c_str(), std::wstring(name, name + strlen(name)).insert(0, L" PROMISE ").append(L" 2 %d1 %d2 ").c_str(), L"", L"");
	startGame(era, seed);
	playTurns(turns);
	GC.getInitCore().setGameSpeed(type<GameSpeedTypes>("GAMESPEED_MARATHON"));
	for (int i = 0; i < GC.getMap().numPlots(); i++) // new borders would bring the rewards of villages
		if (GC.getMap().plotByIndex(i)->isGoody())
			GC.getMap().plotByIndex(i)->setImprovementType(NO_IMPROVEMENT);
	int compared = 0;
	std::map<std::string, int> kinds;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
		for (int trigger = 0; trigger < GC.getNumEventTriggerInfos(); trigger++)
			for (int j = 0; j < GC.getEventTriggerInfo((EventTriggerTypes)trigger).getNumEvents(); j++)
			{
				const EventTypes event = (EventTypes)GC.getEventTriggerInfo((EventTriggerTypes)trigger).getEvent(j);
				const CvEventInfo& info = GC.getEventInfo(event);
				bool followed = false;
				for (int k = 0; k < GC.getNumEventInfos(); k++)
					followed = followed || info.getAdditionalEventChance(k) > 0 || info.getAdditionalEventTime(k) > 0;
				if (followed || !player.isAlive() || !player.getCapitalCity())
					continue;
				player.setGold(100000);
				for (int k = 0; k < 4; k++) // so that nobody lacks points
					if (k != i)
						GET_TEAM((TeamTypes)i).changeEspionagePointsAgainstTeam((TeamTypes)k, 5000);
				EventTriggeredData* data = player.initTriggeredData((EventTriggerTypes)trigger);
				if (!data)
					break;
				const int id = data->getID();
				if (!player.canDoEvent(event, *data))
				{
					player.deleteEventTriggered(id);
					continue;
				}
				CvCity* city = info.isOtherPlayerCityEffect() && !info.isCityEffect() ? GET_PLAYER(data->m_eOtherPlayer).getCity(data->m_iOtherPlayerCityId) : player.getCity(data->m_iCityId);
				if (!city)
					city = player.getCapitalCity();
				const TeamTypes other = data->m_eOtherPlayer == NO_PLAYER ? NO_TEAM : GET_PLAYER(data->m_eOtherPlayer).getTeam();
				Promises promises = readPromises(event, id, player.getID());
				const bool plotChanges = info.getImprovementChange() != 0 || info.getFeatureChange() != 0;
				const State before(player, city, other);
				player.applyEvent(event, id);
				player.deleteEventTriggered(id);
				const State after(player, city, other);
				compared++;
				for (const auto& promise : promises)
					kinds[promise.first]++;
				const std::string where = std::string(info.getType()) + ": ";
				auto compare = [&](const char* what, int promised, int real) {
					if (promised != real)
						failTest(__FILE__, __LINE__, where + what + ": promised " + std::to_string(promised) + ", got " + std::to_string(real));
				};
				auto within = [&](const char* what, std::vector<int> range, int real) {
					if (range.size() == 2 && (real < range[0] || real > range[1]))
						failTest(__FILE__, __LINE__, where + what + ": promised " + std::to_string(range[0]) + " to " + std::to_string(range[1]) + ", got " + std::to_string(real));
				};
				const int gold = after.gold - before.gold;
				if (promises.count("GOLD_RANGE_GAINED") + promises.count("GOLD_RANGE_LOST") + promises.count("GOLD_RANGE_FROM_PLAYER") + promises.count("GOLD_RANGE_TO_PLAYER") == 0)
					compare("gold", number(promises, "GOLD_GAINED") - number(promises, "GOLD_LOST") + number(promises, "GOLD_FROM_PLAYER") - number(promises, "GOLD_TO_PLAYER"), gold);
				within("gold", promises["GOLD_RANGE_GAINED"], gold);
				within("gold", promises["GOLD_RANGE_FROM_PLAYER"], gold);
				within("lost gold", promises["GOLD_RANGE_LOST"], -gold);
				within("lost gold", promises["GOLD_RANGE_TO_PLAYER"], -gold);
				compare("happiness", number(promises, "HAPPY_CITY") - number(promises, "UNHAPPY_CITY") + number(promises, "HAPPY") - number(promises, "UNHAPPY"), promises.count("HAPPY") || other == NO_TEAM ? after.happiness - before.happiness : 0);
				compare("health", number(promises, "HEALTH_CITY") - number(promises, "UNHEALTH_CITY") + number(promises, "HEALTH") - number(promises, "UNHEALTH"), other == NO_TEAM ? after.health - before.health : 0);
				compare("population", number(promises, "POPULATION_CHANGE_CITY") + number(promises, "POPULATION_CHANGE"), after.population - before.population);
				compare("culture", number(promises, "CULTURE_CITY") + number(promises, "CULTURE"), after.culture - before.culture);
				compare("turns of revolt", number(promises, "REVOLT_TURNS"), after.occupation - before.occupation);
				int specialists = 0;
				for (int k = 0; k < GC.getNumSpecialistInfos(); k++)
					specialists += info.getFreeSpecialistCount(k);
				compare("specialists", specialists, after.specialists - before.specialists);
				if (specialists > 0)
					CHECK(promises.count("FREE_SPECIALIST"));
				if (info.getFoodPercent() == 0 && info.getPopulationChange() == 0)
					compare("food", number(promises, "FOOD_CITY") + number(promises, "FOOD"), after.food - before.food);
				compare("free units", number(promises, "FREE_UNIT_SUPPORT"), after.freeUnits - before.freeUnits);
				if (!info.isDisbandUnit())
					compare("units", number(promises, "BONUS_UNIT"), after.units - before.units);
				if (!plotChanges)
				{
					if (promises.count("PILLAGE_RANGE_CITY") == 0)
						compare("lost improvements", number(promises, "PILLAGE_CITY"), before.improvements - after.improvements);
					within("lost improvements", promises["PILLAGE_RANGE_CITY"], before.improvements - after.improvements);
				}
			}
	}
	if (getenv("SHOW_TURNS"))
		for (const auto& kind : kinds)
			printf("%s: %d times\n", kind.first.c_str(), kind.second);
	CHECK(compared > 20);
}

TEST(events_do_what_they_promise_in_an_ancient_game) { compareEvents("ERA_ANCIENT", 40, 1); }
TEST(events_do_what_they_promise_in_a_renaissance_game) { compareEvents("ERA_RENAISSANCE", 10, 4); }
TEST(events_do_what_they_promise_in_a_modern_game) { compareEvents("ERA_MODERN", 6, 6); }

TEST(looters_can_destroy_as_much_as_they_threaten)
{
	startGame("ERA_RENAISSANCE", 4);
	playTurns(5);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	CvCity* city = player.getCapitalCity();
	const EventTypes looters = type<EventTypes>("EVENT_LOOTERS_2");
	const CvEventInfo& info = GC.getEventInfo(looters);
	EventTriggeredData data;
	data.m_ePlayer = (PlayerTypes)1;
	data.m_eOtherPlayer = (PlayerTypes)0;
	data.m_iCityId = data.m_iOtherPlayerCityId = city->getID();
	std::set<int> destroyed;
	for (int i = 0; i < 40; i++)
	{
		int before = 0, after = 0;
		for (int j = 1; j < NUM_CITY_PLOTS; j++)
		{
			CvPlot* plot = city->getCityIndexPlot(j);
			if (!plot || plot->isWater() || plot->isCity() || plot->getOwner() != 0)
				continue;
			plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
			before++;
		}
		city->applyEvent(looters, data, false);
		for (int j = 1; j < NUM_CITY_PLOTS; j++)
			after += city->getCityIndexPlot(j) && city->getCityIndexPlot(j)->getOwner() == 0 && city->getCityIndexPlot(j)->getImprovementType() == type<ImprovementTypes>("IMPROVEMENT_FARM");
		destroyed.insert(before - after);
	}
	CHECK_EQUAL(info.getMinPillage(), *destroyed.begin());
	CHECK_EQUAL(info.getMaxPillage(), *destroyed.rbegin());
}

// Quests end at the moment that their texts announce

// All technologies that can be learned without one that ends the quest
static std::set<int> learnableWithout(const std::set<int>& ending)
{
	std::set<int> known;
	for (size_t before = (size_t)-1; before != known.size();)
	{
		before = known.size();
		for (int i = 0; i < GC.getNumTechInfos(); i++)
		{
			const CvTechInfo& tech = GC.getTechInfo((TechTypes)i);
			bool possible = !ending.count(i), needsOne = false, hasOne = false;
			for (int j = 0; j < GC.getNUM_AND_TECH_PREREQS(); j++)
				possible &= tech.getPrereqAndTechs(j) == NO_TECH || known.count(tech.getPrereqAndTechs(j));
			for (int j = 0; j < GC.getNUM_OR_TECH_PREREQS(); j++)
				if (tech.getPrereqOrTechs(j) != NO_TECH)
				{
					needsOne = true;
					hasOne |= known.count(tech.getPrereqOrTechs(j)) > 0;
				}
			if (possible && (!needsOne || hasOne))
				known.insert(i);
		}
	}
	return known;
}

static std::set<int> technologiesEnding(const std::string& quest)
{
	std::set<int> ending;
	for (const char* part : {"", "_DONE"}) // The first trigger ends a quest that has begun, and without the second one it can't be completed.
	{
		const CvEventTriggerInfo& trigger = GC.getEventTriggerInfo(type<EventTriggerTypes>(("EVENTTRIGGER_" + quest + part).c_str()));
		for (int i = 0; i < trigger.getNumObsoleteTechs(); i++)
			ending.insert(trigger.getObsoleteTech(i));
	}
	return ending;
}

TEST(quests_end_with_the_era_in_their_texts)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_GREECE"});
	const std::pair<const char*, const char*> quests[] = {
		{"WAR_CHARIOTS", "ERA_CLASSICAL"}, {"ELITE_SWORDS", "ERA_MEDIEVAL"}, {"HORSE_WHISPERING", "ERA_RENAISSANCE"}, {"CLASSIC_LITERATURE", "ERA_RENAISSANCE"},
		{"MASTER_BLACKSMITH", "ERA_RENAISSANCE"}, {"SPORTS_LEAGUE", "ERA_RENAISSANCE"}, {"HARBORMASTER", "ERA_INDUSTRIAL"}};
	for (const auto& quest : quests)
	{
		const int era = type<EraTypes>(quest.second);
		const std::set<int> ending = technologiesEnding(quest.first);
		for (int tech : ending)
			if (GC.getTechInfo((TechTypes)tech).getEra() < era)
				failTest(__FILE__, __LINE__, std::string(quest.first) + " already ends with " + GC.getTechInfo((TechTypes)tech).getType());
		for (int tech : learnableWithout(ending))
			if (GC.getTechInfo((TechTypes)tech).getEra() >= era)
				failTest(__FILE__, __LINE__, std::string(quest.first) + " doesn't end with " + GC.getTechInfo((TechTypes)tech).getType());
	}
}

TEST(quests_end_with_the_technologies_in_their_texts)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_GREECE"});
	CHECK(technologiesEnding("WARSHIPS") == std::set<int>({type<TechTypes>("TECH_GUILDS")}));
	const std::set<int> announced = {type<TechTypes>("TECH_CHEMISTRY"), type<TechTypes>("TECH_ECONOMICS"), type<TechTypes>("TECH_MILITARY_TRADITION")};
	const std::set<int> known = learnableWithout(announced);
	for (int tech : technologiesEnding("BEST_DEFENSE"))
		CHECK(!known.count(tech)); // Further ones are fine if one of the announced ones is needed for them.
	for (int tech : announced)
		CHECK(technologiesEnding("BEST_DEFENSE").count(tech));
}

// Some events need a number of buildings in the whole world, no matter who owns them.
TEST(events_count_the_buildings_of_everybody)
{
	const EventTriggerTypes trigger = type<EventTriggerTypes>("EVENTTRIGGER_DEFECTING_AGENT");
	const BuildingTypes agency = type<BuildingTypes>("BUILDING_INTELLIGENCE_AGENCY");
	const int needed = GC.getEventTriggerInfo(trigger).getNumBuildingsGlobal();
	CHECK_EQUAL(5, needed);
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE", "CIVILIZATION_INCA"}, "ERA_MODERN", 24);
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
			GET_PLAYER((PlayerTypes)i).found(4 + 7 * i, 4 + 7 * j);
		for (int j = 0; j < i; j++)
			GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
	}
	CvPlayer& china = GET_PLAYER((PlayerTypes)0);
	int loop, built = 0;
	const auto possible = [&](CvPlayer& player) { return player.initTriggeredData(trigger) != NULL; };
	// two of China's cities: with three players, these used to count as six
	for (CvCity* city = china.firstCity(&loop); city && built < 2; city = china.nextCity(&loop), built++)
		city->setNumRealBuilding(agency, 1);
	CHECK(!possible(china));
	for (int i = 1; i < 3; i++)
		for (CvCity* city = GET_PLAYER((PlayerTypes)i).firstCity(&loop); city && built < needed; city = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
		{
			for (int j = 0; j < 3; j++)
				CHECK(!possible(GET_PLAYER((PlayerTypes)j)));
			city->setNumRealBuilding(agency, 1);
			built++;
		}
	CHECK_EQUAL(needed, built);
	for (int j = 0; j < 3; j++)
		CHECK(possible(GET_PLAYER((PlayerTypes)j)));
}

// Makes up what an event is about, instead of waiting for the right circumstances.
static EventTriggeredData* prepareEvent(CvPlayerAI& player, EventTriggerTypes trigger, int variant)
{
	const CvEventTriggerInfo& info = GC.getEventTriggerInfo(trigger);
	int loop;
	CvCity* city = player.getCapitalCity();
	for (int i = 0; i < variant % 3 && city; i++)
		city = i ? player.nextCity(&loop) : player.firstCity(&loop);
	if (!city)
		return NULL;
	const PlayerTypes other = (PlayerTypes)((player.getID() + 1 + variant % 3) % 4);
	CvCity* theirs = GET_PLAYER(other).getCapitalCity();
	if (!theirs)
		return NULL;
	CvPlot* plot = city->getCityIndexPlot(1 + variant * 5 % 20);
	if (!plot)
		plot = city->plot();
	const ReligionTypes religion = variant % 2 && player.getStateReligion() != NO_RELIGION ? player.getStateReligion() : (ReligionTypes)(variant % GC.getNumReligionInfos());
	BuildingTypes building = NO_BUILDING;
	for (int i = 0; i < info.getNumBuildingsRequired() && building == NO_BUILDING; i++)
		if (info.getBuildingRequired(i) != NO_BUILDINGCLASS)
			building = (BuildingTypes)GC.getCivilizationInfo(player.getCivilizationType()).getCivilizationBuildings(info.getBuildingRequired(i));
	CvUnit* unit = NULL;
	for (int i = 0; i < info.getNumUnitsRequired() && !unit; i++)
	{
		const UnitTypes needed = (UnitTypes)GC.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(info.getUnitRequired(i));
		if (needed != NO_UNIT && GC.getUnitInfo(needed).getDomainType() == DOMAIN_LAND)
			unit = player.initUnit(needed, city->getX(), city->getY());
	}
	if (building != NO_BUILDING)
		city->setNumRealBuilding(building, 1);
	EventTriggeredData* data = player.addEventTriggered();
	data->m_eTrigger = trigger;
	data->m_ePlayer = player.getID();
	data->m_iTurn = GC.getGame().getGameTurn();
	data->m_iCityId = city->getID();
	data->m_iPlotX = plot->getX();
	data->m_iPlotY = plot->getY();
	data->m_eOtherPlayer = info.isPickPlayer() ? other : NO_PLAYER;
	data->m_iOtherPlayerCityId = info.isPickPlayer() ? theirs->getID() : -1;
	data->m_eReligion = info.isPickReligion() ? religion : NO_RELIGION;
	data->m_eCorporation = info.isPickCorporation() ? (CorporationTypes)(variant % GC.getNumCorporationInfos()) : NO_CORPORATION;
	data->m_iUnitId = unit ? unit->getID() : -1;
	data->m_eBuilding = building;
	return data;
}

TEST(every_event_can_happen)
{
	std::set<int> happened, all;
	int variant = getenv("SEED") ? atoi(getenv("SEED")) : 0;
	for (const char* era : {"ERA_CLASSICAL", "ERA_INDUSTRIAL"})
	{
		startGame(era, 3 + variant);
		for (int i = 0; i < GC.getNumEventInfos(); i++)
			TestEngine::fulfilledConditions().insert(GC.getEventInfo((EventTypes)i).getPythonCanDo());
		playTurns(12);
		for (int i = 0; i < 4; i++)
			for (int j = 0; j < i; j++)
				GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
		for (int round = 0; round < 6; round++, variant++)
		{
			CvPlayerAI& player = GET_PLAYER((PlayerTypes)(round % 4));
			for (int j = 0; j < GC.getNumBonusInfos(); j++) // for gifts to others
				player.changeBonusImport((BonusTypes)j, 2);
			for (int trigger = 0; trigger < GC.getNumEventTriggerInfos() && player.isAlive(); trigger++)
			{
				const CvEventTriggerInfo& info = GC.getEventTriggerInfo((EventTriggerTypes)trigger);
				for (int j = 0; j < info.getNumEvents(); j++)
				{
					const EventTypes event = (EventTypes)info.getEvent(j);
					all.insert(event);
					if (happened.count(event))
						continue;
					player.setGold(100000);
					GET_PLAYER((PlayerTypes)((player.getID() + 1 + variant % 3) % 4)).setGold(100000);
					EventTriggeredData* data = prepareEvent(player, (EventTriggerTypes)trigger, variant);
					if (!data)
						continue;
					const int id = data->getID();
					CvWStringBuffer text;
					GAMETEXT.setEventHelp(text, event, id, player.getID());
					if (player.canDoEvent(event, *data))
					{
						player.applyEvent(event, id);
						happened.insert(event);
					}
					player.deleteEventTriggered(id);
				}
			}
			for (int i = 0; i < 4; i++) // most wars of the events should end again
				for (int j = 0; j < i; j++)
					if (GET_TEAM((TeamTypes)i).isAtWar((TeamTypes)j))
						GET_TEAM((TeamTypes)i).makePeace((TeamTypes)j);
			for (int j = 0; j < GC.getNumBonusInfos(); j++)
				player.changeBonusImport((BonusTypes)j, -2);
			playTurns(1);
			checkTotals("after many events");
		}
	}
	if (getenv("SHOW_TURNS"))
		for (const int event : all)
			if (!happened.count(event))
				printf("%s didn't happen\n", GC.getEventInfo((EventTypes)event).getType());
	if (getenv("SHOW_TURNS"))
		printf("%d of %d events happened\n", (int)happened.size(), (int)all.size());
	for (const std::string& problem : TestEngine::textProblems())
		failTest(__FILE__, __LINE__, problem);
	CHECK(happened.size() * 10 > all.size() * 9);
}

static EventTriggeredData* aboutPlayers(const char* trigger, CvPlayerAI& player, PlayerTypes other)
{
	EventTriggeredData* data = player.addEventTriggered();
	data->m_eTrigger = type<EventTriggerTypes>(trigger);
	data->m_ePlayer = player.getID();
	data->m_iTurn = GC.getGame().getGameTurn();
	data->m_eOtherPlayer = other;
	// New data contains whatever was in the memory before.
	data->m_iCityId = data->m_iOtherPlayerCityId = data->m_iUnitId = -1;
	data->m_iPlotX = data->m_iPlotY = INVALID_PLOT_COORD;
	data->m_eReligion = NO_RELIGION;
	data->m_eCorporation = NO_CORPORATION;
	data->m_eBuilding = NO_BUILDING;
	return data;
}

TEST(brothers_in_need_get_the_resource_of_the_event)
{
	startGame("ERA_CLASSICAL", 3);
	playTurns(3);
	connectEverybody();
	CvPlayerAI& giver = GET_PLAYER((PlayerTypes)1);
	CvPlayerAI& receiver = GET_PLAYER((PlayerTypes)2);
	CHECK(giver.canTradeNetworkWith(receiver.getID()));
	int gifts = 0;
	const CvEventTriggerInfo& trigger = GC.getEventTriggerInfo(type<EventTriggerTypes>("EVENTTRIGGER_BROTHERS_IN_NEED"));
	for (int i = 0; i < trigger.getNumEvents(); i++)
	{
		const EventTypes event = (EventTypes)trigger.getEvent(i);
		const BonusTypes bonus = (BonusTypes)GC.getEventInfo(event).getBonusGift();
		if (bonus == NO_BONUS)
			continue;
		if (receiver.getNumAvailableBonuses(bonus) > 0)
			continue; // no need
		const int before = giver.getNumTradeableBonuses(bonus);
		if (before < 2) // nobody gives away the only one
		{
			EventTriggeredData* data = aboutPlayers("EVENTTRIGGER_BROTHERS_IN_NEED", giver, receiver.getID());
			CHECK(!giver.canDoEvent(event, *data));
			giver.deleteEventTriggered(data->getID());
			giver.getCapitalCity()->changeFreeBonus(bonus, 2 - before);
		}
		const int own = giver.getNumAvailableBonuses(bonus), deals = GC.getGame().getNumDeals();
		EventTriggeredData* data = aboutPlayers("EVENTTRIGGER_BROTHERS_IN_NEED", giver, receiver.getID());
		CHECK(giver.canDoEvent(event, *data));
		giver.applyEvent(event, data->getID());
		CHECK_EQUAL(deals + 1, GC.getGame().getNumDeals());
		CHECK_EQUAL(1, receiver.getNumAvailableBonuses(bonus));
		CHECK_EQUAL(own - 1, giver.getNumAvailableBonuses(bonus));
		CHECK(!giver.canDoEvent(event, *aboutPlayers("EVENTTRIGGER_BROTHERS_IN_NEED", giver, receiver.getID())));
		gifts++;
	}
	CHECK_USUAL(gifts >= 4);
	checkTotals("after the gifts");
	playTurns(3);
	checkTotals("later");
}

TEST(a_discovered_spy_can_cause_a_war)
{
	startGame("ERA_INDUSTRIAL", 4);
	playTurns(2);
	connectEverybody();
	CvPlayerAI& spying = GET_PLAYER((PlayerTypes)1);
	const EventTypes event = type<EventTypes>("EVENT_SPY_DISCOVERED_3");
	EventTriggeredData* data = aboutPlayers("EVENTTRIGGER_SPY_DISCOVERED", spying, (PlayerTypes)2);
	CHECK(!GET_TEAM((TeamTypes)1).isAtWar((TeamTypes)2));
	CHECK(!spying.canDoEvent(event, *data)); // needs four cities, says Python
	TestEngine::fulfilledConditions().insert("canDoSpyDiscovered3");
	CHECK(spying.canDoEvent(event, *data));
	const int freeUnits = spying.getBaseFreeUnits(), happyTurns = spying.getCapitalCity()->getHappinessTimer();
	spying.applyEvent(event, data->getID());
	CHECK(GET_TEAM((TeamTypes)1).isAtWar((TeamTypes)2));
	CHECK_EQUAL(WARPLAN_LIMITED, GET_TEAM((TeamTypes)2).AI_getWarPlan((TeamTypes)1));
	CHECK_EQUAL(freeUnits + GC.getEventInfo(event).getFreeUnitSupport(), spying.getBaseFreeUnits());
	CHECK_EQUAL(happyTurns + GC.getEventInfo(event).getHappyTurns(), spying.getCapitalCity()->getHappinessTimer());
	CHECK(!spying.canDoEvent(event, *aboutPlayers("EVENTTRIGGER_SPY_DISCOVERED", spying, (PlayerTypes)2))); // They already fight.
	checkTotals("after the declaration of war");
	playTurns(5);
	checkTotals("later");
}

static int citiesWith(ReligionTypes religion, int first, int last)
{
	int result = 0;
	for (int i = first; i <= last; i++)
		result += GET_PLAYER((PlayerTypes)i).getHasReligionCount(religion);
	return result;
}

// Nobody is named in these events, so the cities of all others count.
TEST(events_about_nobody_spread_the_religion_to_all_others)
{
	const std::pair<const char*, const char*> EVENTS[] = {{"EVENTTRIGGER_PACIFIST_SAINT", "EVENT_PACIFIST_SAINT"},
		{"EVENTTRIGGER_BLESSED_SEA_DONE", "EVENT_BLESSED_SEA_DONE_1"}, {"EVENTTRIGGER_NOBLE_KNIGHTS_DONE", "EVENT_NOBLE_KNIGHTS_DONE_2"}};
	for (const auto& names : EVENTS)
	{
		startGame("ERA_MEDIEVAL", 5);
		playTurns(2);
		TestEngine::fulfilledConditions().insert("canApplyNobleKnightsDone2");
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
		const ReligionTypes religion = type<ReligionTypes>("RELIGION_JUDAISM");
		int loop, own = 0, others = 0;
		for (int i = 0; i < 4; i++)
			for (CvCity* city = GET_PLAYER((PlayerTypes)i).firstCity(&loop); city; city = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
			{
				if (city->isHasReligion(religion))
					city->setHasReligion(religion, false, false);
				(i == 1 ? own : others) += !city->isHasReligion(religion);
			}
		const EventTypes event = type<EventTypes>(names.second);
		const CvEventInfo& info = GC.getEventInfo(event);
		const int ownBefore = citiesWith(religion, 1, 1), allBefore = citiesWith(religion, 0, 3);
		EventTriggeredData* data = aboutPlayers(names.first, player, NO_PLAYER);
		data->m_eReligion = religion;
		CHECK(player.canDoEvent(event, *data));
		player.applyEvent(event, data->getID());
		const int ownNew = citiesWith(religion, 1, 1) - ownBefore, allNew = citiesWith(religion, 0, 3) - allBefore;
		CHECK_EQUAL(std::min(own, info.getConvertOwnCities()), ownNew);
		CHECK_EQUAL(std::min(others, info.getConvertOtherCities()), allNew - ownNew);
		checkTotals(names.second);
	}
}

TEST(events_about_somebody_spread_the_religion_only_to_them)
{
	startGame("ERA_MEDIEVAL", 6);
	playTurns(2);
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_JUDAISM");
	int loop;
	for (int i = 0; i < 4; i++)
		for (CvCity* city = GET_PLAYER((PlayerTypes)i).firstCity(&loop); city; city = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
			if (city->isHasReligion(religion))
				city->setHasReligion(religion, false, false);
	const int before = citiesWith(religion, 0, 0) + citiesWith(religion, 3, 3), theirs = citiesWith(religion, 2, 2);
	const EventTypes event = type<EventTypes>("EVENT_RABBI_1");
	EventTriggeredData* data = aboutPlayers("EVENTTRIGGER_RABBI", player, (PlayerTypes)2);
	data->m_eReligion = religion;
	data->m_iCityId = player.getCapitalCity()->getID();
	CHECK(player.canDoEvent(event, *data));
	player.applyEvent(event, data->getID());
	CHECK_EQUAL(before, citiesWith(religion, 0, 0) + citiesWith(religion, 3, 3));
	CHECK(citiesWith(religion, 2, 2) > theirs);
	checkTotals("after the event");
}

// An effect on a city needs a trigger that finds one. Otherwise nobody can ever choose it.
TEST(events_about_a_city_have_a_city)
{
	for (int i = 0; i < GC.getNumEventTriggerInfos(); i++)
	{
		const CvEventTriggerInfo& trigger = GC.getEventTriggerInfo((EventTriggerTypes)i);
		if (trigger.isPickCity() || isPlotEventTrigger((EventTriggerTypes)i) || !CvString(trigger.getPythonCanDo()).empty()) // Python can choose the city, too.
			continue;
		for (int j = 0; j < trigger.getNumEvents(); j++)
			if (GC.getEventInfo((EventTypes)trigger.getEvent(j)).isCityEffect())
				failTest(__FILE__, __LINE__, std::string(trigger.getType()) + " doesn't choose a city for " + GC.getEventInfo((EventTypes)trigger.getEvent(j)).getType());
	}
}

TEST(events_about_a_city_happen_there)
{
	const std::pair<const char*, const char*> EVENTS[] = {{"EVENTTRIGGER_MEDIEVAL_FORENSICS", "EVENT_MEDIEVAL_FORENSICS"},
		{"EVENTTRIGGER_DEAD_ARTIST", "EVENT_DEAD_ARTIST"}, {"EVENTTRIGGER_LOCAL_HERO_1", "EVENT_LOCAL_HERO_1"}, {"EVENTTRIGGER_LOCAL_HERO_1", "EVENT_LOCAL_HERO_2"}};
	for (const auto& names : EVENTS)
	{
		startGame("ERA_CLASSICAL", 7);
		playTurns(2);
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
		player.setGold(1000);
		const EventTypes event = type<EventTypes>(names.second);
		const CvEventInfo& info = GC.getEventInfo(event);
		EventTriggeredData* data = player.initTriggeredData(type<EventTriggerTypes>(names.first));
		CHECK(data != NULL);
		if (!data)
			continue;
		CvCity* city = player.getCity(data->m_iCityId);
		CHECK(city != NULL);
		if (!city)
			continue;
		CHECK(data->m_szText.find(L"%s2_city") == std::wstring::npos);
		if (names.first == std::string("EVENTTRIGGER_MEDIEVAL_FORENSICS"))
			CHECK(city->isCapital());
		if (names.second == std::string("EVENT_LOCAL_HERO_2"))
			for (int i = 0; i < GC.getNumBuildingInfos(); i++)
				if (GC.getBuildingInfo((BuildingTypes)i).getBuildingClassType() == info.getBuildingClass())
					city->setNumRealBuilding((BuildingTypes)i, 0); // needs the space for the monument
		const int culture = city->getCultureTimes100(player.getID()), spies = city->getCommerceRateTimes100(COMMERCE_ESPIONAGE);
		CHECK(player.canDoEvent(event, *data));
		player.applyEvent(event, data->getID());
		CHECK_EQUAL(culture + 100 * info.getCulture(), city->getCultureTimes100(player.getID()));
		if (names.first == std::string("EVENTTRIGGER_MEDIEVAL_FORENSICS"))
			CHECK(city->getCommerceRateTimes100(COMMERCE_ESPIONAGE) >= spies + 200);
		if (info.getBuildingChange() > 0)
			CHECK_EQUAL(1, city->getNumRealBuilding((BuildingTypes)GC.getCivilizationInfo(player.getCivilizationType()).getCivilizationBuildings(info.getBuildingClass())));
		checkTotals(names.second);
	}
}

// Whether players can own what a trigger asks for before they learn a technology that ends it
TEST(every_event_trigger_can_happen_before_it_is_obsolete)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_GREECE"});
	const auto report = [](const CvInfoBase& trigger, const std::string& problem) { failTest(__FILE__, __LINE__, std::string(trigger.getType()) + ": " + problem); };
	for (int i = 0; i < GC.getNumEventTriggerInfos(); i++)
	{
		const CvEventTriggerInfo& trigger = GC.getEventTriggerInfo((EventTriggerTypes)i);
		std::set<int> ending;
		for (int j = 0; j < trigger.getNumObsoleteTechs(); j++)
			ending.insert(trigger.getObsoleteTech(j));
		const std::set<int> known = learnableWithout(ending);
		const auto knows = [&](int tech) { return tech == NO_TECH || known.count(tech) > 0; };
		bool one = trigger.getNumPrereqOrTechs() == 0;
		for (int j = 0; j < trigger.getNumPrereqOrTechs(); j++)
			one |= knows(trigger.getPrereqOrTechs(j));
		if (!one)
			report(trigger, "every technology that allows it comes after it is obsolete");
		for (int j = 0; j < trigger.getNumPrereqAndTechs(); j++)
			if (!knows(trigger.getPrereqAndTechs(j)))
				report(trigger, std::string("obsolete before ") + GC.getTechInfo((TechTypes)trigger.getPrereqAndTechs(j)).getType());
		if (trigger.getCivic() != NO_CIVIC && !knows(GC.getCivicInfo((CivicTypes)trigger.getCivic()).getTechPrereq()))
			report(trigger, "obsolete before the civic");
		one = trigger.getNumBuildingsRequired() == 0;
		for (int j = 0; j < trigger.getNumBuildingsRequired(); j++)
			for (int k = 0; k < GC.getNumBuildingInfos(); k++)
			{
				const CvBuildingInfo& building = GC.getBuildingInfo((BuildingTypes)k);
				bool possible = building.getBuildingClassType() == trigger.getBuildingRequired(j) && knows(building.getPrereqAndTech());
				for (int l = 0; l < GC.getNUM_BUILDING_AND_TECH_PREREQS(); l++)
					possible &= knows(building.getPrereqAndTechs(l));
				one |= possible;
			}
		if (!one)
			report(trigger, "obsolete before the buildings");
		one = trigger.getNumUnitsRequired() == 0;
		for (int j = 0; j < trigger.getNumUnitsRequired(); j++)
			for (int k = 0; k < GC.getNumUnitInfos(); k++)
			{
				const CvUnitInfo& unit = GC.getUnitInfo((UnitTypes)k);
				bool possible = unit.getUnitClassType() == trigger.getUnitRequired(j) && knows(unit.getPrereqAndTech());
				for (int l = 0; l < GC.getNUM_UNIT_AND_TECH_PREREQS(); l++)
					possible &= knows(unit.getPrereqAndTechs(l));
				one |= possible;
			}
		if (!one)
			report(trigger, "obsolete before the units");
		one = trigger.getNumImprovementsRequired() == 0;
		for (int j = 0; j < trigger.getNumImprovementsRequired(); j++)
			one |= trigger.getImprovementRequired(j) == NO_IMPROVEMENT || trigger.getImprovementRequired(j) == type<ImprovementTypes>("IMPROVEMENT_CITY_RUINS"); // no need to build it
		for (int j = 0; j < trigger.getNumImprovementsRequired(); j++)
			for (int k = 0; k < GC.getNumBuildInfos(); k++)
				for (int improvement = GC.getBuildInfo((BuildTypes)k).getImprovement(), steps = 0; improvement != NO_IMPROVEMENT && steps < 5; improvement = GC.getImprovementInfo((ImprovementTypes)improvement).getImprovementUpgrade(), steps++)
					one |= improvement == trigger.getImprovementRequired(j) && knows(GC.getBuildInfo((BuildTypes)k).getTechPrereq());
		if (!one)
			report(trigger, "obsolete before the improvements");
		for (int j = 0; j < trigger.getNumEvents(); j++)
		{
			const CvEventInfo& event = GC.getEventInfo((EventTypes)trigger.getEvent(j));
			if (!knows(event.getPrereqTech()))
				report(trigger, std::string("obsolete before the technology for ") + event.getType());
		}
	}
}

TEST(events_about_a_unit_happen_where_it_is)
{
	for (const char* name : {"EVENTTRIGGER_MAN_NAMED_JED", "EVENTTRIGGER_BERMUDA_TRIANGLE", "EVENTTRIGGER_BARBARISM", "EVENTTRIGGER_MISSIONARY"})
	{
		startGame("ERA_RENAISSANCE", 8);
		playTurns(2);
		const EventTriggerTypes trigger = type<EventTriggerTypes>(name);
		const CvEventTriggerInfo& info = GC.getEventTriggerInfo(trigger);
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
		const UnitTypes needed = (UnitTypes)GC.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(info.getUnitRequired(0));
		const bool ship = GC.getUnitInfo(needed).getDomainType() == DOMAIN_SEA;
		const UnitTypes other = type<UnitTypes>(ship ? "UNIT_WORKBOAT" : "UNIT_WORKER");
		// The event can be about the units on two of these plots, but not about those on the rest.
		std::vector<CvPlot*> plots;
		for (int i = 0; i < GC.getMap().numPlots() && plots.size() < 6; i++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			if (plot->isWater() != ship || plot->isImpassable() || plot->isCity() || plot->getNumUnits() > 0 || (info.isOwnPlot() && plot->getOwner() != 1))
				continue;
			plot->setImprovementType(NO_IMPROVEMENT);
			plot->setBonusType(NO_BONUS);
			plot->setFeatureType(NO_FEATURE);
			if (info.getPlotType() != NO_PLOT)
				plot->setPlotType((PlotTypes)info.getPlotType(), false, false);
			if (info.getNumTerrainsRequired() > 0)
				plot->setTerrainType((TerrainTypes)info.getTerrainRequired(0), false, false);
			if (info.getNumFeaturesRequired() > 0)
				plot->setFeatureType((FeatureTypes)info.getFeatureRequired(0));
			if (info.getNumBonusesRequired() > 0)
				plot->setBonusType((BonusTypes)info.getBonusRequired(0));
			if (info.getNumImprovementsRequired() > 0)
				plot->setImprovementType((ImprovementTypes)info.getImprovementRequired(0));
			plots.push_back(plot);
		}
		CHECK(plots.size() >= 3);
		for (size_t i = 0; i < plots.size(); i++)
			player.initUnit(i == 1 || i == 2 ? needed : other, plots[i]->getX(), plots[i]->getY());
		int found = 0;
		for (int i = 0; i < 20; i++)
		{
			EventTriggeredData* data = player.initTriggeredData(trigger);
			if (!data)
				continue;
			found++;
			const CvUnit* unit = player.getUnit(data->m_iUnitId);
			CHECK(unit && unit->getX() == data->m_iPlotX && unit->getY() == data->m_iPlotY);
			player.deleteEventTriggered(data->getID());
		}
		if (found < 20)
			failTest(__FILE__, __LINE__, std::string(name) + " found its unit only " + std::to_string(found) + " times");
	}
}

// Whoever hides a fugitive makes the worst enemy of their neighbor angry, if there is one.
TEST(a_fugitive_can_upset_the_worst_enemy_of_the_other_player)
{
	startGame("ERA_CLASSICAL", 5);
	playTurns(2);
	connectEverybody();
	const EventTypes event = type<EventTypes>("EVENT_FUGITIVE_4");
	const int change = GC.getEventInfo(event).getTheirEnemyAttitudeModifier();
	CHECK(change < 0);
	CvPlayerAI& hiding = GET_PLAYER((PlayerTypes)1);
	CvPlayerAI& other = GET_PLAYER((PlayerTypes)2);
	const auto hates = [&](int enemy)
	{
		for (int i = 0; i < 4; i++)
			if (i != other.getID())
				other.AI_setAttitudeExtra((PlayerTypes)i, i == enemy ? -100 : 100);
		other.AI_updateAttitudeCache();
		GET_TEAM(other.getTeam()).AI_updateWorstEnemy();
		CHECK_EQUAL(enemy, GET_TEAM(other.getTeam()).AI_getWorstEnemy());
	};
	const auto possible = [&]
	{
		EventTriggeredData* data = aboutPlayers("EVENTTRIGGER_FUGITIVE", hiding, other.getID());
		const bool result = hiding.canDoEvent(event, *data);
		hiding.deleteEventTriggered(data->getID());
		return result;
	};
	hates(NO_TEAM);
	CHECK(!possible());
	hates(hiding.getTeam());
	CHECK(!possible());
	hates(3);
	CHECK(possible());
	CvPlayerAI& enemy = GET_PLAYER((PlayerTypes)3);
	EventTriggeredData* data = aboutPlayers("EVENTTRIGGER_FUGITIVE", hiding, other.getID());
	CvWStringBuffer help;
	GAMETEXT.setEventHelp(help, event, data->getID(), hiding.getID());
	CHECK(!help.isEmpty());
	const int theirs = enemy.AI_getMemoryCount(hiding.getID(), MEMORY_EVENT_BAD_TO_US);
	const int ours = hiding.AI_getMemoryCount(enemy.getID(), MEMORY_EVENT_BAD_TO_US);
	const int uninvolved = other.AI_getMemoryCount(hiding.getID(), MEMORY_EVENT_BAD_TO_US);
	const int attitude = enemy.AI_getAttitudeVal(hiding.getID(), false);
	hiding.applyEvent(event, data->getID());
	CHECK_EQUAL(theirs - change, enemy.AI_getMemoryCount(hiding.getID(), MEMORY_EVENT_BAD_TO_US));
	CHECK_EQUAL(ours - change, hiding.AI_getMemoryCount(enemy.getID(), MEMORY_EVENT_BAD_TO_US));
	CHECK_EQUAL(uninvolved, other.AI_getMemoryCount(hiding.getID(), MEMORY_EVENT_BAD_TO_US));
	CHECK(enemy.AI_getAttitudeVal(hiding.getID(), false) <= attitude);
	checkTotals("after the fugitive");
	playTurns(3);
	checkTotals("later");
}

// For example the palace makes more people happy after "Little Princess". When it moves, that must not stay behind.
TEST(happiness_and_health_from_events_disappear_with_the_building)
{
	startGame("ERA_CLASSICAL", 3);
	playTurns(2);
	CvPlayerAI& p = GET_PLAYER((PlayerTypes)1);
	CvCity* city = p.getCapitalCity();
	const BuildingTypes granary = type<BuildingTypes>("BUILDING_GRANARY");
	const BuildingClassTypes granaries = (BuildingClassTypes)GC.getBuildingInfo(granary).getBuildingClassType();
	CHECK_EQUAL((int)granary, (int)GC.getCivilizationInfo(p.getCivilizationType()).getCivilizationBuildings(granaries));
	city->setNumRealBuilding(granary, 0);
	for (const int change : {2, -2})
	{
		const int goodHappiness = city->getBuildingGoodHappiness(), badHappiness = city->getBuildingBadHappiness();
		const int goodHealth = city->getBuildingGoodHealth(), badHealth = city->getBuildingBadHealth();
		city->setNumRealBuilding(granary, 1);
		city->setBuildingHappyChange(granaries, change);
		city->setBuildingHealthChange(granaries, change);
		checkTotals("after the event");
		city->setNumRealBuilding(granary, 0);
		checkTotals("without the building");
		CHECK_EQUAL(goodHappiness, city->getBuildingGoodHappiness());
		CHECK_EQUAL(badHappiness, city->getBuildingBadHappiness());
		CHECK_EQUAL(goodHealth, city->getBuildingGoodHealth());
		CHECK_EQUAL(badHealth, city->getBuildingBadHealth());
		city->setNumRealBuilding(granary, 1); // It comes back with the building, like yields and commerce from events.
		checkTotals("with the building again");
		city->setBuildingHappyChange(granaries, 0);
		city->setBuildingHealthChange(granaries, 0);
		city->setNumRealBuilding(granary, 0);
		checkTotals("without everything");
	}
}

// A city that changes its owner keeps what events did to its buildings.
TEST(bonuses_from_events_survive_a_new_owner)
{
	for (const bool conquest : {true, false})
	{
		startGame("ERA_RENAISSANCE", 5);
		playTurns(2);
		GC.getGame().setOption(GAMEOPTION_NO_CITY_RAZING, true);
		CvPlayerAI& before = GET_PLAYER((PlayerTypes)1);
		CvPlayerAI& after = GET_PLAYER((PlayerTypes)2);
		CvCity* city = before.getCapitalCity();
		CvPlot* plot = city->plot();
		const BuildingClassTypes granaries = type<BuildingClassTypes>("BUILDINGCLASS_GRANARY");
		const BuildingTypes granary = (BuildingTypes)GC.getCivilizationInfo(before.getCivilizationType()).getCivilizationBuildings(granaries);
		city->setNumRealBuilding(granary, 1);
		city->setBuildingHappyChange(granaries, 2);
		city->setBuildingHealthChange(granaries, -1);
		city->setBuildingYieldChange(granaries, YIELD_PRODUCTION, 3);
		city->setBuildingCommerceChange(granaries, COMMERCE_GOLD, 4);
		checkTotals("before");
		after.acquireCity(city, conquest, !conquest, true);
		city = plot->getPlotCity();
		CHECK(city != NULL && city->getOwner() == after.getID());
		if (!city)
			return;
		checkTotals("after");
		const BuildingTypes theirs = (BuildingTypes)GC.getCivilizationInfo(after.getCivilizationType()).getCivilizationBuildings(granaries);
		if (city->getNumRealBuilding(theirs) == 0)
			city->setNumRealBuilding(theirs, 1); // Some buildings are destroyed in the war.
		else
		{
			CHECK_EQUAL(2, city->getBuildingHappyChange(granaries));
			CHECK_EQUAL(-1, city->getBuildingHealthChange(granaries));
			CHECK_EQUAL(3, city->getBuildingYieldChange(granaries, YIELD_PRODUCTION));
			CHECK_EQUAL(4, city->getBuildingCommerceChange(granaries, COMMERCE_GOLD));
		}
		checkTotals("with a granary");
		city->setNumRealBuilding(theirs, 0);
		checkTotals("without the granary");
	}
}

// It needs Free Market and two corporations, one of them with its headquarters in the empire. The event itself is in Python.
TEST(the_great_depression_can_happen)
{
	startGame("ERA_MODERN", 6);
	playTurns(2);
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
	const EventTriggerTypes trigger = type<EventTriggerTypes>("EVENTTRIGGER_GREAT_DEPRESSION");
	const CivicTypes market = type<CivicTypes>("CIVIC_FREE_MARKET");
	CvCity* city = player.getCapitalCity();
	const CivicOptionTypes option = (CivicOptionTypes)GC.getCivicInfo(market).getCivicOptionType();
	CorporationTypes second = (CorporationTypes)1; // Competitors can't share a city.
	while (GC.getGame().isCompetingCorporation((CorporationTypes)0, second))
		second = (CorporationTypes)(second + 1);
	GC.getGame().setHeadquarters((CorporationTypes)0, city, false);
	GC.getGame().setHeadquarters(second, city, false);
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
		if (GC.getCivicInfo((CivicTypes)i).getCivicOptionType() == option && i != market)
			player.setCivics(option, (CivicTypes)i);
	CHECK_EQUAL(0, player.getEventTriggerWeight(trigger));
	player.setCivics(option, market);
	CHECK(player.getEventTriggerWeight(trigger) > 0);
	EventTriggeredData* data = player.initTriggeredData(trigger);
	CHECK(data != NULL);
	if (!data)
		return;
	CHECK(data->m_eCorporation != NO_CORPORATION);
	const EventTypes event = type<EventTypes>("EVENT_GREAT_DEPRESSION_1");
	CHECK(player.canDoEvent(event, *data));
	player.applyEvent(event, data->getID());
	checkTotals("after the great depression");
}

struct EventRating : CvPlayerAI
{
	static int rate(const CvPlayerAI& player, EventTypes event, const EventTriggeredData& data) { return (player.*&EventRating::AI_eventValue)(event, data); }
};

TEST(the_ai_prefers_to_help_its_friends)
{
	startGame("ERA_CLASSICAL", 3);
	playTurns(3);
	connectEverybody();
	CvPlayerAI& giver = GET_PLAYER((PlayerTypes)1);
	CvPlayerAI& receiver = GET_PLAYER((PlayerTypes)2);
	EventTriggeredData* data = aboutPlayers("EVENTTRIGGER_BROTHERS_IN_NEED", giver, receiver.getID());
	const CvEventTriggerInfo& trigger = GC.getEventTriggerInfo(data->m_eTrigger);
	const auto rate = [&](EventTypes event, int attitude)
	{
		giver.AI_setAttitudeExtra(receiver.getID(), attitude);
		GC.getGame().getSorenRand().reseed(1); // The rating is partly random.
		return EventRating::rate(giver, event, *data);
	};
	int gifts = 0;
	for (int i = 0; i < trigger.getNumEvents(); i++)
	{
		const EventTypes event = (EventTypes)trigger.getEvent(i);
		const BonusTypes bonus = (BonusTypes)GC.getEventInfo(event).getBonusGift();
		if (bonus == NO_BONUS)
		{
			CHECK_EQUAL(rate(event, -100), rate(event, 100));
			continue;
		}
		giver.getCapitalCity()->changeFreeBonus(bonus, 3);
		const int enemy = rate(event, -100), friendly = rate(event, 100);
		if (receiver.AI_bonusVal(bonus, 1) > 0)
		{
			CHECK(friendly > enemy);
			gifts++;
		}
	}
	CHECK_USUAL(gifts > 0);
}

// Player 0 has an event with player 1. Who has met only one of them doesn't hear about it.
TEST(news_are_only_for_those_who_know_both_sides)
{
	EventTypes event = type<EventTypes>("EVENT_HEROIC_GESTURE_2");
	EventTriggerTypes trigger = NO_EVENTTRIGGER;
	for (int i = 0; i < GC.getNumEventTriggerInfos(); i++)
		for (int j = 0; j < GC.getEventTriggerInfo((EventTriggerTypes)i).getNumEvents(); j++)
			if (GC.getEventTriggerInfo((EventTriggerTypes)i).getEvent(j) == event)
				trigger = (EventTriggerTypes)i;
	CHECK(trigger != NO_EVENTTRIGGER);
	for (int known = 0; known < 4; known++)
	{
		startGame("ERA_RENAISSANCE", 7, ISLANDS);
		CHECK(!GET_TEAM((TeamTypes)3).isHasMet((TeamTypes)0) && !GET_TEAM((TeamTypes)3).isHasMet((TeamTypes)1));
		GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
		for (int i = 0; i < 2; i++)
			if (known & 1 << i)
				GET_TEAM((TeamTypes)3).meet((TeamTypes)i, false);
		GC.getInitCore().setSlotStatus((PlayerTypes)3, SS_TAKEN);
		CvPlayer& player = GET_PLAYER((PlayerTypes)0);
		EventTriggeredData* data = player.addEventTriggered();
		data->m_eTrigger = trigger;
		data->m_ePlayer = (PlayerTypes)0;
		data->m_eOtherPlayer = (PlayerTypes)1;
		data->m_iTurn = GC.getGame().getGameTurn();
		data->m_iCityId = data->m_iOtherPlayerCityId = data->m_iUnitId = -1;
		data->m_iPlotX = data->m_iPlotY = INVALID_PLOT_COORD;
		data->m_eReligion = NO_RELIGION;
		data->m_eCorporation = NO_CORPORATION;
		data->m_eBuilding = NO_BUILDING;
		data->m_szGlobalText = L"Something happened.";
		std::vector<std::wstring>& news = TestEngine::userInterface().news;
		news.clear();
		player.setTriggerFired(*data, false, true);
		CHECK_EQUAL(known == 3, !news.empty());
		news.clear();
		data->m_szGlobalText.clear(); // only the news about the choice
		player.applyEvent(event, data->getID());
		CHECK_EQUAL(known == 3, !news.empty());
	}
}

struct Events : CvPlayer
{
	static void happen(CvPlayer& player) { void (CvPlayer::*turn)() = &Events::doEvents; (player.*turn)(); }
};

// Events can have consequences many turns later, although none of the mod does at the moment.
TEST(delayed_events_happen_on_time)
{
	startGame("ERA_RENAISSANCE", 8);
	playTurns(3);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	const CvCity* capital = player.getCapitalCity();
	for (const char* name : {"EVENT_CITY_RUINS_3", "EVENT_HORTICULTURE_3"})
	{
		const EventTypes event = type<EventTypes>(name);
		EventTriggeredData* data = player.addEventTriggered();
		data->m_eTrigger = (EventTriggerTypes)0;
		data->m_ePlayer = (PlayerTypes)0;
		data->m_eOtherPlayer = (PlayerTypes)1;
		data->m_iTurn = GC.getGame().getGameTurn() + 1;
		data->m_iCityId = capital->getID();
		data->m_iOtherPlayerCityId = data->m_iUnitId = -1;
		data->m_iPlotX = capital->getX();
		data->m_iPlotY = capital->getY();
		data->m_eReligion = NO_RELIGION;
		data->m_eCorporation = NO_CORPORATION;
		data->m_eBuilding = NO_BUILDING;
		const int id = data->getID();
		player.setEventCountdown(event, *data);
		Events::happen(player);
		CHECK(player.getEventCountdown(event) != NULL); // too early
		CHECK(player.getEventTriggered(id) != NULL);

		EventTriggeredData now = *player.getEventTriggered(id);
		now.m_iTurn--;
		player.setEventCountdown(event, now);
		Events::happen(player);
		CHECK(player.getEventCountdown(event) == NULL);
		CHECK(player.getEventTriggered(id) == NULL); // The game doesn't need its data any more.
	}
}

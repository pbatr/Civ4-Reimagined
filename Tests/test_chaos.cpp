#include "engine/WholeGame.h"
#include <functional>
#include <random>

// Four AIs play, and every turn random things happen to them that otherwise rarely come together: wars, lost cities, vassals, revolts, nuclear explosions...
// Afterwards all totals have to be correct, and a loaded game has to continue exactly like the original. Together with --sanitize, this finds crashes too.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static std::mt19937 dice;
static int random(int below) { return dice() % below; }
template <class T> static T random() { return (T)random(getNumInfos(T())); }

static int getNumInfos(TechTypes) { return GC.getNumTechInfos(); }
static int getNumInfos(CivicTypes) { return GC.getNumCivicInfos(); }
static int getNumInfos(ReligionTypes) { return GC.getNumReligionInfos(); }
static int getNumInfos(BuildingTypes) { return GC.getNumBuildingInfos(); }
static int getNumInfos(CorporationTypes) { return GC.getNumCorporationInfos(); }
static int getNumInfos(EventTriggerTypes) { return GC.getNumEventTriggerInfos(); }

static int randomPlayer()
{
	std::vector<int> players;
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
		if (player(i).isAlive() && player(i).getNumCities() > 0)
			players.push_back(i);
	return players[random(players.size())];
}

static CvCity* randomCity(int owner)
{
	int loop;
	CvCity* city = player(owner).firstCity(&loop);
	for (int i = random(player(owner).getNumCities()); i > 0; i--)
		city = player(owner).nextCity(&loop);
	return city;
}

static CvUnit* randomUnit(int owner)
{
	int loop;
	std::vector<CvUnit*> units(1, (CvUnit*)NULL);
	for (CvUnit* unit = player(owner).firstUnit(&loop); unit != NULL; unit = player(owner).nextUnit(&loop))
		if (!unit->isDelayedDeath())
			units.push_back(unit);
	return units[random(units.size())];
}

static void conquer(CvCity* city, int newOwner)
{
	const bool war = team(player(newOwner).getTeam()).isAtWar(city->getTeam());
	std::vector<IDInfo> units;
	for (CLLNode<IDInfo>* node = city->plot()->headUnitNode(); node != NULL; node = city->plot()->nextUnitNode(node))
		units.push_back(node->m_data);
	for (const IDInfo& id : units)
		if (CvUnit* unit = ::getUnit(id))
			if (team(unit->getTeam()).isAtWar(player(newOwner).getTeam()))
				unit->kill(false, (PlayerTypes)newOwner);
	player(newOwner).acquireCity(city, war, !war, true);
}

// Most of it is only possible sometimes. Then nothing happens.
static void doSomething()
{
	const int a = randomPlayer(), b = randomPlayer();
	const TeamTypes teamA = player(a).getTeam(), teamB = player(b).getTeam();
	CvCity* city = randomCity(a);
	const std::vector<std::function<void()> > deeds = {
		[=] { if (team(teamA).canDeclareWar(teamB)) team(teamA).declareWar(teamB, true, NO_WARPLAN); },
		[=] { if (team(teamA).isAtWar(teamB) && team(teamA).canChangeWarPeace(teamB)) team(teamA).makePeace(teamB); },
		[=] { if (a != b && !team(teamA).isAtWar(teamB) && !team(teamA).isOpenBorders(teamB)) team(teamA).signOpenBorders(teamB); },
		[=] { player(a).killAllDeals(); },
		[=] { if (a != b && player(a).getNumCities() > 1) conquer(city, b); },
		[=] { if (player(a).getNumCities() > 2) player(a).raze(city); },
		[=] { if (a != b && !team(teamA).isAVassal() && !team(teamB).isAVassal() && team(teamA).getVassalCount() == 0) team(teamB).assignVassal(teamA, team(teamA).isAtWar(teamB)); },
		[=] { if (team(teamA).isVassal(teamB)) team(teamB).freeVassal(teamA); },
		[=] { const TechTypes tech = random<TechTypes>(); if (player(a).canResearch(tech)) team(teamA).setHasTech(tech, true, (PlayerTypes)a, true, true); },
		[=] { player(a).changeGoldenAgeTurns(1 + random(5)); },
		[=] { const CivicTypes civic = random<CivicTypes>(); if (player(a).canDoCivics(civic)) player(a).setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic); },
		[=] { const ReligionTypes religion = random<ReligionTypes>(); if (GC.getGame().isReligionFounded(religion) && !city->isHolyCity(religion)) city->setHasReligion(religion, !city->isHasReligion(religion), false); },
		[=] { const ReligionTypes religion = random<ReligionTypes>(); if (player(a).canConvert(religion)) player(a).convert(religion); },
		[=] { const CorporationTypes corporation = random<CorporationTypes>(); if (!GC.getGame().isCorporationFounded(corporation)) player(a).foundCorporation(corporation); },
		[=] { const CorporationTypes corporation = random<CorporationTypes>(); if (GC.getGame().isCorporationFounded(corporation) && !city->isHeadquarters(corporation)) city->setHasCorporation(corporation, !city->isHasCorporation(corporation), false); },
		[=] { player(a).trigger(random<EventTriggerTypes>()); },
		[=] { city->plot()->nukeExplosion(1); },
		[=] { if (CvUnit* unit = randomUnit(a)) unit->kill(false); },
		[=] { CvUnit* unit = randomUnit(a); if (unit != NULL && unit->canGift()) unit->gift(); },
		[=] { city->setPopulation(std::max(1, city->getPopulation() + random(9) - 4)); },
		[=] { const BuildingTypes building = random<BuildingTypes>(); if (city->canConstruct(building)) city->setNumRealBuilding(building, 1); },
		[=] { const BuildingTypes building = random<BuildingTypes>(); if (!GC.getBuildingInfo(building).isCapital()) city->setNumRealBuilding(building, 0); },
		[=] { CvPlot* plot = GC.getMap().plotByIndex(random(GC.getMap().numPlots())); if (!plot->isCity()) { plot->setImprovementType(NO_IMPROVEMENT); plot->setRouteType(NO_ROUTE, true); } },
		[=] { city->setOccupationTimer(random(6)); },
		[=] { city->plot()->changeCulture((PlayerTypes)b, random(20000), true); },
		[=] { player(a).setGold(random(1000)); },
	};
	deeds[random(deeds.size())]();
}

static void playChaos(const char* era, int seed, MapKind map)
{
	dice.seed(seed);
	startGame(era, seed, map);
	for (int i = 0; i < GC.getNumVictoryInfos(); i++)
		GC.getInitCore().setVictory((VictoryTypes)i, false);
	for (int turn = 1; turn <= 30; turn++)
	{
		playTurns(1);
		for (int i = 0; i < 6; i++)
			doSomething();
		if (turn % 5 == 0)
			checkTotals("turn " + std::to_string(turn));
	}
	SavedGame before, original, loaded;
	saveGame(before);
	playTurns(3);
	saveGame(original);
	loadGame(before);
	playTurns(3);
	saveGame(loaded);
	checkEqual(original, loaded, "after loading");
}

TEST(chaos_in_the_middle_ages) { playChaos("ERA_MEDIEVAL", 1, ONE_CONTINENT); }
TEST(chaos_in_modern_times) { playChaos("ERA_MODERN", 2, ISLANDS); }

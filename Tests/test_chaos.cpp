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
static int getNumInfos(BonusTypes) { return GC.getNumBonusInfos(); }
static int getNumInfos(HurryTypes) { return GC.getNumHurryInfos(); }
static int getNumInfos(ImprovementTypes) { return GC.getNumImprovementInfos(); }
static int getNumInfos(ProjectTypes) { return GC.getNumProjectInfos(); }
static int getNumInfos(PromotionTypes) { return GC.getNumPromotionInfos(); }
static int getNumInfos(SpecialistTypes) { return GC.getNumSpecialistInfos(); }
static int getNumInfos(UnitTypes) { return GC.getNumUnitInfos(); }
static int getNumInfos(VoteTypes) { return GC.getNumVoteInfos(); }
static int getNumInfos(VoteSourceTypes) { return GC.getNumVoteSourceInfos(); }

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

// A great person appears in the city and does one of the things that are possible there.
static void useGreatPerson(CvCity* city)
{
	const UnitTypes type = (UnitTypes)GC.getSpecialistInfo(random<SpecialistTypes>()).getGreatPeopleUnitClass();
	if (type == NO_UNIT)
		return;
	const UnitTypes kind = (UnitTypes)GC.getUnitClassInfo((UnitClassTypes)type).getDefaultUnitIndex();
	CvUnit* unit = player(city->getOwner()).initUnit(kind, city->getX(), city->getY());
	const SpecialistTypes job = random<SpecialistTypes>();
	const BuildingTypes building = random<BuildingTypes>();
	switch (random(7))
	{
	case 0: if (unit->canDiscover(unit->plot())) unit->discover(); break;
	case 1: if (unit->canHurry(unit->plot())) unit->hurry(); break;
	case 2: if (unit->canTrade(unit->plot())) unit->trade(); break;
	case 3: if (unit->canGreatWork(unit->plot())) unit->greatWork(); break;
	case 4: if (unit->canGoldenAge(unit->plot())) unit->goldenAge(); break;
	case 5: if (unit->canJoin(unit->plot(), job)) unit->join(job); break;
	case 6: if (unit->canConstruct(unit->plot(), building)) unit->construct(building); break;
	}
}

static void vote(int a, int b, int city)
{
	const VoteTypes type = random<VoteTypes>();
	const CvVoteInfo& vote = GC.getVoteInfo(type);
	VoteTriggeredData data;
	data.iId = -1;
	data.eVoteSource = random<VoteSourceTypes>();
	data.kVoteOption.eVote = type;
	data.kVoteOption.ePlayer = (vote.isForcePeace() || vote.isForceWar() || vote.isForceNoTrade() || vote.isAssignCity()) ? (PlayerTypes)a : NO_PLAYER;
	data.kVoteOption.eOtherPlayer = vote.isAssignCity() ? (PlayerTypes)b : NO_PLAYER;
	data.kVoteOption.iCityId = vote.isAssignCity() ? city : -1;
	if (vote.isVoteSourceType(data.eVoteSource) && !vote.isVictory() && GC.getGame().canDoResolution(data.eVoteSource, data.kVoteOption))
		GC.getGame().setVoteOutcome(data, vote.isSecretaryGeneral() ? (PlayerVoteTypes)player(a).getTeam() : PLAYER_VOTE_YES);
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
		[=] { if (teamA != teamB && !team(teamA).isAtWar(teamB) && !team(teamA).isOpenBorders(teamB)) team(teamA).signOpenBorders(teamB); },
		[=] { player(a).killAllDeals(); },
		[=] { if (a != b && player(a).getNumCities() > 1) conquer(city, b); },
		[=] { if (player(a).getNumCities() > 2) player(a).raze(city); },
		[=] { if (teamA != teamB && !team(teamA).isAVassal() && !team(teamB).isAVassal() && team(teamA).getVassalCount() == 0) team(teamB).assignVassal(teamA, team(teamA).isAtWar(teamB)); },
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
		[=] { useGreatPerson(city); },
		[=] { vote(a, b, city->getID()); },
		[=] { CvUnit* unit = randomUnit(a); for (int i = 0; unit != NULL && i < GC.getNumUnitInfos(); i++) if (unit->canUpgrade((UnitTypes)i)) { unit->upgrade((UnitTypes)i); break; } },
		[=] { CvUnit* unit = randomUnit(a); const PromotionTypes promotion = random<PromotionTypes>(); if (unit != NULL && unit->canAcquirePromotion(promotion)) unit->setHasPromotion(promotion, true); },
		[=] { const HurryTypes hurry = random<HurryTypes>(); if (city->canHurry(hurry)) city->hurry(hurry); },
		[=] { if (city->canConscript()) city->conscript(); },
		[=] { const ProjectTypes project = random<ProjectTypes>(); if (player(a).canCreate(project)) team(teamA).changeProjectCount(project, 1); },
		[=] { if (player(a).getNumCities() > 1) conquer(city, BARBARIAN_PLAYER); },
		[=] { int loop; if (CvCity* lost = player(BARBARIAN_PLAYER).firstCity(&loop)) conquer(lost, a); },
		[=] { CvPlot* plot = GC.getMap().plotByIndex(random(GC.getMap().numPlots())); if (!plot->isWater() && !plot->isCity()) plot->setBonusType(random(2) ? NO_BONUS : random<BonusTypes>()); },
		[=] { CvPlot* plot = GC.getMap().plotByIndex(random(GC.getMap().numPlots())); const ImprovementTypes improvement = random<ImprovementTypes>(); if (plot->isOwned() && !plot->isCity() && plot->canHaveImprovement(improvement, plot->getOwner())) plot->setImprovementType(improvement); },
		[=] { CvPlot* plot = GC.getMap().plotByIndex(random(GC.getMap().numPlots())); if (plot->getNumUnits() == 0 && !plot->isCity()) plot->setPlotType(random(2) ? PLOT_LAND : PLOT_OCEAN); }, // only possible in the WorldBuilder
	};
	deeds[random(deeds.size())]();
}

static void playChaos(const char* era, int seed, MapKind map, int playersPerTeam = 1)
{
	dice.seed(seed);
	TestEngine::GameRules rules;
	rules.playersPerTeam = playersPerTeam;
	startGame(era, seed, map, rules);
	for (int i = 0; i < GC.getNumVictoryInfos(); i++)
		GC.getInitCore().setVictory((VictoryTypes)i, false);
	for (int turn = 1; turn <= 30; turn++)
	{
		preventBankruptcy();
		playTurns(1);
		for (int i = 0; i < 6; i++)
			doSomething();
		if (turn % 5 == 0)
			checkTotals("turn " + std::to_string(turn));
	}
	preventBankruptcy();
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
TEST(chaos_between_teams) { playChaos("ERA_RENAISSANCE", 3, ONE_CONTINENT, 2); }

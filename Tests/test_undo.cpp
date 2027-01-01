#include "engine/WholeGame.h"
#include "engine/HumanPlayer.h"
#include "CvMessageControl.h"
#include <functional>
#include "CvEventReporter.h"
#include <functional>

// Counts how often something was ever built, which is meant to stay.
struct BuildCounter : CvGame
{
	void forget()
	{
		std::fill_n(m_paiUnitCreatedCount, GC.getNumUnitInfos(), 0);
		std::fill_n(m_paiUnitClassCreatedCount, GC.getNumUnitClassInfos(), 0);
		std::fill_n(m_paiBuildingClassCreatedCount, GC.getNumBuildingClassInfos(), 0);
	}
};

static void saveWithoutCounters(SavedGame& saved)
{
	static_cast<BuildCounter&>(static_cast<CvGame&>(GC.getGame())).forget();
	CvEventReporter::getInstance().resetStatistics();
	saveGame(saved);
}

// Many things have an effect while they last, such as a civic or a building. When they end, exactly that effect must end.
// Otherwise a player could collect effects by starting and ending something again and again.
static void checkUndone(const std::string& what, const std::function<void()>& start, const std::function<void()>& end)
{
	// The first time can change things for good, for example which plots a city works on.
	start();
	end();
	SavedGame before, after;
	saveWithoutCounters(before);
	start();
	end();
	saveWithoutCounters(after);
	checkEqual(before, after, what);
}

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static void startModernGame()
{
	startGame("ERA_MODERN", 6 + (getenv("SEED") ? atoi(getenv("SEED")) : 0)); // another seed means other civilizations
	playTurns(3);
}

TEST(undo_civics)
{
	startModernGame();
	for (int i = 0; i < 4; i++)
		for (int civic = 0; civic < GC.getNumCivicInfos(); civic++)
		{
			const CivicOptionTypes option = (CivicOptionTypes)GC.getCivicInfo((CivicTypes)civic).getCivicOptionType();
			const CivicTypes old = player(i).getCivics(option);
			if (GC.getCivicInfo((CivicTypes)civic).getFreeWorkers() > 0 || GC.getCivicInfo(old).getFreeWorkers() > 0)
				continue; // see free_workers_leave_with_their_civic
			checkUndone(GC.getCivicInfo((CivicTypes)civic).getType(),
				[&] { player(i).setCivics(option, (CivicTypes)civic); }, [&] { player(i).setCivics(option, old); });
		}
}

TEST(free_workers_leave_with_their_civic)
{
	startModernGame();
	int civics = 0;
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
	{
		const CvCivicInfo& civic = GC.getCivicInfo((CivicTypes)i);
		if (civic.getFreeWorkers() == 0)
			continue;
		civics++;
		CvPlayer& p = player(0);
		const CivicOptionTypes option = (CivicOptionTypes)civic.getCivicOptionType();
		CivicTypes other = (CivicTypes)0;
		while (GC.getCivicInfo(other).getCivicOptionType() != option || other == i)
			other = (CivicTypes)(other + 1);
		p.setCivics(option, other);
		const int units = p.getNumUnits();
		for (int round = 0; round < 3; round++)
		{
			p.setCivics(option, (CivicTypes)i);
			CHECK_EQUAL(units + civic.getFreeWorkers(), p.getNumUnits());
			p.setCivics(option, other);
			CHECK_EQUAL(units, p.getNumUnits());
		}
	}
	CHECK(civics > 0);
}

TEST(undo_buildings)
{
	startModernGame();
	for (int building = 0; building < GC.getNumBuildingInfos(); building++)
	{
		const BuildingTypes type = (BuildingTypes)building;
		int owner = building % 4;
		if (GC.getBuildingInfo(type).isStateReligion() && GC.getBuildingInfo(type).getVoteSourceType() != NO_VOTESOURCE)
		{
			// Nobody can build the Apostolic Palace without a state religion.
			for (int i = 0; i < 4 && player(owner).getStateReligion() == NO_RELIGION; i++)
				owner = i;
			if (player(owner).getStateReligion() == NO_RELIGION)
				continue;
		}
		CvCity* city = player(owner).getCapitalCity();
		city->changeHurryAngerTimer(-city->getHurryAngerTimer()); // Some buildings shorten it, which rounds.
		const int old = city->getNumRealBuilding(type);
		const bool gift = GC.getBuildingInfo(type).isGoldenAge() || type == findType("BUILDING_TERRACOTTA_ARMY"); // golden age, units
		city->changeHurryAngerTimer(-city->getHurryAngerTimer()); // Some buildings shorten it, and that is rounded.
		if (city->getNumFreeBuilding(type) == 0 && !gift)
			checkUndone(GC.getBuildingInfo(type).getType(),
				[&] { city->setNumRealBuilding(type, 1 - old); }, [&] { city->setNumRealBuilding(type, old); });
	}
}

TEST(undo_bonuses_religions_corporations_and_specialists)
{
	startModernGame();
	CvCity* city = player(0).getCapitalCity();
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
		checkUndone(GC.getBonusInfo((BonusTypes)i).getType(),
			[&] { city->changeFreeBonus((BonusTypes)i, 1); }, [&] { city->changeFreeBonus((BonusTypes)i, -1); });
	player(0).resetInstabilityProgress(); // foreign religions leave some instability behind
	for (int i = 0; i < GC.getNumReligionInfos(); i++)
		if (!city->isHasReligion((ReligionTypes)i))
			checkUndone(GC.getReligionInfo((ReligionTypes)i).getType(),
				[&] { city->setHasReligion((ReligionTypes)i, true, false); }, [&] { city->setHasReligion((ReligionTypes)i, false, false); player(0).resetInstabilityProgress(); });
	for (int i = 0; i < GC.getNumCorporationInfos(); i++)
		if (!city->isHasCorporation((CorporationTypes)i))
			checkUndone(GC.getCorporationInfo((CorporationTypes)i).getType(),
				[&] { city->setHasCorporation((CorporationTypes)i, true, false); }, [&] { city->setHasCorporation((CorporationTypes)i, false, false); });
	for (int i = 0; i < GC.getNumSpecialistInfos(); i++)
		checkUndone(GC.getSpecialistInfo((SpecialistTypes)i).getType(),
			[&] { city->changeFreeSpecialistCount((SpecialistTypes)i, 1); }, [&] { city->changeFreeSpecialistCount((SpecialistTypes)i, -1); });
}

TEST(undo_promotions)
{
	startModernGame();
	int loop;
	CvUnit* unit = player(0).firstUnit(&loop);
	for (int i = 0; i < GC.getNumPromotionInfos(); i++)
		if (!unit->isHasPromotion((PromotionTypes)i))
			checkUndone(GC.getPromotionInfo((PromotionTypes)i).getType(),
				[&] { unit->setHasPromotion((PromotionTypes)i, true); }, [&] { unit->setHasPromotion((PromotionTypes)i, false); });
}

TEST(undo_golden_ages_and_state_religions)
{
	startModernGame();
	for (int i = 0; i < 4; i++)
	{
		CvPlayer& p = player(i);
		checkUndone("golden age", [&] { p.changeGoldenAgeTurns(5); }, [&] { p.changeGoldenAgeTurns(-5); });
		const ReligionTypes old = p.getLastStateReligion();
		for (int religion = 0; religion < GC.getNumReligionInfos(); religion++)
			checkUndone(GC.getReligionInfo((ReligionTypes)religion).getType(),
				[&] { p.setLastStateReligion((ReligionTypes)religion); }, [&] { p.setLastStateReligion(old); });
	}
}

TEST(undo_vassals)
{
	startGame("ERA_MODERN", 8);
	playTurns(3);
	CvTeam& team = GET_TEAM((TeamTypes)1);
	const auto start = [&] { team.setVassal((TeamTypes)0, true, false); };
	const auto end = [&] { team.setVassal((TeamTypes)0, false, false); };
	if (!getenv("WORLD") && !getenv("SEED"))
	{
		checkUndone("vassal", start, end);
		return;
	}
	// In some other games, this splits and rejoins trade networks, which gives them new numbers. Everything else has to be the same.
	start();
	end();
	SavedGame before, after;
	saveWithoutCounters(before);
	start();
	end();
	saveWithoutCounters(after);
	for (const std::string& difference : findDifferences(before, after))
		if (difference.find("CvPlotGroup") == std::string::npos && difference.find("map: CvPlot::write") != 0)
			failTest(__FILE__, __LINE__, "vassal, " + difference);
}

TEST(undo_resolutions)
{
	startModernGame();
	for (int i = 0; i < GC.getNumVoteInfos(); i++)
	{
		const CvVoteInfo& info = GC.getVoteInfo((VoteTypes)i);
		if (info.isOpenBorders() || info.isDefensivePact() || info.isForcePeace() || info.isForceNoTrade() || info.isForceWar() || info.isAssignCity())
			continue; // they happen once and don't last
		VoteTriggeredData data;
		data.iId = 0;
		data.eVoteSource = (VoteSourceTypes)0;
		data.kVoteOption.eVote = (VoteTypes)i;
		data.kVoteOption.ePlayer = data.kVoteOption.eOtherPlayer = NO_PLAYER;
		data.kVoteOption.iCityId = -1;
		checkUndone(info.getType(), [&] { GC.getGame().setVoteOutcome(data, PLAYER_VOTE_YES); }, [&] { GC.getGame().setVoteOutcome(data, PLAYER_VOTE_NO); });
	}
}

TEST(undo_changes_of_the_land)
{
	if (getenv("WORLD") || getenv("SEED"))
		return; // Where a fort or road connects trade networks, they get new numbers.
	startModernGame();
	CvPlot* plot = NULL;
	const CvCity* city = player(0).getCapitalCity();
	for (int i = 1; i < NUM_CITY_PLOTS && !plot; i++)
		if (CvPlot* p = city->getCityIndexPlot(i))
			if (!p->isWater() && !p->isPeak() && !p->isCity() && p->getOwner() == 0)
				plot = p;
	const ImprovementTypes oldImprovement = plot->getImprovementType();
	for (int i = 0; i < GC.getNumImprovementInfos(); i++)
		checkUndone(GC.getImprovementInfo((ImprovementTypes)i).getType(),
			[&] { plot->setImprovementType((ImprovementTypes)i); }, [&] { plot->setImprovementType(oldImprovement); });
	const RouteTypes oldRoute = plot->getRouteType();
	for (int i = 0; i < GC.getNumRouteInfos(); i++)
		checkUndone(GC.getRouteInfo((RouteTypes)i).getType(),
			[&] { plot->setRouteType((RouteTypes)i, true); }, [&] { plot->setRouteType(oldRoute, true); });
	const BonusTypes oldBonus = plot->getBonusType();
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
		checkUndone(GC.getBonusInfo((BonusTypes)i).getType(),
			[&] { plot->setBonusType((BonusTypes)i); }, [&] { plot->setBonusType(oldBonus); });
	const FeatureTypes oldFeature = plot->getFeatureType();
	for (int i = 0; i < GC.getNumFeatureInfos(); i++)
		checkUndone(GC.getFeatureInfo((FeatureTypes)i).getType(),
			[&] { plot->setFeatureType((FeatureTypes)i); }, [&] { plot->setFeatureType(oldFeature); });
}

// Everything that the number and kind of a player's units has an effect on
static std::vector<int> effectsOfUnits(CvPlayer& p)
{
	int freeUnits, freeMilitaryUnits, paidUnits, paidMilitaryUnits, militaryCost, extraCost;
	int unitCost;
	const int cost = p.calculateUnitCost(freeUnits, freeMilitaryUnits, paidUnits, paidMilitaryUnits, unitCost, militaryCost, extraCost);
	std::vector<int> effects = {p.getNumUnits(), p.getNumMilitaryUnits(), p.getNumNukeUnits(), p.getNumOutsideUnits(), p.getPower(), p.getAssets(), p.getTechScore(),
		cost, freeUnits, freeMilitaryUnits, paidUnits, paidMilitaryUnits, unitCost, militaryCost, extraCost, p.calculateUnitSupply(),
		GET_TEAM(p.getTeam()).getPower(true), p.getCapitalCity()->getMilitaryHappinessUnits(), p.getCapitalCity()->happyLevel()};
	for (int i = 0; i < GC.getNumUnitClassInfos(); i++)
		effects.push_back(p.getUnitClassCount((UnitClassTypes)i));
	for (int i = 0; i < NUM_UNITAI_TYPES; i++)
		effects.push_back(p.AI_totalUnitAIs((UnitAITypes)i));
	return effects;
}

TEST(a_lost_unit_has_no_effect_anymore)
{
	startModernGame();
	CvPlayer& p = player(0);
	const CvPlot* home = p.getCapitalCity()->plot();
	const CvPlot* abroad = NULL;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		const CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getOwner() == 1 && !plot->isWater() && !plot->isPeak() && !plot->isCity() && !plot->isUnit())
			abroad = plot;
	}
	GET_TEAM(p.getTeam()).declareWar(player(1).getTeam(), false, NO_WARPLAN);
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
		for (const CvPlot* plot : {home, abroad})
		{
			const std::vector<int> before = effectsOfUnits(p);
			CvUnit* unit = p.initUnit((UnitTypes)i, plot->getX(), plot->getY());
			CHECK(before != effectsOfUnits(p));
			unit->kill(false);
			int loop;
			for (CvUnit* extra = p.firstUnit(&loop); extra; extra = p.nextUnit(&loop))
				if (extra->plot() == plot && p.getNumUnits() > before[0] && extra->getGameTurnCreated() == GC.getGame().getGameTurn())
					extra->kill(false); // came with the unit, like the aircraft of a Supercarrier
			const std::vector<int> after = effectsOfUnits(p);
			for (size_t j = 0; j < before.size(); j++)
				if (before[j] != after[j])
					failTest(__FILE__, __LINE__, std::string(GC.getUnitInfo((UnitTypes)i).getType()) + " leaves effect " + std::to_string(j)
						+ ": " + std::to_string(after[j]) + " instead of " + std::to_string(before[j]));
		}
}

// Some buildings only work with a certain ideology. A tech can change the ideology as well as a civic.
TEST(buildings_work_when_the_ideology_fits)
{
	startModernGame(); // ideologies exist from the start
	CvPlayer& p = player(0);
	CvCity* city = p.getCapitalCity();
	int checked = 0;
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
	{
		const BuildingTypes building = (BuildingTypes)i;
		const IdeologyTypes ideology = (IdeologyTypes)GC.getBuildingInfo(building).getPrereqIdeology();
		if (ideology == NO_IDEOLOGY)
			continue;
		const TechTypes tech = (TechTypes)GC.getIdeologyInfo(ideology).getTechPrereq();
		CvTeam& team = GET_TEAM(p.getTeam());
		p.changeIdeologyInfluence(ideology, 100);
		team.setHasTech(tech, false, p.getID(), false, false);
		p.updateIdeology();
		city->setNumRealBuilding(building, 1);
		for (int round = 0; round < 3; round++)
		{
			CHECK(p.getIdeology() != ideology);
			CHECK_EQUAL(0, city->getNumActiveBuilding(building));
			checkTotals("without the ideology");
			team.setHasTech(tech, true, p.getID(), false, false);
			CHECK_EQUAL((int)ideology, (int)p.getIdeology());
			CHECK_EQUAL(1, city->getNumActiveBuilding(building));
			checkTotals("with the ideology");
			team.setHasTech(tech, false, p.getID(), false, false);
		}
		p.changeIdeologyInfluence(ideology, -100);
		p.updateIdeology();
		checked++;
	}
	CHECK(checked > 0);
}

// A civic that brings free workers also raises the limit for workers. Without the civic, no more than the usual number may stay,
// even if the free ones have died and the player has trained others instead.
TEST(workers_above_the_limit_leave_with_their_civic)
{
	startModernGame();
	CvPlayer& p = player(0);
	const UnitClassTypes workers = type<UnitClassTypes>("UNITCLASS_WORKER");
	const int limit = GC.getUnitClassInfo(workers).getMaxPlayerInstances();
	const UnitTypes worker = type<UnitTypes>("UNIT_WORKER");
	const CvCity* capital = p.getCapitalCity();
	int civics = 0;
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
	{
		const CvCivicInfo& civic = GC.getCivicInfo((CivicTypes)i);
		if (civic.getFreeWorkers() == 0)
			continue;
		civics++;
		const CivicOptionTypes option = (CivicOptionTypes)civic.getCivicOptionType();
		CivicTypes other = (CivicTypes)0;
		while (GC.getCivicInfo(other).getCivicOptionType() != option || other == i)
			other = (CivicTypes)(other + 1);
		p.setCivics(option, (CivicTypes)i);
		int loop;
		for (CvUnit* unit = p.firstUnit(&loop); unit; unit = p.nextUnit(&loop))
			if (unit->getUnitClassType() == workers)
				unit->kill(false);
		while (!p.isUnitClassMaxedOut(workers))
			p.initUnit(worker, capital->getX(), capital->getY());
		CHECK_EQUAL(limit + civic.getFreeWorkers(), p.getUnitClassCount(workers));
		const int others = p.getNumUnits() - p.getUnitClassCount(workers);
		p.setCivics(option, other);
		CHECK_EQUAL(limit, p.getUnitClassCount(workers));
		CHECK_EQUAL(others, p.getNumUnits() - p.getUnitClassCount(workers));
		checkTotals("without the civic");
	}
	CHECK(civics > 0);
}

// Whoever changes their mind in the same turn must not gain or lose anything.
TEST(undo_clicks)
{
	int orders = 0, technologies = 0;
	for (int seed = 2; seed <= 5; seed++)
	{
		const char* eras[] = {"ERA_CLASSICAL", "ERA_RENAISSANCE", "ERA_INDUSTRIAL", "ERA_MODERN"};
		startGame(eras[seed - 2], seed, seed % 2 ? ONE_CONTINENT : ISLANDS);
		playTurns(12);
		connectEverybody();
		preventBankruptcy();
		HumanPlayer human(seed);
		human.playTurns(3, 10);
		const CvPlayer& player = GET_PLAYER((PlayerTypes)0);
		CvMessageControl& control = CvMessageControl::getInstance();
		const auto check = [&](const char* what, const std::function<void()>& click, const std::function<void()>& undo)
		{
			SavedGame before, after;
			const auto save = [&](SavedGame& saved)
			{
				int loop;
				for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
				{
					city->AI_setAssignWorkDirty(false); // It doesn't matter if the city checks again who works where.
					city->AI_setChooseProductionDirty(false);
				}
				calculateCityRanks();
				saveGame(saved);
			};
			save(before);
			click();
			human.executeOrders();
			undo();
			human.executeOrders();
			save(after);
			checkEqual(before, after, what);
		};
		for (int i = 1; i < 4; i++)
			if (player.getEspionageSpendingWeightAgainstTeam((TeamTypes)i) < 90)
				check("espionage", [&]() { control.sendEspionageSpendingWeightChange((TeamTypes)i, 1); }, [&]() { control.sendEspionageSpendingWeightChange((TeamTypes)i, -1); });
		const TechTypes current = player.getCurrentResearch();
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			if (current != NO_TECH && i != current && player.getLengthResearchQueue() == 1 && player.canResearch((TechTypes)i))
			{
				check(GC.getTechInfo((TechTypes)i).getType(), [&]() { control.sendResearch((TechTypes)i, 0, false); }, [&]() { control.sendResearch(current, 0, false); });
				technologies++;
			}
		int loop;
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		{
			if (city->getOrderQueueLength() == 0)
				continue;
			const auto order = [&](OrderTypes kind, int thing, const char* name)
			{
				for (int place : {-1, 0}) // the last or the first in the queue
					check(name, [&]() { control.sendPushOrder(city->getID(), kind, thing, false, false, place); }, [&]() { control.sendPopOrder(city->getID(), place ? city->getOrderQueueLength() - 1 : 0); });
				orders++;
			};
			for (int i = 0; i < GC.getNumUnitInfos(); i++)
				if (city->canTrain((UnitTypes)i))
					order(ORDER_TRAIN, i, GC.getUnitInfo((UnitTypes)i).getType());
			for (int i = 0; i < GC.getNumBuildingInfos(); i++)
				if (city->canConstruct((BuildingTypes)i))
					order(ORDER_CONSTRUCT, i, GC.getBuildingInfo((BuildingTypes)i).getType());
			for (int i = 0; i < GC.getNumProjectInfos(); i++)
				if (city->canCreate((ProjectTypes)i))
					order(ORDER_CREATE, i, GC.getProjectInfo((ProjectTypes)i).getType());
			for (int i = 0; i < GC.getNumProcessInfos(); i++)
				if (city->canMaintain((ProcessTypes)i))
					order(ORDER_MAINTAIN, i, GC.getProcessInfo((ProcessTypes)i).getType());
		}
	}
	CHECK_USUAL(orders > 40);
	CHECK_USUAL(technologies > 5);
}

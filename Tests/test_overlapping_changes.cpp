#include "engine/WholeGame.h"
#include "CvEventReporter.h"
#include <algorithm>
#include <functional>

// Civics, buildings, technologies, religions and many other things have an effect while they last. test_undo.cpp checks each of them alone.
// Here, many of them overlap, and they begin and end in different orders. That mustn't matter, neither while they last nor in the end.
// Otherwise the game has forgotten to calculate something again, or an effect was calculated differently when it began and when it ended.

namespace {

struct Change
{
	std::string name;
	std::string group; // Only one change of each group at a time, for example one government
	std::function<void()> start, end;
};

// The first city is the capital, unless the test moves it.
CvCity* cityOf(int player, bool capital)
{
	int loop;
	CvCity* first = GET_PLAYER((PlayerTypes)player).firstCity(&loop);
	return capital ? first : GET_PLAYER((PlayerTypes)player).nextCity(&loop);
}

void addCityChanges(std::vector<Change>& list, int i, bool capital, int corporation)
{
	const auto here = [=] { return cityOf(i, capital); };
	if (!here()) return;
	const std::string at = (capital ? " in capital " : " in other city ") + std::to_string(i);
	for (int b = 0; b < GC.getNumBuildingInfos(); b++)
	{
		const BuildingTypes type = (BuildingTypes)b;
		const CvBuildingInfo& info = GC.getBuildingInfo(type);
		const int cls = info.getBuildingClassType();
		if (info.isGoldenAge() || info.getGoldenAgeModifier() != 0 || type == findType("BUILDING_TERRACOTTA_ARMY") || std::string(GC.getBuildingClassInfo((BuildingClassTypes)cls).getType()) == "BUILDINGCLASS_CLASSICAL_TEMPLE" || (info.getGlobalCorporationCommerce() != NO_CORPORATION && info.getGlobalCorporationCommerce() != corporation) || here()->getNumFreeBuilding(type) > 0 || info.isCapital() || info.getFreeTechs() > 0) continue; // these happen once
		if (type != GC.getCivilizationInfo(GET_PLAYER((PlayerTypes)i).getCivilizationType()).getCivilizationBuildings(cls)) continue; // Conquerors get their own building instead.
		if (info.isStateReligion() && info.getVoteSourceType() != NO_VOTESOURCE) continue; // see undo_buildings
		const int old = here()->getNumRealBuilding(type);
		list.push_back({info.getType() + at, std::string("class") + std::to_string(cls) + (isLimitedWonderClass((BuildingClassTypes)cls) ? "" : at),
			[=] { here()->setNumRealBuilding(type, 1 - old); }, [=] { here()->setNumRealBuilding(type, old); }});
	}
	for (int j = 0; j < GC.getNumBonusInfos(); j++)
		if (GC.getBonusInfo((BonusTypes)j).getTechObsolete() == NO_TECH)
			list.push_back({GC.getBonusInfo((BonusTypes)j).getType() + at, "bonus" + std::to_string(j) + at,
				[=] { here()->changeFreeBonus((BonusTypes)j, 1); }, [=] { here()->changeFreeBonus((BonusTypes)j, -1); }});
	for (int j = 0; j < GC.getNumReligionInfos(); j++)
		if (!here()->isHasReligion((ReligionTypes)j))
			list.push_back({GC.getReligionInfo((ReligionTypes)j).getType() + at, "religion" + std::to_string(j) + at,
				[=] { here()->setHasReligion((ReligionTypes)j, true, false); }, [=] { here()->setHasReligion((ReligionTypes)j, false, false); }});
	if (!here()->isHasCorporation((CorporationTypes)corporation)) // A second one would drive the first one out.
		list.push_back({GC.getCorporationInfo((CorporationTypes)corporation).getType() + at, "corporation" + at,
			[=] { here()->setHasCorporation((CorporationTypes)corporation, true, false); }, [=] { here()->setHasCorporation((CorporationTypes)corporation, false, false); }});
	for (int j = 0; j < GC.getNumSpecialistInfos(); j++)
		list.push_back({GC.getSpecialistInfo((SpecialistTypes)j).getType() + at, "specialist" + std::to_string(j) + at,
			[=] { here()->changeFreeSpecialistCount((SpecialistTypes)j, 1); }, [=] { here()->changeFreeSpecialistCount((SpecialistTypes)j, -1); }});
	list.push_back({"growth" + at, "growth" + at, [=] { here()->changePopulation(3); }, [=] { here()->changePopulation(-3); }});
	list.push_back({"occupation" + at, "occupation" + at, [=] { here()->changeOccupationTimer(3); }, [=] { here()->changeOccupationTimer(-3); }});
	list.push_back({"draft anger" + at, "draft anger" + at, [=] { here()->changeConscriptAngerTimer(9); }, [=] { here()->changeConscriptAngerTimer(-9); }});
	list.push_back({"happiness" + at, "happiness" + at, [=] { here()->changeHappinessTimer(9); }, [=] { here()->changeHappinessTimer(-9); }});
	list.push_back({"spies' poison" + at, "poison" + at, [=] { here()->changeEspionageHealthCounter(9); }, [=] { here()->changeEspionageHealthCounter(-9); }});
	for (int j = 0; j < GC.getNumBuildingClassInfos(); j++) // Events can improve buildings.
	{
		const BuildingClassTypes building = (BuildingClassTypes)j;
		if (isWorldWonderClass(building)) continue;
		const std::string better = std::string("better ") + GC.getBuildingClassInfo(building).getType() + at;
		const auto improve = [=](int change)
		{
			here()->changeBuildingYieldChange(building, YIELD_PRODUCTION, change);
			here()->changeBuildingCommerceChange(building, COMMERCE_GOLD, change);
		};
		list.push_back({better, "better building" + at,
			[=] { improve(1); }, [=] { improve(-1); }});
	}
	for (int j = 1; j < 4; j++)
	{
		CvPlot* plot = here()->getCityIndexPlot(j);
		if (!plot || plot->getFeatureType() == findType("FEATURE_OASIS") || plot->isWater() || plot->isPeak() || plot->isCity() || plot->getOwner() != i) continue;
		const int index = GC.getMap().plotNum(plot->getX(), plot->getY());
		const auto land = [=] { return GC.getMap().plotByIndex(index); };
		const std::string where = " at plot " + std::to_string(j) + at;
		const ImprovementTypes oldImprovement = plot->getImprovementType();
		for (int k = 0; k < GC.getNumImprovementInfos(); k++)
			if (!GC.getImprovementInfo((ImprovementTypes)k).isActsAsCity() && !GC.getImprovementInfo((ImprovementTypes)k).isGoody())
				list.push_back({GC.getImprovementInfo((ImprovementTypes)k).getType() + where, "improvement" + where,
					[=] { land()->setImprovementType((ImprovementTypes)k); }, [=] { land()->setImprovementType(oldImprovement); }});
		const FeatureTypes oldFeature = plot->getFeatureType();
		for (int k = 0; k < GC.getNumFeatureInfos(); k++)
			if (!GC.getFeatureInfo((FeatureTypes)k).isImpassable() && k != findType("FEATURE_OASIS")) // It would cut the trade network.
				list.push_back({GC.getFeatureInfo((FeatureTypes)k).getType() + where, "feature" + where,
					[=] { land()->setFeatureType((FeatureTypes)k); }, [=] { land()->setFeatureType(oldFeature); }});
		const BonusTypes oldBonus = plot->getBonusType();
		for (int k = 0; k < GC.getNumBonusInfos(); k++)
			list.push_back({GC.getBonusInfo((BonusTypes)k).getType() + where, "resource" + where,
				[=] { land()->setBonusType((BonusTypes)k); }, [=] { land()->setBonusType(oldBonus); }});
	}
}

void addPlayerChanges(std::vector<Change>& list, int i)
{
	CvPlayer* p = &GET_PLAYER((PlayerTypes)i);
	const std::string of = " of player " + std::to_string(i);
	for (int c = 0; c < GC.getNumCivicInfos(); c++) // The commerce of Absolutism follows the happiness of the capital a turn later.
	{
		const CivicOptionTypes option = (CivicOptionTypes)GC.getCivicInfo((CivicTypes)c).getCivicOptionType();
		const CivicTypes old = p->getCivics(option);
		if (old == c || c == findType("CIVIC_ABSOLUTISM") || GC.getCivicInfo((CivicTypes)c).getFreeWorkers() > 0 || GC.getCivicInfo(old).getFreeWorkers() > 0) continue;
		list.push_back({GC.getCivicInfo((CivicTypes)c).getType() + of, "civic" + std::to_string(option) + of,
			[=] { p->setCivics(option, (CivicTypes)c); }, [=] { p->setCivics(option, old); }});
	}
	const ReligionTypes oldReligion = p->getLastStateReligion();
	for (int j = 0; j < GC.getNumReligionInfos(); j++)
		if (j != oldReligion)
			list.push_back({std::string("state ") + GC.getReligionInfo((ReligionTypes)j).getType() + of, "state" + of,
				[=] { p->setLastStateReligion((ReligionTypes)j); }, [=] { p->setLastStateReligion(oldReligion); }});
	for (int j = 0; j < GC.getNumTechInfos(); j++)
	{
		const bool has = GET_TEAM(p->getTeam()).isHasTech((TechTypes)j);
		if (GC.getTechInfo((TechTypes)j).isRepeat()) continue;
		list.push_back({GC.getTechInfo((TechTypes)j).getType() + of, "tech" + std::to_string(j) + of,
			[=] { GET_TEAM(p->getTeam()).setHasTech((TechTypes)j, !has, (PlayerTypes)i, false, false); },
			[=] { GET_TEAM(p->getTeam()).setHasTech((TechTypes)j, has, (PlayerTypes)i, false, false); }});
	}
	for (int j = 0; j < GC.getNumIdeologyInfos(); j++)
		list.push_back({GC.getIdeologyInfo((IdeologyTypes)j).getType() + of, "ideology" + std::to_string(j) + of,
			[=] { p->changeIdeologyInfluence((IdeologyTypes)j, 50); p->updateIdeology(); }, [=] { p->changeIdeologyInfluence((IdeologyTypes)j, -50); p->updateIdeology(); }});
	for (int j = 0; j < GC.getNumBonusInfos(); j++)
	{
		if (GC.getBonusInfo((BonusTypes)j).getTechObsolete() != NO_TECH) continue;
		list.push_back({GC.getBonusInfo((BonusTypes)j).getType() + std::string(" imported") + of, "import" + std::to_string(j) + of,
			[=] { p->changeBonusImport((BonusTypes)j, 1); }, [=] { p->changeBonusImport((BonusTypes)j, -1); }});
	}
	list.push_back({"golden age" + of, "golden age" + of, [=] { p->changeGoldenAgeTurns(5); }, [=] { p->changeGoldenAgeTurns(-p->getGoldenAgeTurns()); }});
	if (cityOf(i, false))
	{
		const BuildingTypes palace = (BuildingTypes)GC.getCivilizationInfo(p->getCivilizationType()).getCivilizationBuildings(GC.getDefineINT("CAPITAL_BUILDINGCLASS"));
		list.push_back({"moved capital" + of, "capital" + of,
			[=] { cityOf(i, true)->setNumRealBuilding(palace, 0); cityOf(i, false)->setNumRealBuilding(palace, 1); },
			[=] { cityOf(i, false)->setNumRealBuilding(palace, 0); cityOf(i, true)->setNumRealBuilding(palace, 1); }});
	}
}

std::vector<Change> allChanges(int seed)
{
	std::vector<Change> list;
	addPlayerChanges(list, 0);
	addPlayerChanges(list, 1);
	const int corporation = seed % GC.getNumCorporationInfos();
	addCityChanges(list, 0, true, corporation);
	addCityChanges(list, 0, false, corporation);
	addCityChanges(list, 1, true, corporation);
	for (int i = 0; i < GC.getNumVoteInfos(); i++)
	{
		const CvVoteInfo& info = GC.getVoteInfo((VoteTypes)i);
		if (info.isOpenBorders() || info.isDefensivePact() || info.isForcePeace() || info.isForceNoTrade() || info.isForceWar() || info.isAssignCity()) continue;
		VoteTriggeredData data;
		data.iId = 0;
		data.eVoteSource = (VoteSourceTypes)0;
		data.kVoteOption.eVote = (VoteTypes)i;
		data.kVoteOption.ePlayer = data.kVoteOption.eOtherPlayer = NO_PLAYER;
		data.kVoteOption.iCityId = -1;
		list.push_back({info.getType(), "vote" + std::to_string(i),
			[=] { GC.getGame().setVoteOutcome(data, PLAYER_VOTE_YES); }, [=] { GC.getGame().setVoteOutcome(data, PLAYER_VOTE_NO); }});
	}
	return list;
}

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

void saveWithoutCounters(SavedGame& saved)
{
	for (int i = 0; i < 4; i++) // The rest is updated every turn.
	{
		GET_PLAYER((PlayerTypes)i).updateBonusRatio(true);
		GET_PLAYER((PlayerTypes)i).resetInstabilityProgress(); // New religions and angry citizens cause instability that stays.
	}
	GC.getGame().updateTradeRoutes();
	for (int round = 0; round < 2; round++)
		for (int i = 0; i < MAX_PLAYERS; i++)
			if (GET_PLAYER((PlayerTypes)i).isAlive())
			{
				GET_PLAYER((PlayerTypes)i).AI_updateAttitudeCache();
				GET_TEAM(GET_PLAYER((PlayerTypes)i).getTeam()).AI_updateWorstEnemy();
			}
	static_cast<BuildCounter&>(static_cast<CvGame&>(GC.getGame())).forget();
	CvEventReporter::getInstance().resetStatistics();
	calculateCityRanks();
	saveGame(saved);
}

// Does the order matter? While all changes last, and when they have ended, in the order given by "ends"
std::vector<std::string> whatDepends(SavedGame& game, const std::vector<Change>& changes, const std::vector<int>& starts, const std::vector<int>& ends)
{
	loadGame(game);
	SavedGame during[2], after[2];
	for (int round = -1; round < 2; round++) // The first time can change things for good, for example which plots a city works on.
	{
		for (int i : round == 0 ? ends : starts)
			changes[i].start();
		if (round >= 0)
			saveWithoutCounters(during[round]);
		for (int i : ends)
			changes[i].end();
		if (round >= 0)
			saveWithoutCounters(after[round]);
	}
	std::vector<std::string> differences;
	for (const std::string& difference : findDifferences(during[0], during[1]))
		differences.push_back("during the changes, " + difference);
	for (const std::string& difference : findDifferences(after[0], after[1]))
		differences.push_back("after the changes, " + difference);
	// The order of the plots in a trade network has no meaning.
	differences.erase(std::remove_if(differences.begin(), differences.end(), [](const std::string& difference)
		{ return difference.find("CvRandom::write") != std::string::npos || difference.find("CvPlotGroup::write") != std::string::npos; }), differences.end());
	return differences;
}

// Leaves out everything that isn't necessary for the difference: first large blocks, then single changes.
void simplify(SavedGame& game, const std::vector<Change>& changes, std::vector<int>& starts, std::vector<int>& ends)
{
	for (size_t size = starts.size() / 2; size > 0; size /= 2)
		for (size_t first = 0; first < starts.size() && starts.size() > 1;)
		{
			const std::vector<int> block(starts.begin() + first, starts.begin() + std::min(first + size, starts.size()));
			std::vector<int> fewerStarts, fewerEnds;
			for (int i : starts)
				if (std::find(block.begin(), block.end(), i) == block.end())
					fewerStarts.push_back(i);
			for (int i : ends)
				if (std::find(block.begin(), block.end(), i) == block.end())
					fewerEnds.push_back(i);
			if (fewerStarts.empty() || whatDepends(game, changes, fewerStarts, fewerEnds).empty())
				first += size;
			else
			{
				starts = fewerStarts;
				ends = fewerEnds;
			}
		}
}

void checkOverlappingChanges(const char* era, int seed)
{
	const int ROUNDS = getenv("ROUNDS") ? atoi(getenv("ROUNDS")) : 40, CHANGES = 250;
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0; // another seed means other civilizations
	startGame(era, seed);
	playTurns(3);
	int loop;
	for (int i = 0; i < 4; i++)
		for (CvCity* city = GET_PLAYER((PlayerTypes)i).firstCity(&loop); city; city = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
		{
			city->setCitizensAutomated(false); // What they do depends on what they did before.
			city->changeHurryAngerTimer(-city->getHurryAngerTimer()); // Its length is rounded when a building changes it.
			for (int j = 0; j < GC.getNumSpecialistInfos(); j++)
				city->setSpecialistCount((SpecialistTypes)j, 0); // Without their building, they would have to leave.
		}
	SavedGame game;
	saveGame(game);
	const std::vector<Change> changes = allChanges(seed);
	CHECK(changes.size() > 1000);
	std::vector<bool> ignored(changes.size());
	CvRandom numbers;
	numbers.init(seed);
	for (int round = 0; round < ROUNDS; round++)
	{
		std::vector<int> starts, ends;
		while (starts.size() < CHANGES)
		{
			const int change = numbers.get((unsigned short)changes.size(), "change");
			bool possible = !ignored[change];
			for (int other : starts)
				possible &= changes[other].group != changes[change].group;
			if (!possible)
				continue;
			starts.push_back(change);
			ends.insert(ends.begin() + numbers.get((unsigned short)(ends.size() + 1), "end"), change);
		}
		if (whatDepends(game, changes, starts, ends).empty())
			continue;
		simplify(game, changes, starts, ends);
		const std::string& first = changes[starts[0]].name;
		if (starts.size() == 1 && (first.compare(0, 5, "TECH_") == 0 || first.compare(0, 10, "occupation") == 0))
		{
			// Unique powers of a technology stay, because nobody can lose one. Trade networks that were split get new numbers.
			ignored[starts[0]] = true;
			round--;
			continue;
		}
		std::string text = "The order matters for";
		for (int i : starts)
			text += " [" + changes[i].name + "]";
		text += " or this order:";
		for (int i : ends)
			text += " [" + changes[i].name + "]";
		for (const std::string& difference : whatDepends(game, changes, starts, ends))
			text += "\n      " + difference;
		failTest(__FILE__, __LINE__, text);
	}
}

} // namespace

TEST(overlapping_changes_in_an_ancient_game) { checkOverlappingChanges("ERA_ANCIENT", 1); }
TEST(overlapping_changes_in_a_medieval_game) { checkOverlappingChanges("ERA_MEDIEVAL", 2); }
TEST(overlapping_changes_in_a_modern_game) { checkOverlappingChanges("ERA_MODERN", 3); }

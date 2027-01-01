#include "engine/WholeGame.h"

// Cities and players remember most of their numbers and only update them when something changes.
// If the game forgets such an update, calculating everything again in the middle of a game changes a number.

namespace
{

struct Update
{
	std::string name;
	void (*run)();
};

template <void (CvCity::*update)()> void inAllCities()
{
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		int loop;
		const CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
			(city->*update)();
	}
}

template <void (CvPlayer::*update)()> void forAllPlayers()
{
	for (int i = 0; i < MAX_PLAYERS; i++)
		if (GET_PLAYER((PlayerTypes)i).isAlive())
			(GET_PLAYER((PlayerTypes)i).*update)();
}

void updateBonusRatios()
{
	for (int i = 0; i < MAX_PLAYERS; i++)
		if (GET_PLAYER((PlayerTypes)i).isAlive())
			GET_PLAYER((PlayerTypes)i).updateBonusRatio(true);
}

void updateThresholds()
{
	for (int i = 0; i < MAX_PLAYERS; i++)
		for (int j = 0; j < NUM_YIELD_TYPES && GET_PLAYER((PlayerTypes)i).isAlive(); j++)
			GET_PLAYER((PlayerTypes)i).updateExtraYieldThreshold((YieldTypes)j);
}

// Without what the game updates only once a turn on purpose, such as trade routes, inflation and the anger about wars.
const Update updates[] = {
	{"yields of the cities", inAllCities<&CvCity::updateYield>},
	{"distance to the capital", inAllCities<&CvCity::updateDistanceToCapital>},
	{"colonies", inAllCities<&CvCity::updateColonialStatus>},
	{"maintenance", inAllCities<&CvCity::updateMaintenance>},
	{"health from fresh water", inAllCities<&CvCity::updateFreshWaterHealth>},
	{"health from features", inAllCities<&CvCity::updateFeatureHealth>},
	{"health from power", inAllCities<&CvCity::updatePowerHealth>},
	{"happiness from buildings", inAllCities<&CvCity::updateExtraBuildingHappiness>},
	{"health from buildings", inAllCities<&CvCity::updateExtraBuildingHealth>},
	{"happiness from features", inAllCities<&CvCity::updateFeatureHappiness>},
	{"commerce from features", inAllCities<&CvCity::updateFeatureCommerce>},
	{"happiness from religions", inAllCities<&CvCity::updateReligionHappiness>},
	{"yields of specialists", inAllCities<&CvCity::updateExtraSpecialistYield>},
	{"commerce", inAllCities<&CvCity::updateCommerce>},
	{"commerce from happiness", inAllCities<&CvCity::updateHappinessCommerce>},
	{"commerce from buildings", inAllCities<&CvCity::updateBuildingCommerce>},
	{"commerce from religions", inAllCities<&CvCity::updateReligionCommerce>},
	{"corporations", inAllCities<&CvCity::updateCorporation>},
	{"free buildings", inAllCities<&CvCity::updateFreeBuildings>},
	{"temples of the state religion", inAllCities<&CvCity::updateStateReligionTempleCache>},
	{"longest anarchy", forAllPlayers<&CvPlayer::updateMaxAnarchyTurns>},
	{"production turned into commerce", forAllPlayers<&CvPlayer::updateProductionToCommerceModifier>},
	{"colonial cities", forAllPlayers<&CvPlayer::updateColonialCities>},
	{"value of resources", updateBonusRatios},
	{"thresholds of extra yields", updateThresholds},
};

void checkRecalculation(const char* era, int seed, int turns, MapKind mapKind)
{
	startGame(era, seed, mapKind);
	for (int turn = 5; turn <= turns; turn += 5)
	{
		playTurns(5);
		for (int i = 0; i < GC.getMap().numPlots(); i++) // Without a city that can work them, plots only show their yield. It's updated later.
			if (!GC.getMap().plotByIndex(i)->getWorkingCity())
				GC.getMap().plotByIndex(i)->updateYield();
		for (const Update& update : updates)
		{
			SavedGame before, after;
			calculateCityRanks();
			saveGame(before);
			update.run();
			calculateCityRanks();
			saveGame(after);
			checkEqual(before, after, std::string(era) + ", turn " + std::to_string(turn) + ", after updating " + update.name);
		}
	}
}

} // namespace

TEST(nothing_changes_when_it_is_calculated_again_in_the_ancient_era) { checkRecalculation("ERA_ANCIENT", 1, 50, ONE_CONTINENT); }
TEST(nothing_changes_when_it_is_calculated_again_in_the_renaissance) { checkRecalculation("ERA_RENAISSANCE", 3, 30, ISLANDS); }
TEST(nothing_changes_when_it_is_calculated_again_in_the_modern_era) { checkRecalculation("ERA_MODERN", 6, 30, ONE_CONTINENT); }

#include "engine/HumanPlayer.h"

// Who founds a religion, and which one

struct HolyCities : CvGame
{
	static void giveOut(CvGame& game) { (game.*&HolyCities::doHolyCity)(); }
};

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static int foundedReligions()
{
	int founded = 0;
	for (int i = 0; i < GC.getNumReligionInfos(); i++)
	{
		const bool isFounded = GC.getGame().isReligionFounded((ReligionTypes)i);
		founded += isFounded;
		CHECK_EQUAL(isFounded, GC.getGame().getHolyCity((ReligionTypes)i) != NULL);
	}
	return founded;
}

static void discover(int i, TechTypes tech)
{
	GET_TEAM(player(i).getTeam()).setHasTech(tech, true, (PlayerTypes)i, true, true);
}

// With "Choose Religions", the first to discover a technology decides which religion they found.
static void chooseReligions(int seed)
{
	TestEngine::GameRules rules;
	rules.options.push_back(GAMEOPTION_PICK_RELIGION);
	startGame("ERA_ANCIENT", seed, ONE_CONTINENT, rules);
	playTurns(3);
	connectEverybody();
	HumanPlayer human(seed);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	int popups = 0;
	for (int slot = 0; slot < GC.getNumReligionInfos(); slot++)
	{
		if (GC.getGame().isReligionSlotTaken((ReligionTypes)slot))
			continue;
		const int finder = slot % 4, before = foundedReligions();
		const ReligionTypes favorite = (ReligionTypes)GC.getLeaderHeadInfo(player(finder).getLeaderType()).getFavoriteReligion();
		const bool favoriteIsFree = favorite != NO_RELIGION && !GC.getGame().isReligionFounded(favorite);
		user.popups.clear();
		discover(finder, (TechTypes)GC.getReligionInfo((ReligionTypes)slot).getTechPrereq());
		CHECK(GC.getGame().isReligionSlotTaken((ReligionTypes)slot));
		if (finder == 0)
		{
			CHECK_EQUAL(before, foundedReligions()); // not decided yet
			while (!user.popups.empty())
			{
				popups += user.popups.front()->getButtonPopupType() == BUTTONPOPUP_FOUND_RELIGION;
				human.answerPopup();
				human.executeOrders();
			}
		}
		CHECK_EQUAL(before + 1, foundedReligions());
		if (finder != 0 && favoriteIsFree)
			CHECK(player(finder).hasHolyCity(favorite));
	}
	CHECK(popups > 0);
	CHECK_EQUAL(GC.getNumReligionInfos(), foundedReligions());
	checkTotals("after all religions were founded");
	human.playTurns(3, 0);
	checkTotals("later");
}

TEST(everybody_chooses_religions) { chooseReligions(3); }
TEST(everybody_chooses_religions_in_another_game) { chooseReligions(4); }

// For example with a technology from a goody hut before the first city
TEST(players_without_cities_do_not_waste_a_religion)
{
	for (const bool choose : {false, true})
	{
		TestEngine::GameRules rules;
		if (choose)
			rules.options.push_back(GAMEOPTION_PICK_RELIGION);
		TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ROME"}, "ERA_CLASSICAL", 20, 1, rules);
		player(0).found(4, 10);
		CHECK_EQUAL(0, player(1).getNumCities());
		player(1).initUnit(type<UnitTypes>("UNIT_SETTLER"), 14, 10);
		CHECK(player(1).isAlive());
		int slot = 0;
		while (slot < GC.getNumReligionInfos() && GC.getGame().isReligionSlotTaken((ReligionTypes)slot))
			slot++;
		CHECK(slot < GC.getNumReligionInfos());
		const int before = foundedReligions();
		discover(1, (TechTypes)GC.getReligionInfo((ReligionTypes)slot).getTechPrereq());
		CHECK_EQUAL(before, foundedReligions());
		CHECK(!GC.getGame().isReligionSlotTaken((ReligionTypes)slot));
		player(1).found(14, 10);
		CHECK_EQUAL(1, player(1).getNumCities());
		while (GC.getGame().getElapsedGameTurns() < 5) // Nobody gets one in the first turns.
			GC.getGame().incrementElapsedGameTurns();
		HolyCities::giveOut(GC.getGame());
		CHECK(GC.getGame().isReligionSlotTaken((ReligionTypes)slot));
		CHECK_EQUAL(before + 1, foundedReligions());
	}
}

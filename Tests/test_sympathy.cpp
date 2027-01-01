#include "Testing.h"

// The mod's own rules for how much the leaders like each other. test_attitudes.cpp checks that the reasons add up to the attitude.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }
static CvPlot* plotAt(int x, int y) { return GC.getMap().plot(x, y); }
static const CvLeaderHeadInfo& leader(int i) { return GC.getLeaderHeadInfo(player(i).getPersonalityType()); }
static CivicOptionTypes column(CivicTypes civic) { return (CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(); }

static void start(const char* era)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE", "CIVILIZATION_EGYPT"}, era);
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
}

static void follow(int i, IdeologyTypes ideology)
{
	for (int j = 0; j < NUM_IDEOLOGY_TYPES; j++)
		player(i).changeIdeologyInfluence((IdeologyTypes)j, (j == ideology ? 1000 : 0) - player(i).getIdeologyInfluence((IdeologyTypes)j));
	player(i).updateIdeology();
	CHECK_EQUAL((int)ideology, (int)player(i).getIdeology());
}

TEST(ideologies_divide_and_connect_leaders)
{
	start("ERA_FUTURE");
	for (int i = 0; i < NUM_IDEOLOGY_TYPES; i++)
		for (int j = 0; j < 2; j++)
			if (GC.getIdeologyInfo((IdeologyTypes)i).getTechPrereq() != NO_TECH)
				team(j).setHasTech((TechTypes)GC.getIdeologyInfo((IdeologyTypes)i).getTechPrereq(), true, (PlayerTypes)j, false, false);
	for (int ours = 0; ours < NUM_IDEOLOGY_TYPES; ours++)
		for (int theirs = 0; theirs < NUM_IDEOLOGY_TYPES; theirs++)
		{
			GC.getGame().enableIdeologies(true);
			follow(0, (IdeologyTypes)ours);
			follow(1, (IdeologyTypes)theirs);
			CHECK_EQUAL(ours == theirs && ours != IDEOLOGY_CONSERVATISM ? 2 : 0, player(0).AI_getSameIdeologyAttitude((PlayerTypes)1));
			CHECK_EQUAL(ours == theirs ? 0 : -4, player(0).AI_getDifferentIdeologyAttitude((PlayerTypes)1));
			GC.getGame().enableIdeologies(false);
			CHECK_EQUAL(0, player(0).AI_getSameIdeologyAttitude((PlayerTypes)1));
			CHECK_EQUAL(0, player(0).AI_getDifferentIdeologyAttitude((PlayerTypes)1));
		}
}

TEST(leaders_with_almost_the_same_civics_like_each_other)
{
	start("ERA_ANCIENT");
	const CvCivilizationInfo &china = GC.getCivilizationInfo(player(0).getCivilizationType()), &france = GC.getCivilizationInfo(player(1).getCivilizationType());
	int shared = 0;
	for (int option = 0; option < GC.getNumCivicOptionInfos(); option++)
	{
		// The civics from the start of the game don't count
		player(0).setCivics((CivicOptionTypes)option, (CivicTypes)china.getCivilizationInitialCivics(option));
		player(1).setCivics((CivicOptionTypes)option, (CivicTypes)china.getCivilizationInitialCivics(option));
	}
	CHECK_EQUAL(0, player(0).AI_getCivicsAttitude((PlayerTypes)1));
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
	{
		const CivicOptionTypes option = column((CivicTypes)i);
		if (i == china.getCivilizationInitialCivics(option) || i == france.getCivilizationInitialCivics(option) || player(0).getCivics(option) != china.getCivilizationInitialCivics(option))
			continue;
		player(0).setCivics(option, (CivicTypes)i);
		CHECK_EQUAL(shared / 4, player(0).AI_getCivicsAttitude((PlayerTypes)1));
		player(1).setCivics(option, (CivicTypes)i);
		shared++;
		CHECK_EQUAL(shared / 4, player(0).AI_getCivicsAttitude((PlayerTypes)1));
	}
	CHECK_EQUAL(GC.getNumCivicOptionInfos(), shared);
}

TEST(leaders_dislike_those_who_own_the_land_around_their_cities)
{
	start("ERA_ANCIENT");
	player(0).found(4, 8);
	player(1).found(16, 8);
	const auto attitude = [] {
		player(0).AI_updateCloseBorderAttitudeCache();
		return player(0).AI_getCloseBordersAttitude((PlayerTypes)1);
	};
	for (int i = 0; i < GC.getNumLeaderHeadInfos(); i++) // the one who cares most
		if (GC.getLeaderHeadInfo((LeaderHeadTypes)i).getCloseBordersAttitudeChange() < leader(0).getCloseBordersAttitudeChange())
			player(0).setPersonalityType((LeaderHeadTypes)i);
	const int worst = leader(0).getCloseBordersAttitudeChange();
	CHECK(worst <= -4);
	CHECK_EQUAL(0, attitude());
	int stolen = 0;
	for (int i = 1; i < NUM_CITY_PLOTS; i++)
	{
		CvPlot* plot = plotCity(4, 8, i);
		if (!plot)
			continue;
		plot->setOwner((PlayerTypes)1, false, false);
		stolen++;
		if (stolen < 8) // More of them count as a common border on top.
			CHECK_EQUAL(worst * 4 * stolen / 100, attitude());
	}
	CHECK_EQUAL(worst, attitude()); // 60% for 15 or more plots, 40% for the border
	team(1).setVassal((TeamTypes)0, true, false);
	CHECK_EQUAL(0, attitude());
}

TEST(only_neighbours_are_thankful_for_a_long_peace)
{
	start("ERA_ANCIENT");
	player(0).found(4, 4);
	player(1).found(9, 4);
	const int divisor = leader(0).getAtPeaceAttitudeDivisor(), limit = leader(0).getAtPeaceAttitudeChangeLimit();
	CHECK(divisor > 0 && limit > 0);
	CHECK(player(0).AI_playerCloseness((PlayerTypes)1, DEFAULT_PLAYER_CLOSENESS) > 0);
	CHECK_EQUAL(0, player(0).AI_getPeaceAttitude((PlayerTypes)1));
	team(0).AI_changeAtPeaceCounter((TeamTypes)1, divisor);
	CHECK_EQUAL(1, player(0).AI_getPeaceAttitude((PlayerTypes)1));
	team(0).AI_changeAtPeaceCounter((TeamTypes)1, 100 * divisor);
	CHECK_EQUAL(limit, player(0).AI_getPeaceAttitude((PlayerTypes)1));
	team(0).AI_changeAtPeaceCounter((TeamTypes)2, 100 * divisor); // has no cities, so nobody feels its peace
	CHECK_EQUAL(0, player(0).AI_getPeaceAttitude((PlayerTypes)2));
}

TEST(leaders_with_idle_trade_routes_want_open_borders)
{
	start("ERA_MEDIEVAL");
	player(0).found(4, 4);
	player(1).found(9, 4);
	for (int x = 4; x <= 9; x++)
	{
		plotAt(x, 4)->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
		for (int i = 0; i < 3; i++)
			plotAt(x, 4)->setRevealed((TeamTypes)i, true, false, NO_TEAM, true);
	}
	const auto attitude = [] { return player(0).AI_getNeedOpenBordersAttitude((PlayerTypes)1); };
	CvCity* city = player(0).getCapitalCity();
	CHECK(city->getTradeRoutes() > 0);
	CHECK_EQUAL(0, player(0).AI_countPotentialForeignTradeCities(true, true));
	CHECK_EQUAL(0, attitude()); // Nobody knows how to write a treaty yet
	team(1).changeOpenBordersTradingCount(1);
	CHECK_EQUAL(city->getTradeRoutes() > 1 ? 2 : 1, attitude());
	city->changeExtraTradeRoutes(3);
	CHECK_EQUAL(2, attitude());
	CHECK_EQUAL(0, player(0).AI_getNeedOpenBordersAttitude((PlayerTypes)2)); // no cities to trade with

	team(0).setOpenBorders((TeamTypes)1, true);
	team(1).setOpenBorders((TeamTypes)0, true);
	CHECK_EQUAL(0, attitude());
	team(0).setOpenBorders((TeamTypes)1, false);
	team(1).setOpenBorders((TeamTypes)0, false);
	CHECK_EQUAL(2, attitude());
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	CHECK_EQUAL(0, attitude());
}

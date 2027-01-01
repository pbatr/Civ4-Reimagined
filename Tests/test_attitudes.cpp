#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

// The game lists the reasons for the attitude of a leader. They have to add up to the attitude.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static CvRandom dice;
static int upTo(int end) { return dice.get((unsigned short)end); }

static void addTexts()
{
	for (const char* reason : {"BASE_BAD", "BASE_GOOD", "BONUS_TRADE", "CAPITAL_CULTURE", "CATCHING_UP_TOGETHER", "CIVICS_BAD", "CIVICS_GOOD", "DEFENSIVE_PACT", "DIFFERENT_IDEOLOGY",
		"DIFFERENT_RELIGION", "DISLIKE_BIGGER", "DISLIKE_SMALLER", "EXTRA_BAD", "EXTRA_GOOD", "FAVORITE_CIVIC", "FREEDOM", "LAND_TARGET", "LIKE_BIGGER", "LIKE_SMALLER", "MEMORY",
		"NEED_OPEN_BORDERS", "OPEN_BORDERS", "PEACE", "RIVAL_DEFENSIVE_PACT", "RIVAL_TRADE", "RIVAL_VASSAL", "SAME_IDEOLOGY", "SAME_RELIGION", "SHARE_WAR", "TRADE", "WAR", "WAR_SUCCESS"})
	{
		std::wstring text = L"[%d1 ";
		for (const char* c = reason; *c; c++)
			text += *c;
		gDLL->addText((std::string("TXT_KEY_MISC_ATTITUDE_") + reason).c_str(), (text + L"]").c_str(), L"", L"");
	}
}

static int sumOfReasons(int from, int to, std::string& list)
{
	CvWStringBuffer buffer;
	GAMETEXT.getAttitudeString(buffer, (PlayerTypes)from, (PlayerTypes)to);
	const std::wstring text = buffer.getCString();
	int sum = 0;
	list.clear();
	for (size_t i = text.find(L'['); i != std::wstring::npos; i = text.find(L'[', i + 1))
	{
		const std::wstring reason = text.substr(i + 1, text.find(L']', i) - i - 1);
		list += std::string(reason.begin(), reason.end()) + ", ";
		sum += std::stoi(reason);
	}
	return sum;
}

static void changeSomething()
{
	CvPlayerAI& a = player(upTo(4));
	const int other = upTo(4);
	if (!a.isAlive() || other == a.getID() || !player(other).isAlive())
		return;
	CvTeamAI& team = GET_TEAM(a.getTeam());
	const TeamTypes otherTeam = player(other).getTeam();
	switch (upTo(9))
	{
	case 0: a.AI_changeAttitudeExtra((PlayerTypes)other, upTo(7) - 3); break;
	case 1: a.AI_changeMemoryCount((PlayerTypes)other, (MemoryTypes)upTo(NUM_MEMORY_TYPES), 1 + upTo(3)); break;
	case 2: team.AI_changeWarSuccess(otherTeam, upTo(50)); break;
	case 3: if (!team.isAtWar(otherTeam) && !team.isVassal(otherTeam) && !GET_TEAM(otherTeam).isVassal(a.getTeam())) team.declareWar(otherTeam, false, WARPLAN_TOTAL); break;
	case 4: if (team.isAtWar(otherTeam)) team.makePeace(otherTeam); break;
	case 5: if (!team.isAtWar(otherTeam)) team.setOpenBorders(otherTeam, true), GET_TEAM(otherTeam).setOpenBorders(a.getTeam(), true); break;
	case 6: team.AI_changeAtPeaceCounter(otherTeam, upTo(80)); break;
	default:
		const CivicTypes civic = (CivicTypes)upTo(GC.getNumCivicInfos());
		a.setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
	}
}

static void checkAttitudes(const char* era, int turns, int seed)
{
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0;
	addTexts();
	startGame(era, seed);
	playTurns(turns);
	dice.init(seed);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			if (player(i).isAlive() && player(j).isAlive())
				GET_TEAM(player(i).getTeam()).meet(player(j).getTeam(), false);
	int reasons = 0;
	for (int round = 0; round < 150; round++)
	{
		changeSomething();
		for (int i = 0; i < 4; i++)
			for (int j = 0; j < 4; j++)
			{
				const CvPlayerAI& target = player(j);
				if (i == j || !player(i).isAlive() || !target.isAlive() || player(i).isHuman())
					continue;
				player(i).AI_updateAttitudeCache((PlayerTypes)j);
				// The game doesn't show these on purpose.
				const CvLeaderHeadInfo &leader = GC.getLeaderHeadInfo(player(i).getPersonalityType()), &targetLeader = GC.getLeaderHeadInfo(target.getPersonalityType());
				int hidden = GC.getHandicapInfo(target.getHandicapType()).getAttitudeChange();
				if (!target.isHuman())
					hidden += 3 - abs(player(i).AI_getPeaceWeight() - target.AI_getPeaceWeight()) + std::min(leader.getWarmongerRespect(), targetLeader.getWarmongerRespect());
				std::string list;
				const int sum = sumOfReasons(i, j, list), attitude = player(i).AI_getAttitudeVal((PlayerTypes)j, false);
				reasons += !list.empty();
				if (range(sum + hidden, -100, 100) != attitude)
					failTest(__FILE__, __LINE__, "The attitude is " + std::to_string(attitude) + ", hidden " + std::to_string(hidden) + ", the reasons are " + std::to_string(sum) + ": " + list);
			}
	}
	CHECK(reasons > 500);
}

TEST(attitudes_in_a_classical_game) { checkAttitudes("ERA_CLASSICAL", 30, 2); }
TEST(attitudes_in_a_renaissance_game) { checkAttitudes("ERA_RENAISSANCE", 15, 4); }
TEST(attitudes_in_a_modern_game) { checkAttitudes("ERA_MODERN", 8, 6); }

TEST(the_peace_after_an_advanced_start_is_counted_down)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	GC.getGame().setOption(GAMEOPTION_ADVANCED_START, true);
	GC.getGame().setOption(GAMEOPTION_ALWAYS_WAR, false);
	gDLL->addText("TXT_KEY_MISC_ADVANCED_START_PEACE_REMAINING", L"%d1", L"", L"");
	const int length = GC.getGame().getPeaceDealLength(), start = GC.getGame().getElapsedGameTurns();
	CHECK(length > 5);
	for (const int turn : {0, 1, 5})
	{
		while (GC.getGame().getElapsedGameTurns() < start + turn)
			GC.getGame().incrementElapsedGameTurns();
		CvWString text;
		GAMETEXT.getTurnTimerText(text);
		CHECK_EQUAL(length - start - turn, std::stoi(text.GetCString()));
	}
}

// A favourite civic that most civilizations use is nothing special anymore, so it brings only half as much sympathy.
TEST(a_popular_favorite_civic_brings_less_sympathy)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE", "CIVILIZATION_EGYPT", "CIVILIZATION_INCA"});
	const CvLeaderHeadInfo& leader = GC.getLeaderHeadInfo(player(0).getPersonalityType());
	const CivicTypes favorite = (CivicTypes)leader.getFavoriteCivic();
	CHECK(favorite != NO_CIVIC);
	const CivicOptionTypes option = (CivicOptionTypes)GC.getCivicInfo(favorite).getCivicOptionType();
	CivicTypes other = NO_CIVIC;
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
		if (i != favorite && GC.getCivicInfo((CivicTypes)i).getCivicOptionType() == option)
			other = (CivicTypes)i;
	const auto sympathyIfShared = [&](std::vector<bool> shared) {
		for (int i = 0; i < 4; i++)
			player(i).setCivics(option, shared[i] ? favorite : other);
		return player(0).AI_getFavoriteCivicAttitude((PlayerTypes)1);
	};
	player(0).AI_changeFavoriteCivicCounter((PlayerTypes)1, 100);
	const int full = leader.getFavoriteCivicAttitudeChange() + leader.getFavoriteCivicAttitudeChangeLimit();
	CHECK(full >= 2);

	CHECK_EQUAL(0, sympathyIfShared({true, false, true, true}));
	CHECK_EQUAL(full, sympathyIfShared({true, true, false, false}));
	CHECK_EQUAL(full, sympathyIfShared({true, true, true, false}));
	CHECK_EQUAL(full / 2, sympathyIfShared({true, true, true, true}));

	// Only the living count, although the dead keep their civics
	player(2).setAlive(false);
	player(3).setAlive(false);
	CHECK_EQUAL(full, sympathyIfShared({true, true, true, true}));
}

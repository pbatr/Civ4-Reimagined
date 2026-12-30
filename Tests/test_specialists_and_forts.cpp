#include "Testing.h"
#include "CvGameTextMgr.h"

static CvPlayerAI& player() { return GET_PLAYER((PlayerTypes)0); }

static CvCity* start()
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ETHIOPIA"});
	player().found(5, 5);
	return player().getCapitalCity();
}

// Specialists that a building gives for free get the commerce of their type like citizens do.
TEST(free_specialists_get_the_commerce_of_their_type)
{
	for (const char* name : {"SPECIALIST_PRIEST", "SPECIALIST_ARTIST", "SPECIALIST_SCIENTIST"})
	{
		CvCity* city = start();
		const SpecialistTypes specialist = type<SpecialistTypes>(name);
		for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		{
			const CommerceTypes commerce = (CommerceTypes)i;
			city->setFreeSpecialistCount(specialist, 2);
			const int before = city->getBaseCommerceRateTimes100(commerce);
			player().changeSpecialistCommerceChange(specialist, commerce, 3);
			const int with = city->getBaseCommerceRateTimes100(commerce);
			CHECK_EQUAL(before + 600, with);
			const int promised = city->getAdditionalBaseCommerceRateBySpecialistImpl(commerce, specialist, 1, true);
			city->changeFreeSpecialistCount(specialist, 1);
			CHECK_EQUAL(with + 100 * promised, city->getBaseCommerceRateTimes100(commerce));
			player().changeSpecialistCommerceChange(specialist, commerce, -3);
		}
	}
}

TEST(forts_spread_culture_on_their_plot_with_vassalage)
{
	start();
	const CivicTypes vassalage = type<CivicTypes>("CIVIC_VASSALAGE");
	const CivicOptionTypes option = (CivicOptionTypes)GC.getCivicInfo(vassalage).getCivicOptionType();
	const CivicTypes old = player().getCivics(option);
	CvPlot* fort = GC.getMap().plot(6, 4);
	CHECK_EQUAL(0, (int)fort->getOwner());
	for (int with = 0; with < 2; with++)
	{
		player().setCivics(option, with ? vassalage : old);
		for (int improved = 0; improved < 2; improved++)
		{
			fort->setImprovementType(improved ? type<ImprovementTypes>("IMPROVEMENT_FORT") : NO_IMPROVEMENT);
			const int before = fort->getCulture((PlayerTypes)0);
			fort->doTurn();
			CHECK_EQUAL(with && improved ? 5 : 0, fort->getCulture((PlayerTypes)0) - before);
		}
	}
	CvWStringBuffer help;
	GAMETEXT.parseCivicInfo(help, vassalage);
	CHECK(std::wstring(help.getCString()).find(L"on the Plot of every") != std::wstring::npos);
}

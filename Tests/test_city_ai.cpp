#include "Testing.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct CityAccess : CvCityAI
{
	static int countGoodSpecialists(const CvCity* city)
	{
		return (static_cast<const CvCityAI*>(city)->*&CityAccess::AI_countGoodSpecialists)(true);
	}
};

// Medieval Khmer cities with a temple of the state religion can have any number of priests.
TEST(unlimited_priests_do_not_exceed_the_population)
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_KHMER"});
	player(1).setCurrentEra(ERA_MEDIEVAL);
	const SpecialistTypes priest = type<SpecialistTypes>("SPECIALIST_PRIEST");
	CvCity* city = player(1).initCity(10, 10, true, true);
	city->setPopulation(6);
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_HINDUISM");
	city->setHasReligion(religion, true, false, false);
	player(1).changeStateReligionCount(1);
	player(1).setLastStateReligion(religion);
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_HINDU_TEMPLE"), 1);
	city->updateStateReligionTempleCache();
	CHECK_EQUAL(MAX_INT, city->getMaxSpecialistCount(priest));
	player(1).changeSpecialistCommerceChange(priest, COMMERCE_RESEARCH, 5); // makes them worth it
	const int count = CityAccess::countGoodSpecialists(city);
	CHECK(count > 0);
	CHECK(count <= 6);
}

TEST(barbarians_do_not_value_projects)
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_EGYPT", "CIVILIZATION_INCA", "CIVILIZATION_ENGLAND"});
	CvPlayerAI& barbarians = GET_PLAYER(BARBARIAN_PLAYER);
	barbarians.initCity(10, 10, true, true);
	for (int i = 0; i < 4; i++)
		GET_TEAM(player(i).getTeam()).setHasTech(type<TechTypes>("TECH_WRITING"), true, (PlayerTypes)i, false, false);
	const TechTypes tech = (TechTypes)GC.getProjectInfo(type<ProjectTypes>("PROJECT_THE_INTERNET")).getTechPrereq();
	GET_TEAM(barbarians.getTeam()).setHasTech(tech, true, BARBARIAN_PLAYER, false, false);
	bool enablesWonder = false;
	CHECK_EQUAL(0, barbarians.AI_techProjectValue(tech, enablesWonder));
}

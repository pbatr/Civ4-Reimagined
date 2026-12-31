#include "Testing.h"

// Players can give their units any name, even one that looks like a placeholder. (City names lose their percent signs.)
TEST(messages_about_units_with_percent_signs)
{
	const wchar_t* const name = L"100% %d %s";
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ETHIOPIA"});
	TestEngine::addText("TXT_KEY_MISC_UNIT_DISBANDED_NO_MONEY", L"[%s1]");
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
	player.initUnit(type<UnitTypes>("UNIT_WARRIOR"), 8, 8)->setName(name);
	std::vector<std::wstring>& news = TestEngine::userInterface().news;
	news.clear();
	player.disbandUnit(true);
	CHECK_EQUAL(0, player.getNumUnits());
	CHECK_EQUAL(1, (int)news.size());
	CHECK(news.at(0) == L"[" + std::wstring(name) + L"]");
}

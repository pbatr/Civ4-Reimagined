#include "Testing.h"
#include "engine/MemoryStream.h"

// The game saves the XML's content in cache files and reads those the next time it starts.
// Reading must use exactly what was written, otherwise everything after the mistake is wrong.
static std::vector<char> content(MemoryStream& stream)
{
	std::vector<char> result(stream.GetEOF());
	stream.CopyToMem(result.data());
	return result;
}

template <class Info>
static void checkCache(const std::vector<Info*>& infos)
{
	CHECK(!infos.empty());
	for (const Info* info : infos)
	{
		MemoryStream written, writtenAgain;
		const_cast<Info*>(info)->write(&written);
		Info* copy = new Info;
		std::string error;
		try
		{
			written.Rewind();
			copy->read(&written);
			if (!written.AtEnd())
				error = "didn't read everything";
			copy->write(&writtenAgain);
			if (error.empty() && content(written) != content(writtenAgain))
				error = "changed after reading";
		}
		catch (const std::exception& e)
		{
			error = e.what();
		}
		delete copy;
		if (!error.empty())
		{
			failTest(__FILE__, __LINE__, std::string(info->getType()) + ": " + error);
			return;
		}
	}
}

TEST(techs_survive_the_cache) { checkCache(GC.getTechInfo()); }
TEST(promotions_survive_the_cache) { checkCache(GC.getPromotionInfo()); }
TEST(handicaps_survive_the_cache) { checkCache(GC.getHandicapInfo()); }
TEST(bonuses_survive_the_cache) { checkCache(GC.getBonusInfo()); }
TEST(improvements_survive_the_cache) { checkCache(GC.getImprovementInfo()); }
TEST(buildings_survive_the_cache) { checkCache(GC.getBuildingInfo()); }
TEST(civics_survive_the_cache) { checkCache(GC.getCivicInfo()); }
TEST(leaders_survive_the_cache) { checkCache(GC.getLeaderHeadInfo()); }
TEST(units_survive_the_cache) { checkCache(GC.getUnitInfo()); }
TEST(civilizations_survive_the_cache) { checkCache(GC.getCivilizationInfo()); }
TEST(events_survive_the_cache) { checkCache(GC.getEventInfo()); }
TEST(event_triggers_survive_the_cache) { checkCache(GC.getEventTriggerInfo()); }

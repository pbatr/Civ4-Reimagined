#include "Testing.h"
#include "CvMessageData.h"
#include "engine/MemoryStream.h"

// Gives a new random value whenever something is read, and remembers it as if it had been there.
class RandomStream : public MemoryStream
{
public:
	explicit RandomStream(int seed) { random.init(seed); }
	using MemoryStream::Read;
	void Read(int* value) override { *value = random.get(8, "test"); Write(*value); } // small, because it can be the length of a list
	void Read(bool* value) override { *value = random.get(2, "test") != 0; Write(*value); }

private:
	CvRandom random;
};

static std::string bytes(MemoryStream& stream)
{
	std::string result(stream.GetEOF(), 0);
	stream.CopyToMem(&result[0]);
	return result;
}

// In multiplayer, every order of a player is sent to the other computers.
TEST(messages_arrive_as_they_were_sent)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	int types = 0;
	for (int type = 0; type <= GAMEMESSAGE_MOD_NET_MESSAGE; type++)
	{
		const std::unique_ptr<CvMessageData> message(CvMessageData::createMessage((GameMessageTypes)type));
		if (!message)
			continue; // handled by the game's .exe
		types++;
		CHECK_EQUAL(type, (int)message->getType());
		for (int seed = 0; seed < 20; seed++)
		{
			RandomStream received(seed);
			MemoryStream sent;
			message->SetFromBuffer(&received);
			message->PutInBuffer(&sent);
			if (bytes(received) != bytes(sent))
			{
				failTest(__FILE__, __LINE__, "message " + std::to_string(type) + " is sent differently than it is read");
				break;
			}
		}
	}
	CHECK_EQUAL(26, types);
}

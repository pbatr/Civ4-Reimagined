#include "Testing.h"
#include <cstring>

struct Test { std::string name; TestFunction function; };
static std::vector<Test>& tests() { static std::vector<Test> all; return all; }
static int failures = 0;

TestRegistration::TestRegistration(const char* file, const char* name, TestFunction function)
{
	std::string module = strrchr(file, '/') ? strrchr(file, '/') + 1 : file;
	const Test test = { module.substr(0, module.find('.')) + "." + name, function };
	tests().push_back(test);
}

void failTest(const char* file, int line, const std::string& message)
{
	failures++;
	printf("    %s:%d: %s\n", file, line, message.c_str());
}

// Usage: tests <fixture XML folder> <mod XML folder> [only run tests whose name contains this]
int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc < 3)
		return 2;
	try
	{
		std::vector<std::string> folders(argv + 1, argv + 3);
		TestEngine::loadMod(folders);
	}
	catch (const std::exception& e)
	{
		printf("Loading the mod's XML failed: %s\n", e.what());
		return 1;
	}

	int run = 0, failed = 0;
	for (const Test& test : tests())
	{
		if (argc > 3 && test.name.find(argv[3]) == std::string::npos)
			continue;
		run++;
		const int before = failures;
		try
		{
			test.function();
		}
		catch (const std::exception& e)
		{
			failTest(test.name.c_str(), 0, e.what());
		}
		failed += failures > before;
		printf("%s %s\n", failures > before ? "FAIL" : "ok  ", test.name.c_str());
	}
	for (const auto& failed : TestEngine::failedAsserts())
		printf("assert failed %dx: %s\n", failed.second, failed.first.c_str());
	printf("\n%d tests, %d failed\n", run, failed);
	return failed > 0 || run == 0;
}

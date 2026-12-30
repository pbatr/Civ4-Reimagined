#include "Testing.h"
#include <cstring>
#include <map>
#include <cxxabi.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <filesystem>
#include <fstream>
#include <set>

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

// The code of the DLL's own checks that may fail, from known_checks.txt
static std::set<std::string> knownChecks;

static void readKnownChecks()
{
	std::ifstream file((std::filesystem::path(__FILE__).parent_path() / "known_checks.txt").string());
	std::string line;
	while (std::getline(file, line))
		if (!line.empty() && line[0] != '#')
			knownChecks.insert(line);
}

static std::string readLine(const char* path, int number)
{
	std::ifstream file(path);
	std::string line;
	while (number-- > 0 && std::getline(file, line)) {}
	const size_t start = line.find_first_not_of(" \t"), end = line.find(';');
	return start == std::string::npos ? "" : line.substr(start, end == std::string::npos ? end : end - start);
}

// Called when one of the DLL's own checks fails: FAssert(what should be true)
void failedCheck(const char* path, int line)
{
	static std::map<std::pair<std::string, int>, bool> seen; // so that each place is only reported once
	if (seen[std::make_pair(std::string(path), line)])
		return;
	seen[std::make_pair(std::string(path), line)] = true;
	const std::string name = std::filesystem::path(path).filename().string(), code = readLine(path, line);
	if (knownChecks.count(name + ": " + code))
		return;
	std::string message = "a check of the DLL failed: " + code;
	void* callers[16];
	const int count = backtrace(callers, 16);
	for (int i = 1; i < count; i++)
	{
		Dl_info info;
		if (!dladdr(callers[i], &info) || !info.dli_sname)
			continue;
		char* readable = abi::__cxa_demangle(info.dli_sname, NULL, NULL, NULL);
		const std::string caller = readable ? readable : info.dli_sname;
		free(readable);
		if (caller.find("failedCheck") == std::string::npos && caller.find("FAssert") == std::string::npos)
			message += "\n        called by " + caller.substr(0, caller.find('('));
	}
	failTest(name.c_str(), line, message);
}

// Usage: tests <fixture XML folder> <mod XML folder> [only run tests whose name contains this]
// PART="1 of 4" only runs every fourth test, so that several programs can share the work.
int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	readKnownChecks();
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

	int part = 1, parts = 1, number = 0;
	if (getenv("PART"))
		sscanf(getenv("PART"), "%d of %d", &part, &parts);

	int run = 0, failed = 0;
	for (const Test& test : tests())
	{
		if (argc > 3 && test.name.find(argv[3]) == std::string::npos)
			continue;
		if (number++ % parts != part - 1)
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
	printf("\n%d tests, %d failed\n", run, failed);
	return failed > 0 || number == 0;
}

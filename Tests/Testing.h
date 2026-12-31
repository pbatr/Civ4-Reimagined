#pragma once
// A test is TEST(name) { ... } with CHECK or CHECK_EQUAL inside. See test_unique_powers.cpp.
#include <cstdlib>
#include "engine/TestEngine.h"
#include <sstream>

typedef void (*TestFunction)();
struct TestRegistration { TestRegistration(const char* file, const char* name, TestFunction function); };
void failTest(const char* file, int line, const std::string& message);

#define TEST(name) \
	static void test_##name(); \
	static TestRegistration registration_##name(__FILE__, #name, test_##name); \
	static void test_##name()

#define CHECK(condition) do { if (!(condition)) failTest(__FILE__, __LINE__, #condition); } while (0)

// For what only has to happen with the usual civilizations and maps. WORLD=<n> plays every test with others.
#define CHECK_USUAL(condition) do { const bool holds_ = static_cast<bool>(condition); if (!holds_ && !getenv("WORLD")) failTest(__FILE__, __LINE__, #condition); } while (0)

#define CHECK_EQUAL(expected, actual) do { \
	const auto expected_ = (expected); const auto actual_ = (actual); \
	if (!(expected_ == actual_)) { \
		std::ostringstream message_; message_ << #actual << ": expected " << expected_ << ", got " << actual_; \
		failTest(__FILE__, __LINE__, message_.str()); } } while (0)

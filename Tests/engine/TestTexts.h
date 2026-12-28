#pragma once
// The mod's texts, in place of the text manager inside the game's .exe.
#include "CvGameCoreDLL.h"
#include <cstdarg>
#include <map>
#include <set>

class TestTexts
{
public:
	void add(const char* tag, const wchar* text) { texts[CvWString(tag).c_str()] = text; }

	// Fills in the placeholders, such as %s1_CityName, %d2, %D3 (with a plus or minus) and %F4 (a symbol).
	// Texts of the base game aren't available: for those, the result is the tag.
	std::wstring format(const std::wstring& tag, va_list args);

	// Texts that got something else than they expect
	std::set<std::string> problems;

private:
	const std::wstring& find(const std::wstring& tag) const;

	std::map<std::wstring, std::wstring> texts;
};

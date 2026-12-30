#pragma once
#include <cstdarg>
#include <cwchar>
#include <vector>
#include <list>
#include <string>
#include <algorithm>
#include <windows.h>

// The DLL calls these again with the same args when they fail. That works with Visual C++,
// but on 64-bit Linux the first call uses the args up, so each call gets a copy.
inline int vsnprintfWithCopy(char* buffer, size_t count, const char* format, va_list args)
{
	va_list copy;
	va_copy(copy, args);
	const int n = vsnprintf(buffer, count, format, copy);
	va_end(copy);
	return n;
}
inline int vsnwprintfWithCopy(wchar_t* buffer, size_t count, const wchar_t* format, va_list args)
{
	va_list copy;
	va_copy(copy, args);
	const int n = oc4_vswprintf(buffer, count, format, copy);
	va_end(copy);
	return n;
}
#undef _vsnprintf
#define _vsnprintf vsnprintfWithCopy
#define _vsnwprintf vsnwprintfWithCopy

// VC7.1's swprintf without a buffer size
inline int swprintf(wchar_t* buffer, const wchar_t* format, ...)
{
	va_list args; va_start(args, format);
	int n = _vsnwprintf(buffer, 4096, format, args);
	va_end(args);
	return n;
}

// Turns an unfinished change of the AI on and off, so that Tests/arena.py can let both versions play against each other:
//   if (EXPERIMENT(getOwnerINLINE(), 1)) { new code } else { old code }
//   EXPERIMENT_VALUE("SHARE", 10) is 10 unless arena.py gets --set SHARE=20
// Only the tests know these, so the DLL doesn't compile until they are removed.
bool isExperiment(int player, int number);
int experimentValue(const char* name, int normal);
#define EXPERIMENT(player, number) isExperiment(player, number)
#define EXPERIMENT_VALUE(name, normal) ([]{ static const int value = experimentValue(name, normal); return value; }())

// The DLL's own checks: outside of Windows, FAssert.h calls this.
void failedCheck(const char* file, int line);
inline void FAssert(bool ok, const char* file = __builtin_FILE(), int line = __builtin_LINE())
{
	if (!ok)
		failedCheck(file, line);
}

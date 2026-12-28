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

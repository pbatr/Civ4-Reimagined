#pragma once
#include <cstdarg>
#include <cwchar>
#include <vector>
#include <list>
#include <string>
#include <algorithm>
#include <windows.h>
// VC7.1's swprintf without a buffer size
inline int swprintf(wchar_t* buffer, const wchar_t* format, ...)
{
	va_list args; va_start(args, format);
	int n = _vsnwprintf(buffer, 4096, format, args);
	va_end(args);
	return n;
}

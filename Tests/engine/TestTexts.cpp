#include "TestTexts.h"
#include <vector>

const std::wstring& TestTexts::find(const std::wstring& tag) const
{
	const auto it = texts.find(tag);
	return it == texts.end() ? tag : it->second;
}

struct Placeholder { size_t begin, end; wchar_t kind; size_t number; };

static std::vector<Placeholder> findPlaceholders(const std::wstring& text)
{
	std::vector<Placeholder> result;
	for (size_t i = 0; i + 2 < text.size(); i++)
	{
		if (text[i] != L'%')
			continue;
		if (text[i + 1] == L'%')
		{
			i++;
			continue;
		}
		if (!wcschr(L"sdDFc", text[i + 1]) || !iswdigit(text[i + 2]))
			continue;
		Placeholder p = { i, i + 2, text[i + 1], 0 };
		while (p.end < text.size() && iswdigit(text[p.end]))
			p.number = p.number * 10 + (text[p.end++] - L'0');
		while (p.end < text.size() && (iswalnum(text[p.end]) || text[p.end] == L'_'))
			p.end++;
		result.push_back(p);
		i = p.end - 1;
	}
	return result;
}

std::wstring TestTexts::format(const std::wstring& tag, va_list args)
{
	const std::wstring& text = find(tag);
	const std::vector<Placeholder> placeholders = findPlaceholders(text);
	size_t count = 0;
	for (const Placeholder& p : placeholders)
		count = std::max(count, p.number);
	std::vector<intptr_t> values;
	for (size_t i = 0; i < count; i++)
		values.push_back(va_arg(args, intptr_t));

	std::wstring result;
	size_t copied = 0;
	for (const Placeholder& p : placeholders)
	{
		result.append(text, copied, p.begin - copied);
		copied = p.end;
		const intptr_t value = p.number > 0 ? values[p.number - 1] : 0;
		if (p.kind == L's')
		{
			if ((uintptr_t)value < 0x100000 || (value >> 31) == -1) // a number instead of an address
				problems.insert(std::string(tag.begin(), tag.end()) + ": %s" + std::to_string(p.number) + " got the number " + std::to_string((int)value));
			else
				result += find((const wchar_t*)value);
		}
		else if (p.kind == L'F' || p.kind == L'c')
			result += (wchar_t)(int)value;
		else
			result += (p.kind == L'D' && (int)value > 0 ? L"+" : L"") + std::to_wstring((int)value);
	}
	result.append(text, copied, std::wstring::npos);
	for (size_t i = 0; (i = result.find(L"%%", i)) != std::wstring::npos; i++)
		result.erase(i, 1);
	return result;
}

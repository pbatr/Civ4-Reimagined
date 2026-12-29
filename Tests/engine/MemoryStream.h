#pragma once
// Keeps a saved game in memory, so that tests can save and load.
#include "FDataStreamBase.h"
#include <cstring>
#include <dlfcn.h>
#include <map>
#include <set>
#include <string>
#include <stdexcept>
#include <vector>

class MemoryStream : public FDataStreamBase
{
public:
	void Rewind() override { position = 0; }
	bool AtEnd() override { return position == data.size(); }
	void FastFwd() override { position = (unsigned int)data.size(); }
	unsigned int GetPosition() const override { return position; }
	void SetPosition(unsigned int newPosition) override { position = newPosition; }
	void Truncate() override { data.resize(position); }
	void Flush() override {}
	unsigned int GetEOF() const override { return (unsigned int)data.size(); }
	unsigned int GetSizeLeft() const override { return (unsigned int)data.size() - position; }
	void CopyToMem(void* memory) override { memcpy(memory, data.data(), data.size()); }

	unsigned int WriteString(const wchar* s) override { remember(__builtin_return_address(0)); return writeText(std::wstring(s ? s : L"")); }
	unsigned int WriteString(const char* s) override { remember(__builtin_return_address(0)); return writeText(std::string(s ? s : "")); }
	unsigned int WriteString(const std::string& s) override { remember(__builtin_return_address(0)); return writeText(s); }
	unsigned int WriteString(const std::wstring& s) override { remember(__builtin_return_address(0)); return writeText(s); }
	unsigned int WriteString(int count, std::string s[]) override { remember(__builtin_return_address(0)); return writeTexts(count, s); }
	unsigned int WriteString(int count, std::wstring s[]) override { remember(__builtin_return_address(0)); return writeTexts(count, s); }
	unsigned int ReadString(char* s) override { return readBuffer<std::string>(s); }
	unsigned int ReadString(wchar* s) override { return readBuffer<std::wstring>(s); }
	unsigned int ReadString(std::string& s) override { return readText(s); }
	unsigned int ReadString(std::wstring& s) override { return readText(s); }
	unsigned int ReadString(int count, std::string s[]) override { return readTexts(count, s); }
	unsigned int ReadString(int count, std::wstring s[]) override { return readTexts(count, s); }
	char* ReadString() override { return readNew<std::string, char>(); }
	wchar* ReadWideString() override { return readNew<std::wstring, wchar>(); }

#define STREAM_READ(T) \
	void Read(T* value) override { get(value, 1); } \
	void Read(int count, T values[]) override { get(values, count); }
// 4 bytes as in the game. On Linux and Mac, long and the sizes of lists have 8.
#define STREAM_LONG(T, Stored) \
	void Read(T* value) override { Stored stored; get(&stored, 1); *value = stored; } \
	void Read(int count, T values[]) override { for (int i = 0; i < count; i++) Read(&values[i]); } \
	void Write(T value) override { remember(__builtin_return_address(0)); const Stored stored = (Stored)value; put(&stored, 1); } \
	void Write(int count, const T values[]) override { for (int i = 0; i < count; i++) Write(values[i]); }
#define STREAM_TYPE(T) STREAM_READ(T) \
	void Write(T value) override { remember(__builtin_return_address(0)); put(&value, 1); } \
	void Write(int count, const T values[]) override { remember(__builtin_return_address(0)); put(values, count); }
	STREAM_TYPE(char) STREAM_TYPE(byte) STREAM_TYPE(bool)
	STREAM_TYPE(short) STREAM_TYPE(unsigned short)
	STREAM_TYPE(int) STREAM_TYPE(unsigned int)
	STREAM_LONG(long, int) STREAM_LONG(unsigned long, unsigned int)
	STREAM_TYPE(float) STREAM_TYPE(double)
#undef STREAM_TYPE
#undef STREAM_LONG
#undef STREAM_READ

	// Describes the first differences to another saved game, up to one for each line of code.
	std::vector<std::string> compare(const MemoryStream& other) const;

private:
	void remember(void* caller)
	{
		if (writers.empty() || writers.back().first < position)
			writers.emplace_back(position, caller);
	}

	template <class T> void put(const T* values, size_t count)
	{
		const char* bytes = (const char*)values;
		const size_t size = count * sizeof(T);
		data.resize(position + size);
		if (size > 0 && bytes)
			memcpy(&data[position], bytes, size);
		else if (size > 0) // the DLL does this with a list that no XML file fills
			memset(&data[position], 0, size);
		position += (unsigned int)size;
	}
	template <class T> void get(T* values, size_t count)
	{
		if (count * sizeof(T) > GetSizeLeft())
			throw std::runtime_error("read past the end of the saved game");
		if (count > 0)
			memcpy(values, &data[position], count * sizeof(T));
		position += (unsigned int)(count * sizeof(T));
	}
	template <class S> unsigned int writeText(const S& s)
	{
		Write((int)s.size());
		put(s.data(), s.size());
		return (unsigned int)s.size();
	}
	template <class S> unsigned int readText(S& s)
	{
		int size = 0;
		Read(&size);
		if (size < 0 || size * sizeof(typename S::value_type) > GetSizeLeft())
			throw std::runtime_error("bad text in the saved game");
		s.resize(size);
		get(&s[0], size);
		return (unsigned int)size;
	}
	template <class S> unsigned int writeTexts(int count, S s[])
	{
		for (int i = 0; i < count; i++)
			writeText(s[i]);
		return count;
	}
	template <class S> unsigned int readTexts(int count, S s[])
	{
		for (int i = 0; i < count; i++)
			readText(s[i]);
		return count;
	}
	template <class S, class C> unsigned int readBuffer(C* buffer)
	{
		S s;
		readText(s);
		memcpy(buffer, s.c_str(), (s.size() + 1) * sizeof(C));
		return (unsigned int)s.size();
	}
	template <class S, class C> C* readNew()
	{
		S s;
		readText(s);
		C* text = new C[s.size() + 1];
		memcpy(text, s.c_str(), (s.size() + 1) * sizeof(C));
		return text;
	}

	std::vector<std::pair<unsigned int, void*>> writers; // position and the code that wrote there
	std::vector<char> data;
	unsigned int position = 0;
};

inline std::vector<std::string> MemoryStream::compare(const MemoryStream& other) const
{
	// Part of the memory checker, so only there with --sanitize.
	typedef void (*Describe)(void* address, const char* format, char* result, size_t size);
	static const Describe describe = (Describe)dlsym(RTLD_DEFAULT, "__sanitizer_symbolize_pc");

	std::vector<std::string> result;
	std::set<void*> seen;
	auto a = writers.begin(), b = other.writers.begin();
	for (; a != writers.end() && b != other.writers.end(); ++a, ++b)
	{
		const auto nextA = std::next(a), nextB = std::next(b);
		const size_t endA = nextA == writers.end() ? data.size() : nextA->first;
		const size_t endB = nextB == other.writers.end() ? other.data.size() : nextB->first;
		const bool sameLength = endA - a->first == endB - b->first;
		if (a->second == b->second && sameLength && memcmp(&data[a->first], &other.data[b->first], endA - a->first) == 0)
			continue;
		if (seen.insert(a->second).second)
		{
			char where[300] = "a value (use --sanitize to see which one)";
			if (describe)
				describe((char*)a->second - 1, "%f %S", where, sizeof(where));
			std::string text = where;
			if (a->second == b->second && sameLength && endA - a->first >= sizeof(int))
				for (size_t i = 0; i + sizeof(int) <= endA - a->first; i += sizeof(int))
				{
					int before, after;
					memcpy(&before, &data[a->first + i], sizeof(int));
					memcpy(&after, &other.data[b->first + i], sizeof(int));
					if (before != after)
					{
						text += " [" + std::to_string(i / sizeof(int)) + "]: " + std::to_string(after) + " instead of " + std::to_string(before);
						break;
					}
				}
			result.push_back(text);
		}
		if (a->second != b->second || !sameLength)
		{
			result.push_back("(the rest can't be compared)");
			break;
		}
	}
	return result;
}

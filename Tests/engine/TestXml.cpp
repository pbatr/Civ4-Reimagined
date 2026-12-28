#include "TestXml.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>

static std::string normalise(std::string path)
{
	std::string result;
	for (char c : path)
	{
		c = c == '\\' ? '/' : (char)tolower((unsigned char)c);
		if (c != '/' || (!result.empty() && result.back() != '/'))
			result += c;
	}
	for (const char* prefix : { "assets/", "xml/" })
		if (result.rfind(prefix, 0) == 0)
			result.erase(0, strlen(prefix));
	return result;
}

static std::string trim(const std::string& text)
{
	const size_t begin = text.find_first_not_of(" \t\r\n");
	return begin == std::string::npos ? "" : text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}

static std::string decodeEntities(const std::string& text)
{
	static const std::pair<const char*, const char*> entities[] = { {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&amp;", "&"} };
	std::string result;
	for (size_t i = 0; i < text.size();)
	{
		bool found = false;
		for (const auto& entity : entities)
		{
			if (text.compare(i, strlen(entity.first), entity.first) == 0)
			{
				result += entity.second;
				i += strlen(entity.first);
				found = true;
				break;
			}
		}
		if (!found)
			result += text[i++];
	}
	return result;
}

// Comments and attributes are skipped: the DLL only looks at elements and their text.
static std::unique_ptr<XmlNode> parse(const std::string& s)
{
	std::unique_ptr<XmlNode> document(new XmlNode);
	XmlNode* node = document.get();
	size_t pos = 0;
	auto skipPast = [&](const char* end) {
		const size_t found = s.find(end, pos);
		if (found == std::string::npos)
			throw std::runtime_error(std::string("missing ") + end);
		pos = found + strlen(end);
	};
	while (pos < s.size())
	{
		if (s[pos] != '<')
		{
			const size_t end = std::min(s.find('<', pos), s.size());
			node->text += s.substr(pos, end - pos);
			pos = end;
		}
		else if (s.compare(pos, 4, "<!--") == 0)
			skipPast("-->");
		else if (s[pos + 1] == '?' || s[pos + 1] == '!')
			skipPast(">");
		else if (s[pos + 1] == '/')
		{
			const size_t start = pos + 2;
			skipPast(">");
			const std::string name = trim(s.substr(start, pos - 1 - start));
			if (!node->parent || name != node->name)
				throw std::runtime_error("unexpected </" + name + "> in <" + node->name + ">");
			node->text = decodeEntities(trim(node->text));
			node = node->parent;
		}
		else
		{
			const size_t start = pos + 1;
			skipPast(">");
			std::string tag = s.substr(start, pos - 1 - start);
			const bool empty = !tag.empty() && tag.back() == '/';
			if (empty)
				tag.pop_back();
			std::unique_ptr<XmlNode> child(new XmlNode);
			child->name = tag.substr(0, tag.find_first_of(" \t\r\n"));
			child->parent = node;
			child->index = node->children.size();
			node->children.push_back(std::move(child));
			if (!empty)
				node = node->children.back().get();
		}
	}
	if (node->parent)
		throw std::runtime_error("<" + node->name + "> is never closed");
	return document;
}

XmlNode* XmlNode::child(const std::string& tag) const
{
	for (const auto& node : children)
		if (node->name == tag)
			return node.get();
	return NULL;
}

XmlNode* XmlNode::sibling(int offset) const
{
	const size_t target = index + offset;
	return parent && target < parent->children.size() ? parent->children[target].get() : NULL;
}

static bool moveTo(FXml* xml, XmlNode* node)
{
	if (node)
		xml->cursor = node;
	return node != NULL;
}

void TestXml::addFolder(const std::string& folder)
{
	namespace fs = std::filesystem;
	for (const auto& entry : fs::recursive_directory_iterator(folder))
		if (entry.is_regular_file())
			files[normalise(fs::relative(entry.path(), folder).generic_string())] = entry.path().string();
}

void TestXml::enumerateFiles(std::vector<CvString>& result, const char* pattern) const
{
	const std::string path = normalise(pattern), folder = path.substr(0, path.find('*'));
	for (const auto& file : files)
		if (file.first.compare(0, folder.size(), folder) == 0)
			result.push_back(file.first.c_str());
}

bool TestXml::LoadXml(FXml* xml, const TCHAR* file)
{
	const std::string key = normalise(file);
	const auto it = files.find(key);
	xml->cursor = NULL;
	xml->document.reset();
	if (it == files.end())
	{
		missingFiles.insert(key);
		return false;
	}
	std::ifstream stream(it->second.c_str(), std::ios::binary);
	std::string content((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
	xml->utf8 = content.compare(0, 3, "\xEF\xBB\xBF") == 0 || content.substr(0, 100).find("UTF-8") != std::string::npos;
	if (content.compare(0, 3, "\xEF\xBB\xBF") == 0)
		content.erase(0, 3);
	try
	{
		xml->document = parse(content);
	}
	catch (const std::exception& e)
	{
		throw std::runtime_error(it->second + ": " + e.what());
	}
	return moveTo(xml, xml->document->children.empty() ? NULL : xml->document->children[0].get());
}

bool TestXml::LocateNode(FXml* xml, const TCHAR* path)
{
	XmlNode* node = xml->document.get();
	std::string rest = path;
	while (node && !rest.empty())
	{
		const size_t slash = rest.find('/');
		node = node->child(rest.substr(0, slash));
		rest = slash == std::string::npos ? "" : rest.substr(slash + 1);
	}
	return moveTo(xml, node);
}

int TestXml::NumOfElementsByTagName(FXml* xml, TCHAR* path)
{
	std::vector<const XmlNode*> nodes(1, xml->document.get());
	std::string rest = path;
	while (!rest.empty())
	{
		const size_t slash = rest.find('/');
		std::vector<const XmlNode*> next;
		for (const XmlNode* node : nodes)
			for (const auto& child : node->children)
				if (child->name == rest.substr(0, slash))
					next.push_back(child.get());
		nodes.swap(next);
		rest = slash == std::string::npos ? "" : rest.substr(slash + 1);
	}
	return (int)nodes.size();
}

bool TestXml::LocateFirstSiblingNodeByTagName(FXml* xml, TCHAR* tag)
{
	return xml->cursor && xml->cursor->parent && moveTo(xml, xml->cursor->parent->child(tag));
}

bool TestXml::LocateNextSiblingNodeByTagName(FXml* xml, TCHAR* tag)
{
	XmlNode* node = xml->cursor;
	while (node && (node = node->sibling(1)) != NULL)
		if (node->name == tag)
			return moveTo(xml, node);
	return false;
}

bool TestXml::NextSibling(FXml* xml) { return xml->cursor && moveTo(xml, xml->cursor->sibling(1)); }
bool TestXml::PrevSibling(FXml* xml) { return xml->cursor && moveTo(xml, xml->cursor->sibling(-1)); }

bool TestXml::SetToChild(FXml* xml)
{
	return xml->cursor && !xml->cursor->children.empty() && moveTo(xml, xml->cursor->children[0].get());
}

bool TestXml::SetToChildByTagName(FXml* xml, const TCHAR* tag) { return xml->cursor && moveTo(xml, xml->cursor->child(tag)); }

bool TestXml::SetToParent(FXml* xml)
{
	return xml->cursor && xml->cursor->parent && xml->cursor->parent->parent && moveTo(xml, xml->cursor->parent);
}

int TestXml::GetLastNodeTextSize(FXml* xml) { return xml->cursor ? (int)xml->cursor->text.size() + 1 : 0; }

bool TestXml::GetLastNodeValue(FXml* xml, std::string& value)
{
	if (!xml->cursor)
		return false;
	value = xml->cursor->text;
	return true;
}

bool TestXml::GetLastNodeValue(FXml* xml, std::wstring& value)
{
	if (!xml->cursor)
		return false;
	const std::string& text = xml->cursor->text;
	const UINT codePage = xml->utf8 ? CP_UTF8 : CP_ACP;
	value.resize(text.size());
	value.resize(text.empty() ? 0 : MultiByteToWideChar(codePage, 0, text.c_str(), (int)text.size(), &value[0], (int)value.size()));
	return true;
}

bool TestXml::GetLastNodeValue(FXml* xml, char* value)
{
	if (!xml->cursor)
		return false;
	strcpy(value, xml->cursor->text.c_str());
	return true;
}

bool TestXml::GetLastNodeValue(FXml* xml, wchar* value)
{
	std::wstring text;
	if (!GetLastNodeValue(xml, text))
		return false;
	wcscpy(value, text.c_str());
	return true;
}

bool TestXml::GetLastNodeValue(FXml* xml, bool* value)
{
	if (!xml->cursor)
		return false;
	*value = xml->cursor->text == "1" || xml->cursor->text == "true";
	return true;
}

bool TestXml::GetLastNodeValue(FXml* xml, int* value)
{
	if (!xml->cursor)
		return false;
	*value = atoi(xml->cursor->text.c_str());
	return true;
}

bool TestXml::GetLastNodeValue(FXml* xml, unsigned int* value) { return GetLastNodeValue(xml, (int*)value); }

bool TestXml::GetLastNodeValue(FXml* xml, float* value)
{
	if (!xml->cursor)
		return false;
	*value = (float)atof(xml->cursor->text.c_str());
	return true;
}

// The game takes this from the schema of the defines files, which only has these types.
bool TestXml::GetLastLocatedNodeType(FXml* xml, TCHAR* type)
{
	if (!xml->cursor)
		return false;
	const std::string& name = xml->cursor->name;
	strcpy(type, name == "iDefineIntVal" ? "int" : name == "fDefineFloatVal" ? "float" : name == "bDefineBoolVal" ? "boolean" : "");
	return true;
}

int TestXml::NumOfChildrenByTagName(FXml* xml, const TCHAR* tag)
{
	int count = 0;
	if (xml->cursor)
		for (const auto& node : xml->cursor->children)
			count += node->name == tag;
	return count;
}

int TestXml::GetNumSiblings(FXml* xml) { return xml->cursor && xml->cursor->parent ? (int)xml->cursor->parent->children.size() - 1 : 0; }
int TestXml::GetNumChildren(FXml* xml) { return xml->cursor ? (int)xml->cursor->children.size() : 0; }

bool TestXml::GetLastLocatedNodeTagName(FXml* xml, TCHAR* tag)
{
	if (!xml->cursor)
		return false;
	strcpy(tag, xml->cursor->name.c_str());
	return true;
}

#pragma once
// Reads the mod's XML files for CvXMLLoadUtility, in place of the XML parser inside the game's .exe.
#include "StubInterfaces.h"
#include <map>
#include <memory>
#include <set>

struct XmlNode
{
	std::string name;
	std::string text;
	XmlNode* parent = NULL;
	size_t index = 0;
	std::vector<std::unique_ptr<XmlNode>> children;

	XmlNode* child(const std::string& tag) const;
	XmlNode* sibling(int offset) const;
};

class FXml
{
public:
	std::unique_ptr<XmlNode> document;
	XmlNode* cursor = NULL;
	bool utf8 = false;
};

class TestXml : public StubXml
{
public:
	// Files in later folders win, as with a mod on top of the base game.
	void addFolder(const std::string& folder);

	// Pattern: folder\*.xml
	void enumerateFiles(std::vector<CvString>& result, const char* pattern) const;

	std::set<std::string> missingFiles;

	FXml* CreateFXml(FXmlSchemaCache*) override { return new FXml; }
	void DestroyFXml(FXml*& xml) override { delete xml; xml = NULL; }
	bool LoadXml(FXml* xml, const TCHAR* file) override;
	bool Validate(FXml*, TCHAR*) override { return true; }
	bool LocateNode(FXml* xml, const TCHAR* path) override;
	bool LocateFirstSiblingNodeByTagName(FXml* xml, TCHAR* tag) override;
	bool LocateNextSiblingNodeByTagName(FXml* xml, TCHAR* tag) override;
	bool NextSibling(FXml* xml) override;
	bool PrevSibling(FXml* xml) override;
	bool SetToChild(FXml* xml) override;
	bool SetToChildByTagName(FXml* xml, const TCHAR* tag) override;
	bool SetToParent(FXml* xml) override;
	int GetLastNodeTextSize(FXml* xml) override;
	bool GetLastNodeText(FXml* xml, TCHAR* text) override { return GetLastNodeValue(xml, text); }
	bool GetLastNodeValue(FXml* xml, std::string& value) override;
	bool GetLastNodeValue(FXml* xml, std::wstring& value) override;
	bool GetLastNodeValue(FXml* xml, char* value) override;
	bool GetLastNodeValue(FXml* xml, wchar* value) override;
	bool GetLastNodeValue(FXml* xml, bool* value) override;
	bool GetLastNodeValue(FXml* xml, int* value) override;
	bool GetLastNodeValue(FXml* xml, float* value) override;
	bool GetLastNodeValue(FXml* xml, unsigned int* value) override;
	bool GetLastLocatedNodeType(FXml* xml, TCHAR* type) override;
	int NumOfElementsByTagName(FXml* xml, TCHAR* path) override;
	int NumOfChildrenByTagName(FXml* xml, const TCHAR* tag) override;
	int GetNumSiblings(FXml* xml) override;
	int GetNumChildren(FXml* xml) override;
	bool GetLastLocatedNodeTagName(FXml* xml, TCHAR* tag) override;

private:
	std::map<std::string, std::string> files; // lower case path inside the XML folder -> path on disk
};

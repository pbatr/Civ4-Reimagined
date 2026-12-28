#include "Testing.h"

// Files of the base game that no test needs: neither the mod nor fixtures/xml contains them.
static const std::set<std::string> NOT_NEEDED = {
	"art/civ4artdefines_civilization.xml",
	"art/civ4artdefines_feature.xml",
	"art/civ4artdefines_misc.xml",
	"art/civ4artdefines_terrain.xml",
	"art/civ4rivermodelinfos.xml",
	"basicinfos/civ4basicinfos.xml",
	"interface/civ4camerainfos.xml",
	"interface/civ4slideshowinfos.xml",
	"interface/civ4slideshowrandominfos.xml",
	"interface/civ4spaceshipinfos.xml",
	"interface/civ4throneroomcamerainfos.xml",
	"interface/civ4throneroominfos.xml",
	"interface/civ4throneroomstyleinfos.xml",
	"interface/civ4worldpickerinfos.xml",
	"misc/civ4attachableinfos.xml",
	"misc/civ4cameraoverlayinfos.xml",
	"misc/civ4questinfos.xml",
	"misc/civ4riverinfos.xml",
	"misc/civ4terrainplaneinfos.xml",
	"misc/civ4tutorialinfos.xml",
	"misc/civ4waterplaneinfos.xml",
	"units/civ4animationinfos.xml",
	"units/civ4animationpathinfos.xml",
};

TEST(no_errors_in_the_mods_xml)
{
	for (const std::string& message : TestEngine::messages())
		if (message.find("LoadXML call failed") == std::string::npos)
			failTest(__FILE__, __LINE__, message);
}

TEST(no_xml_file_is_missing)
{
	for (const std::string& file : TestEngine::missingXmlFiles())
		if (NOT_NEEDED.count(file) == 0)
			failTest(__FILE__, __LINE__, file + " doesn't exist");
}

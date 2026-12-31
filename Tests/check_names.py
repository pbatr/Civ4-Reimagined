#!/usr/bin/env python3
"""Checks that the names used in the mod's Python files exist: variables, functions of other files (CityUtil.getX) and
functions of the own class (self.x). Also checks the names from the XML files that Python and the DLL ask for.

A name that doesn't exist only stops the game's Python code once it gets there, for example when the mouse points at a
wounded unit. A name that isn't in the XML files just gives -1, and one of another kind the number of something else.
Also checks that the conditions of the random events always give an answer, and that nobody asks for a building that is
another one for some civilizations.
"""
import ast
import builtins
import pathlib
import re
import sys
import warnings

from check_python import MOD, blank, read, read_cpp

PYTHON_2 = {"unicode", "xrange", "raw_input", "long", "basestring", "reduce", "cmp", "unichr", "file", "reload", "apply",
            "execfile", "buffer", "intern", "coerce", "__file__", "__name__", "WindowsError"}
# Belong to the game itself, not to the DLL.
GAME = {"CyGInterfaceScreen", "CyInterface", "CyTranslator", "CyArtFileMgr", "CyPopup", "CyEngine", "CyAudioGame", "CyCamera",
        "CyUserProfile", "CyGlobeLayerManager", "CyGlobeLayer", "CyFractal", "CyMessageControl", "CyPythonMgr", "CyEventReporter",
        "CyReplayInfo", "CyDiplomacy", "NiTextOut", "NiColorA", "shuffleList", "CvGameText", "CyPopupInfo", "CyStatistics",
        "CyGTabCtrl", "InputTypes", "NotifyCode", "MouseFlags", "true", "false", "getChtLvl", "getClockText", "isAlarmOn",
        "getAlarmHourLeft", "getAlarmMinLeft"}
UNUSED = {"UnitPlotListUtil",  # nobody imports it
          "CvMapGeneratorUtil_safe"}
OTHER = {"configobj"}  # written by others, and complicated
NEVER_CALLED = {("Totestra", "GetIndex")}
# An example for writers of map scripts, that's never called
EXAMPLE = {"regiononeNorthLat", "regiononeSouthLat", "regiononeGrain", "archGrain"}

FIXTURES = pathlib.Path(__file__).resolve().parent / "fixtures/xml"  # files that the mod doesn't replace
NOT_IN_XML = {"NO_IMPROVEMENT"}


KINDS = {"SpecialBuilding": "SPECIALBUILDING_", "World": "WORLDSIZE_"}  # The others are like BuildingClass and BUILDINGCLASS_.


def check_types():
    """Returns the number of checked names and the problems"""
    types, checked, problems = set(NOT_IN_XML), 0, []
    for file in [*(MOD / "Assets/xml").rglob("*.xml"), *FIXTURES.rglob("*.xml")]:
        types |= set(re.findall(r"<Type>\s*(\w+)\s*</Type>", re.sub(r"<!--.*?-->", "", read(file), flags=re.S)))
    for file in sorted([*(MOD / "Source").glob("*.cpp"), *(MOD / "Assets/Python").rglob("*.py"), *(MOD / "PublicMaps").glob("*.py")]):
        comments = r'"(?:\\.|[^"\\\n])*"|/\*.*?\*/|//[^\n]*' if file.suffix == ".cpp" else r"#[^\n]*"
        source = re.sub(comments, lambda m: m[0] if m[0][0] == '"' else blank(m[0]), read(file), flags=re.S)
        for m in re.finditer(r"""\b(?:getInfoTypeForString\(|findInfoTypeNum\([^"'\n]*,)\s*["'](\w+)["']\s*[,)]""", source):
            checked += 1
            if m[1] not in types:
                problems.append(f"{file.relative_to(MOD)}:{source.count(chr(10), 0, m.start()) + 1}: {m[1]} isn't in the XML files")
        for m in re.finditer(r"""\b(?:findInfoTypeNum\(\s*gc\.get(\w+)Info\s*,[^"'\n]*,|get(\w+)Info\(\s*gc\.getInfoTypeForString\()\s*["'](\w+)["']""", source):
            kind = m[1] or m[2]
            if not m[3].startswith(KINDS.get(kind, kind.upper() + "_")):
                problems.append(f"{file.relative_to(MOD)}:{source.count(chr(10), 0, m.start()) + 1}: {m[3]} is used as {kind}")
    return checked, problems


def check_unique_buildings():
    """Python has to ask for the building of a class if some civilizations have their own."""
    civilizations = next((MOD / "Assets/xml").rglob("CIV4CivilizationInfos.xml"))
    buildings = "".join(read(file) for file in (MOD / "Assets/xml").rglob("CIV4BuildingInfos.xml"))
    classes = {building: of for of, building in
               re.findall(r"<BuildingClass>(\w+)</BuildingClass>\s*<Type>(\w+)</Type>", re.sub(r"<!--.*?-->", "", buildings, flags=re.S))}
    own = set(re.findall(r"<BuildingClassType>(\w+)</BuildingClassType>", re.sub(r"<!--.*?-->", "", read(civilizations), flags=re.S)))
    problems = []
    for file in sorted((MOD / "Assets/Python").rglob("*.py")):
        source = re.sub(r"#[^\n]*", "", read(file))
        for m in re.finditer(r"""isHasBuilding\([^\n]*["'](BUILDING_\w+)["']""", source):
            if classes.get(m[1]) in own:
                problems.append(f"{file.relative_to(MOD)}:{source.count(chr(10), 0, m.start()) + 1}: {m[1]} is another building for some civilizations")
    return problems


def always_answers(statements):
    """Whether a function returns a value on every way through these statements"""
    last = statements[-1]
    if isinstance(last, ast.If):
        return always_answers(last.body) and bool(last.orelse) and always_answers(last.orelse)
    return isinstance(last, ast.Return) and last.value is not None


def check_events(modules):
    """The functions that the random events ask for a decision. No answer counts as no, or as anything."""
    checked, problems = 0, []
    module = modules["CvRandomEventInterface"]
    functions = {node.name: node for node in module.tree.body if isinstance(node, ast.FunctionDef)}
    names = set()
    for file in (MOD / "Assets/xml/Events").glob("*.xml"):
        names |= set(re.findall(r"<Python(?:CanDo|CanDoCity|CanDoUnit|ExpireCheck|Help)>\s*(\w+)\s*<", read(file)))
    for name in sorted(names):
        checked += 1
        if name not in functions:
            problems.append(f"{module.file.relative_to(MOD)}: {name} doesn't exist, but a random event uses it")
        elif not always_answers(functions[name].body):
            problems.append(f"{module.file.relative_to(MOD)}:{functions[name].lineno}: {name} doesn't always return an answer")
    return checked, problems


def to_python_3(text):
    """Only so far that Python 3 can read the structure. Keeps the line numbers."""
    text = text.expandtabs(8)
    strings = []

    def hide(m):
        if m[0][0] == "#":
            return ""
        strings.append(m[0])
        return f"\0{len(strings) - 1}\0"

    text = re.sub(r'#[^\n]*|"""(?:\\.|.)*?"""|\'\'\'(?:\\.|.)*?\'\'\'|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', hide, text, flags=re.S)
    text = re.sub(r"\b[uU]([rR]?\0\d+\0)", r"\1", text)
    unpacked = re.findall(r"\bexcept\s+[^:\n]+?,\s*(\([^()]*\))\s*:", text)  # except X, (number, text):
    text = re.sub(r"\bexcept\s+([^:\n]+?)\s*,\s*\([^()]*\)\s*:", r"except \1:", text)
    text += "".join(f"\n{names} = ()" for names in unpacked)
    text = re.sub(r"\bexcept\s*(\([^()]*\)|[\w.]+)\s*,\s*(\w+)\s*:", r"except \1 as \2:", text)
    text = re.sub(r"\braise\s+([\w.]+)\s*,\s*([^\n]+)", r"raise \1(\2)", text)
    text = re.sub(r"^([ \t]*)print ([^\n]*[(\[,])[ \t]*$", r"\1\2", text, flags=re.M)  # goes on in the next line
    text = re.sub(r"^(\s*|[^\n]*[:;]\s*)print\b(?!\s*\()[ \t]*(?:>>[^,\n]*,)?((?:[^\n\\]|\\\n)*?),?[ \t]*$", r"\1print(\2)", text, flags=re.M)
    text = re.sub(r"^(\s*)exec\s+([^\n]+?)(?:\s+in\s+[^\n]+)?$", r"\1exec(\2)", text, flags=re.M)
    text = text.replace("<>", "!=")
    text = re.sub(r"`([^`\n]*)`", r"repr(\1)", text)
    text = re.sub(r"\b0+(\d+)\b(?!\.)", r"\1", text)
    text = re.sub(r"\b(\d+|0[xX][0-9a-fA-F]+)[lL]\b", r"\1", text)
    text = re.sub(r"\b(True|False|None)(\s*,\s*(?:True|False|None))*\s*=(?!=)", lambda m: "unused_ = ", text)
    return re.sub(r"\0(\d+)\0", lambda m: strings[int(m[1])], text)


def stored_names(tree):
    names = set()
    for node in ast.walk(tree):
        if isinstance(node, ast.Name) and isinstance(node.ctx, ast.Store):
            names.add(node.id)
        elif isinstance(node, (ast.FunctionDef, ast.ClassDef)):
            names.add(node.name)
        elif isinstance(node, ast.ExceptHandler) and node.name:
            names.add(node.name)
        elif isinstance(node, (ast.Import, ast.ImportFrom)):
            names |= {(alias.asname or alias.name).split(".")[0] for alias in node.names}
        elif isinstance(node, ast.arg):
            names.add(node.arg)
    return names


class Module:
    def __init__(self, file, tree):
        self.file, self.tree = file, tree
        self.names, self.stars, self.imports, self.classes = set(), [], {}, {}
        for node in tree.body:
            self.add(node)
        for node in ast.walk(tree):
            if isinstance(node, ast.Global):
                self.names |= set(node.names)
            elif isinstance(node, ast.ClassDef):
                self.classes[node.name] = node
            elif isinstance(node, ast.ImportFrom) and node.names[0].name == "*":
                self.stars.append(node.module)
            elif isinstance(node, ast.Import):
                for alias in node.names:
                    if "." not in alias.name:
                        self.imports[alias.asname or alias.name] = alias.name

    def add(self, node):
        if isinstance(node, (ast.FunctionDef, ast.ClassDef)):
            self.names.add(node.name)
        elif isinstance(node, (ast.If, ast.For, ast.While, ast.Try, ast.With)):
            self.names |= stored_names(node)
        else:
            self.names |= stored_names(node)


def load_modules():
    """name -> Module, and the files that can't be read"""
    modules, problems = {}, []
    for file in sorted([*(MOD / "Assets/Python").rglob("*.py"), *(MOD / "PublicMaps").glob("*.py")]):
        if file.stem in UNUSED | OTHER:
            continue
        try:
            modules[file.stem] = Module(file, ast.parse(to_python_3(read(file) + "\n")))
        except SyntaxError as error:
            problems.append(f"{file.relative_to(MOD)}:{error.lineno}: can't be read: {error.msg}")
    return modules, problems


def main():
    warnings.simplefilter("ignore")
    modules, problems = load_modules()
    checked = 0

    published = set(GAME)
    for file in (MOD / "Source").glob("*.cpp"):
        source = read_cpp(file)
        if "python::" in source:
            published |= set(re.findall(r'"(\w+)"', source))

    def all_names(name, seen=()):
        """Names of a file and what it gets by "from x import *"; whether all of them are known"""
        if name == "CvPythonExtensions":
            return published, True
        if name not in modules:
            return set(), False
        names, known = set(modules[name].names), True
        for star in modules[name].stars:
            if star not in seen:
                more, complete = all_names(star, (*seen, name))
                names |= more
                known &= complete
        return names, known

    def members(module, cls, seen=()):
        """Names of a class with its base classes, or None if a base class isn't known"""
        found = stored_names(cls)
        for node in ast.walk(cls):
            if isinstance(node, ast.Attribute) and isinstance(node.ctx, ast.Store):
                found.add(node.attr)
        for base in cls.bases:
            if isinstance(base, ast.Name) and (base.id == "object" or base.id in seen):
                continue
            elif isinstance(base, ast.Name) and base.id in module.classes:
                owner, name = module, base.id
            elif isinstance(base, ast.Attribute) and isinstance(base.value, ast.Name) and modules.get(module.imports.get(base.value.id)):
                owner, name = modules[module.imports[base.value.id]], base.attr
            else:
                return None
            if name not in owner.classes:
                return None
            more = members(owner, owner.classes[name], (*seen, cls.name))
            if more is None:
                return None
            found |= more
        if not seen:  # a subclass can add what the class needs, itself or from its other base classes
            for other in module.classes.values():
                if any(isinstance(base, ast.Name) and base.id == cls.name for base in other.bases):
                    found |= members(module, other, (cls.name,)) or stored_names(other)
        return found

    set_from_outside = {node.attr for module in modules.values() for node in ast.walk(module.tree)
                        if isinstance(node, ast.Attribute) and isinstance(node.ctx, ast.Store)
                        and not (isinstance(node.value, ast.Name) and node.value.id == "self")}
    for name, module in modules.items():
        names, complete = all_names(name)
        known = names | PYTHON_2 | EXAMPLE | set(dir(builtins))
        where = module.file.relative_to(MOD)

        def visit(node, local, own):
            nonlocal checked
            for child in ast.iter_child_nodes(node):
                if isinstance(child, (ast.FunctionDef, ast.Lambda)):
                    visit(child, local | stored_names(child), own)
                elif isinstance(child, ast.ClassDef):
                    visit(child, local | stored_names(child), members(module, child))
                else:
                    if isinstance(child, ast.Name) and isinstance(child.ctx, ast.Load):
                        checked += 1
                        if child.id not in local and child.id not in known and complete:
                            problems.append(f"{where}:{child.lineno}: {child.id} doesn't exist")
                    elif isinstance(child, ast.Attribute) and isinstance(child.ctx, ast.Load) and isinstance(child.value, ast.Name):
                        owner = child.value.id
                        if owner == "self" and own is not None:
                            checked += 1
                            if (child.attr not in own | set_from_outside and (name, child.attr) not in NEVER_CALLED
                                    and not child.attr.startswith("__")):
                                problems.append(f"{where}:{child.lineno}: self.{child.attr} doesn't exist")
                        elif owner not in local and module.imports.get(owner) in modules:
                            checked += 1
                            theirs, all_known = all_names(module.imports[owner])
                            if all_known and child.attr not in theirs | set_from_outside and not child.attr.startswith("__"):
                                problems.append(f"{where}:{child.lineno}: {owner}.{child.attr} doesn't exist")
                    visit(child, local, own)

        visit(module.tree, set(), None)

    checked_types, wrong_types = check_types()
    problems += wrong_types
    problems += check_unique_buildings()
    checked_events, wrong_events = check_events(modules)
    problems += wrong_events
    for problem in problems:
        print(problem)
    print(f"{checked} names in Python files and {checked_types} names of the XML files and {checked_events} functions of random events checked, {len(problems)} problems")
    return len(problems) > 0


if __name__ == "__main__":
    sys.exit(main())

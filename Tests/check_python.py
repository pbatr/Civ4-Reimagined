#!/usr/bin/env python3
"""Checks that the mod's Python files only call functions that the DLL publishes, with the right number of arguments, and
that the Python functions of the random events exist.

A wrong call stops the screen or event that makes it, but only once the game gets there. Only checks calls where the type
of the object is clear, such as gc.getPlayer(iPlayer).getCity(iCity) or pPlayer = gc.getPlayer(iPlayer).

Two more mistakes don't stop anything, but give wrong results: comparing an object such as a CyTeam with a number, and using
positions in a list as numbers of cities, units or groups, which leaves out some as soon as others are gone.
"""
import bisect
import pathlib
import re
import sys

from check_texts import MOD, split_arguments

NAME = r"[A-Za-z_]\w*"
START_TYPES = {"gc": "CyGlobalContext", "CyGlobalContext()": "CyGlobalContext", "CyMap()": "CyMap", "CyGame()": "CyGame",
               "CyGameTextMgr()": "CyGameTextMgr", "CyArtFileMgr()": "CyArtFileMgr", "CyMessageControl()": "CyMessageControl",
               "ArtFileMgr": "CyArtFileMgr"}
# Belong to other DLLs. The mod's Python files ask BugDll.isPresent() or hasNetMessage() before they call them, or it is in a
# part of the BUG mod that is switched off without such a DLL.
OTHER_DLL = {"isBull", "getBullApiVersion", "getBullName", "getBullVersion", "setIsBug", "addReminder", "isCancelable",
             "turnsToCancel", "saveGame", "canRegenerateMap", "regenerateMap", "takeJPEGScreenShot"}


def read(file):
    return file.read_bytes().decode("cp1252", errors="replace").replace("\r\n", "\n").replace("\r", "\n")


def blank(text):
    return re.sub(r"[^\n]", " ", text)


def read_cpp(file):
    """Without comments"""
    return re.sub(r'"(?:\\.|[^"\\\n])*"|/\*.*?\*/|//[^\n]*', lambda m: m[0] if m[0][0] == '"' else " ", read(file), flags=re.S)


def load_methods():
    """(class, method) -> set of (number of parameters, returned class), from the DLL's header files"""
    methods = {}
    for file in (MOD / "Source").glob("*.h"):
        source = read_cpp(file)
        starts = [(m.start(), m[1]) for m in re.finditer(r"^\s*class\s+(?:DllExport\s+)?(\w+)[^;{]*\{", source, flags=re.M)]
        for m in re.finditer(r"([\w:<>]+)\s*([*&]?)\s*\b(\w+)\s*\(([^()]*(?:\([^()]*\)[^()]*)*)\)\s*(?:const)?\s*[;{]", source):
            position = bisect.bisect(starts, (m.start(),)) - 1
            if position < 0:
                continue
            parameters = m[4].strip()
            count = 0 if parameters in ("", "void") else len(split_arguments(parameters + ")"))
            methods.setdefault((starts[position][1], m[3]), set()).add((count, m[1]))
    return methods


def load_published():
    """class -> {name in Python: (number of parameters or None, returned class)}, and class -> base classes"""
    methods = load_methods()
    published, bases, problems = {}, {}, []

    def add(owner, text):
        for m in re.finditer(r"\.\s*(def|def_readwrite|def_readonly|staticmethod)\s*\(\s*\"(\w+)\"\s*(?:,\s*&\s*(\w+)\s*::\s*(\w+))?", text):
            signatures = methods.get((m[3], m[4]), set()) if m[1] == "def" else set()
            known = next(iter(signatures)) if len(signatures) == 1 else (None, None)
            if m[2] in published[owner]:  # Published several times, with different parameters
                known = (None, known[1])
            published[owner][m[2]] = known
            if m[4] and m[4] not in (m[2], "py" + m[2][0].upper() + m[2][1:]) and (m[3], m[2]) in methods:
                problems.append(f"{m[2]} is published as {m[3]}::{m[4]}, not as {m[3]}::{m[2]}")
            if m[4] and m[3] not in (owner, *bases.get(owner, [])):
                problems.append(f"{m[2]} is published for {owner}, but belongs to {m[3]}")

    for file in (MOD / "Source").glob("*.cpp"):
        source = read_cpp(file)
        for m in re.finditer(r"python::class_<\s*(\w+)\s*(?:,\s*python::bases<([^>]*)>)?[^>]*>\s*(?:\(\s*\"\w+\"|&\s*x\s*\))", source):
            published.setdefault(m[1], {})
            if m[2]:
                bases[m[1]] = [base.strip() for base in m[2].split(",")]
            end = source.find("python::class_<", m.end())
            add(m[1], source[m.end():end if end >= 0 else len(source)])
    return published, bases, problems


def find_function(published, bases, owner, name):
    if name in published.get(owner, {}):
        return published[owner][name]
    for base in bases.get(owner, []):
        found = find_function(published, bases, base, name)
        if found:
            return found
    return None


def end_of_call(code, position):
    """position: behind the opening bracket"""
    depth = 1
    while depth and position < len(code):
        depth += (code[position] in "([{") - (code[position] in ")]}")
        position += 1
    return position


class Checker:
    def __init__(self):
        self.published, self.bases, problems = load_published()
        self.checked = 0
        self.returned = {}  # (module, function) -> class of the object that a Python function returns
        self.problems = {("Source", 0, problem) for problem in problems}

    def follow(self, code, position, owner, where):
        """Follows .function(...).function(...) from position. Returns the type of the result, or None if unclear."""
        while owner:
            call = re.compile(rf"\s*\.\s*({NAME})\s*(\(?)").match(code, position)
            if not call:
                return owner if not re.compile(r"\s*[\[(]").match(code, position) else None
            function = find_function(self.published, self.bases, owner, call[1])
            self.checked += 1
            if not function:
                if call[1] not in OTHER_DLL and not call[1].startswith("__"):
                    self.problems.add((*where(call.start(1)), f"{owner} has no {call[1]}"))
                return None
            if not call[2]:
                return None
            arguments = split_arguments(code[call.end():call.end() + 5000])
            count = 0 if arguments == [""] else len([a for a in arguments if a])
            if function[0] is not None and function[0] != count and not any(a.startswith("*") for a in arguments):
                self.problems.add((*where(call.start(1)), f"{owner}.{call[1]} needs {function[0]} arguments, not {count}"))
            position = end_of_call(code, call.end())
            owner = function[1] if function[1] in self.published else None
        return None

    def check_file(self, file):
        # Blank out comments and the contents of texts, but keep the line numbers.
        code = re.sub(r'"""(?:.|\n)*?"""|\'\'\'(?:.|\n)*?\'\'\'|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|#[^\n]*',
                      lambda m: blank(m[0]) if m[0][0] == "#" else m[0][0] + blank(m[0][1:-1]) + m[0][0], read(file))
        code = code.replace("\\\n", " \n")

        def where(position):
            return str(file.relative_to(MOD)), code.count("\n", 0, position) + 1

        borders = [0, *(m.start() for m in re.finditer(r"^[ \t]*def\s", code, flags=re.M)), len(code)]
        for start, end in zip(borders, borders[1:]):
            # Variables of this function. One that gets values of several types counts as unclear.
            types = {}
            for m in re.finditer(rf"(?<![\w.])({NAME})\s*=(?!=)\s*(?=({NAME}(?:\(\))?))", code[start:end]):
                types.setdefault(m[1], []).append(start + m.end())
            for m in re.finditer(rf"\bfor\s+([\w\s,()]+?)\s+in\b|\bdef\s+\w+\s*\(([^)]*)\)", code[start:end]):
                for name in re.findall(NAME, m[1] or m[2] or ""):
                    types.setdefault(name, []).append(None)
            known = {}

            def type_at(position):
                call = re.compile(rf"(?:({NAME})\s*\.\s*)?({NAME})\s*\(").match(code, position)
                if call and (call[1] or file.stem, call[2]) in self.returned:
                    return self.returned[call[1] or file.stem, call[2]], end_of_call(code, call.end())
                m = re.compile(rf"({NAME})(\(\))?").match(code, position)
                if not m:
                    return None, position
                return START_TYPES.get(m[0]) or (None if m[2] else known.get(m[1])), m.end()

            for _ in range(3):
                for name, values in types.items():
                    found = set()
                    for value in values:
                        owner, after = type_at(value) if value is not None else (None, 0)
                        found.add(self.quiet_follow(code, after, owner) if owner else None)
                    if len(found) == 1 and None not in found and name not in START_TYPES:
                        known[name] = found.pop()
            def type_of(position):
                owner, after = type_at(position)
                return self.quiet_follow(code, after, owner) if owner else None

            function = re.compile(rf"def\s+({NAME})").match(code, start)
            if function:
                results = [(start + m.start(1), m[1].strip()) for m in re.finditer(r"\breturn\b[ \t]*([^\n]*)", code[start:end])]
                results = {None if re.search(r"\b(and|or|if)\b", text) or len(split_arguments(text + ")")) > 1 else type_of(position)
                           for position, text in results if text != "None"}
                if len(results) == 1 and None not in results:
                    self.returned[file.stem, function[1]] = results.pop()

            for m in re.finditer(rf"(?<![\w.]){NAME}\b(?=\s*[.(])", code[start:end]):
                owner, after = type_at(start + m.start())
                if owner:
                    self.follow(code, after, owner, where)
            for m in re.finditer(rf"(?:(?<![\w.])({NAME})\s*)?[=!]=\s*(?=({NAME})\b)", code[start:end]):
                owner = known.get(m[1]) or type_of(start + m.end())
                if owner and "None" not in (m[1], m[2]):
                    self.problems.add((*where(start + m.start()), f"compares a {owner} instead of its number"))
            positions = set(re.findall(rf"\bfor\s+({NAME})\s+in\s+x?range\b", code[start:end]))
            for m in re.finditer(rf"\.\s*(getCity|getUnit|getSelectionGroup)\s*\(\s*({NAME})\s*\)", code[start:end]):
                line = code.rfind("\n", 0, start + m.start()) + 1
                for name in re.finditer(rf"(?<![\w.]){NAME}", code[line:start + m.start()]):
                    if m[2] in positions and self.quiet_follow(code[:start + m.start()] + " ", *reversed(type_at(line + name.start()))) == "CyPlayer":
                        self.problems.add((*where(start + m.start()), f"{m[1]} needs a number, not a position in a list"))

    def quiet_follow(self, code, position, owner):
        before = self.checked, set(self.problems)
        result = self.follow(code, position, owner, lambda _: ("", 0))
        self.checked, self.problems = before
        return result


def check_events():
    """Finds events whose XML names a Python function that doesn't exist."""
    functions = set(re.findall(r"^def\s+(\w+)", read(MOD / "Assets/Python/EntryPoints/CvRandomEventInterface.py"), flags=re.M))
    # The BUG mod adds functions of other files
    for file in (MOD / "Assets/Config").glob("*.xml"):
        functions.update(re.findall(r'<export function="(\w+)" to="CvRandomEventInterface"', read(file)))
    for name in ("CIV4EventInfos.xml", "CIV4EventTriggerInfos.xml"):
        xml = re.sub(r"<!--.*?-->", lambda m: blank(m[0]), read(MOD / "Assets/xml/Events" / name), flags=re.S)
        for m in re.finditer(r"<Python\w*>\s*(\w+)\s*</", xml):
            if m[1] not in functions:
                yield name, xml.count("\n", 0, m.start()) + 1, f"CvRandomEventInterface.py has no {m[1]}"


def main():
    checker = Checker()
    checker.problems.update(check_events())
    files = sorted((MOD / "Assets/Python").rglob("*.py"))
    for _ in range(2):  # The second time, the results of all Python functions are known.
        checker.checked = 0
        for file in files:
            checker.check_file(file)
    for file, line, problem in sorted(checker.problems):
        print(f"{file}:{line}: {problem}")
    print(f"{checker.checked} calls from Python to the DLL checked, {len(checker.problems)} wrong")
    return bool(checker.problems) or checker.checked < 1000


if __name__ == "__main__":
    sys.exit(main())

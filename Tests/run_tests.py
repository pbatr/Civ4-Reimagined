#!/usr/bin/env python3
"""Builds the DLL's sources together with the tests in this folder and runs them.

Usage: python3 Tests/run_tests.py [--sanitize] [only run tests whose name contains this]

--sanitize also stops at memory errors such as reading past the end of an array.

Needs clang++ (on a Mac: xcode-select --install), but neither the game nor Windows.
"""
import concurrent.futures
import os
import pathlib
import subprocess
import sys

TESTS = pathlib.Path(__file__).resolve().parent
MOD = TESTS.parent / "Civ4 Reimagined"
SANITIZE = ["-fsanitize=address"] if "--sanitize" in sys.argv else []
BUILD = TESTS / "build" / ("sanitize" if SANITIZE else "normal")

# Not built: the glue code that publishes the DLL's classes to Python
SKIPPED = {"CvDLLPython.cpp", "CvTextScreens.cpp"}

FLAGS = [
    # Accept what Visual C++ accepts
    "-std=c++20", "-fms-extensions", "-fms-compatibility", "-fms-compatibility-version=19.40", "-fgnuc-version=4.2.1",
    "-fdelayed-template-parsing", "-fsigned-char", "-ffp-contract=off", "-Wno-everything", "-Werror=non-pod-varargs", "-ferror-limit=0",
    "-O0", "-g", "-DNDEBUG", "-DFINAL_RELEASE", "-DLOG_AI", "-DCVGAMECOREDLL_EXPORTS", "-D_USRDLL",
    f"-I{TESTS}", f"-I{TESTS / 'engine'}", f"-I{TESTS / 'stubs'}", f"-I{TESTS / 'compat/posix'}", f"-I{TESTS / 'compat'}",
    f"-I{BUILD / 'source'}", "-include", str(TESTS / "stubs/prelude.h"), *SANITIZE,
]


def convert_sources():
    """clang only reads UTF-8, but the DLL's sources are Windows-1252."""
    folder = BUILD / "source"
    folder.mkdir(parents=True, exist_ok=True)
    names = set()
    for path in sorted((MOD / "Source").iterdir()):
        if path.suffix not in (".cpp", ".h", ".inl"):
            continue
        names.add(path.name)
        text = path.read_bytes().decode("cp1252", errors="replace").encode("utf-8")
        target = folder / path.name
        if not target.exists() or target.read_bytes() != text:
            target.write_bytes(text)
    for old in folder.iterdir():
        if old.name not in names:
            old.unlink()
    python_glue = {n for n in names if n.startswith("Cy") and "Interface" in n}
    return [folder / n for n in sorted(names - SKIPPED - python_glue) if n.endswith(".cpp")]


def is_current(obj, dep):
    """dep is the list of files that the compiler read when it last made obj."""
    if not obj.exists() or not dep.exists():
        return False
    files = dep.read_text().replace("\\\n", " ").split(": ", 1)[1].replace("\\ ", "\0").split()
    made = obj.stat().st_mtime
    try:
        return all(os.stat(f.replace("\0", " ")).st_mtime <= made for f in files + [__file__])
    except FileNotFoundError:
        return False


def compile_file(source):
    obj = BUILD / "objects" / (source.name + ".o")
    dep = obj.with_suffix(".d")
    if not is_current(obj, dep):
        result = subprocess.run(["clang++", *FLAGS, "-MMD", "-MF", dep, "-c", source, "-o", obj], capture_output=True, text=True)
        if result.returncode != 0:
            obj.unlink(missing_ok=True)
            return obj, result.stderr
    return obj, ""


def main():
    sources = convert_sources()
    for folder in ("", "engine", "compat/posix", "compat/fastar"):
        sources += sorted((TESTS / folder).glob("*.cpp"))
    (BUILD / "objects").mkdir(exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(max(1, (os.cpu_count() or 2) - 1)) as pool:
        results = list(pool.map(compile_file, sources))
    errors = [error for _, error in results if error]
    if errors:
        print("\n".join(errors))
        return f"{len(errors)} files don't compile"
    program = BUILD / "tests"
    objects = [obj for obj, _ in results]
    if not program.exists() or any(obj.stat().st_mtime > program.stat().st_mtime for obj in objects):
        link = subprocess.run(["clang++", *SANITIZE, *objects, "-o", program])
        if link.returncode != 0:
            return "Linking failed"
    only = [arg for arg in sys.argv[1:] if arg != "--sanitize"]
    return subprocess.run([program, TESTS / "fixtures/xml", MOD / "Assets/XML", *only]).returncode


if __name__ == "__main__":
    sys.exit(main())

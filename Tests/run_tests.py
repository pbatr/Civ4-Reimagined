#!/usr/bin/env python3
"""Builds the DLL's sources together with the tests in this folder and runs them.

Usage: python3 Tests/run_tests.py [--sanitize | --coverage | --fast] [--part=1/4] [only run tests whose name contains this]

--sanitize also stops at memory errors, such as using something that was already deleted, and reports calculations with
undefined results, such as a number that gets too big.
--coverage also writes Tests/build/coverage/report, which shows how often each line of the DLL ran.
The DLL's own checks (FAssert) are on. If one fails, so does the test, unless it's in known_checks.txt.
--fast lets the compiler optimize, which helps with long simulations.
--part=1/4 only runs every fourth test, so that several computers can share the work.

Runs on Linux and Mac. Needs clang++ (on a Mac: xcode-select --install), but not the game.
"""
import concurrent.futures
import os
import pathlib
import re
import subprocess
import sys

import check_calls
import check_names
import check_python
import check_strategies
import check_texts

TESTS = pathlib.Path(__file__).resolve().parent
MOD = TESTS.parent / "Civ4 Reimagined"
OPTIMIZED = ["-fno-optimize-sibling-calls"]  # MemoryStream::compare needs to know who called
# The game crashes when it divides by zero, but ARM processors just return 0.
NO_DIVISION_BY_ZERO = ["-fsanitize=integer-divide-by-zero", "-fno-sanitize-recover=integer-divide-by-zero"]
MODES = {
    "normal": NO_DIVISION_BY_ZERO,
    "sanitize": ["-O1", "-fno-omit-frame-pointer", *OPTIMIZED,
                 "-fsanitize=address,bounds,signed-integer-overflow,integer-divide-by-zero,shift-exponent,float-cast-overflow,return",
                 f"-fsanitize-ignorelist={TESTS / 'no_sanitize.txt'}"],
    "fast": ["-O2", *OPTIMIZED, *NO_DIVISION_BY_ZERO],
    "coverage": ["-fprofile-instr-generate", "-fcoverage-mapping", *NO_DIVISION_BY_ZERO],
}
MODE = next((mode for mode in MODES if f"--{mode}" in sys.argv), "normal")
COMPUTER, COMPUTERS = next((map(int, arg.removeprefix("--part=").split("/")) for arg in sys.argv if arg.startswith("--part=")), (1, 1))
BUILD = TESTS / "build" / MODE

# Not built: the glue code that publishes the DLL's classes to Python
SKIPPED = {"CvDLLPython.cpp", "CvTextScreens.cpp"}

# Warnings that found real mistakes in the past, such as a + b > 0 ? 1 : 0 without parentheses, or x += x += 5
MISTAKES = [f"-Werror={name}" for name in [
    "non-pod-varargs", "parentheses", "constant-logical-operand", "unsequenced", "uninitialized", "sometimes-uninitialized",
    "int-in-bool-context", "tautological-overlap-compare", "empty-body", "return-type", "infinite-recursion", "division-by-zero",
    "array-bounds", "sizeof-pointer-memaccess", "mismatched-new-delete", "nonnull", "for-loop-analysis",
]] + ["-Wno-logical-op-parentheses", "-Wno-bitwise-op-parentheses", "-Wno-parentheses-equality"]

FLAGS = [
    # Accept what Visual C++ accepts
    "-std=gnu++20", "-fms-extensions", "-fms-compatibility", "-fms-compatibility-version=19.40", "-fgnuc-version=4.2.1",
    "-fdelayed-template-parsing", "-fsigned-char", "-ffp-contract=off", "-Wno-everything", "-ferror-limit=0", *MISTAKES,
    "-O0", "-g", "-DNDEBUG", "-DFASSERT_ENABLE", "-DFINAL_RELEASE", "-DLOG_AI", "-DLOG_COMBAT_OUTCOMES", "-DCVGAMECOREDLL_EXPORTS", "-D_USRDLL",
    f"-I{TESTS}", f"-I{TESTS / 'engine'}", f"-I{TESTS / 'stubs'}", f"-I{TESTS / 'compat/posix'}", f"-I{TESTS / 'compat'}",
    f"-I{BUILD / 'source'}", "-include", str(TESTS / "stubs/prelude.h"), *MODES[MODE],
]


def convert_sources():
    """Copies the DLL's sources to where clang can read them.

    clang needs UTF-8 instead of Windows-1252, and on Linux the exact upper and lower case of included files.
    """
    folder = BUILD / "source"
    folder.mkdir(parents=True, exist_ok=True)
    names = {p.name for p in (MOD / "Source").iterdir() if p.suffix in (".cpp", ".h", ".inl")}
    real_names = {name.lower(): name for name in names}

    def fix_include(match):
        name = match[2].removeprefix(".\\")
        return match[1] + real_names.get(name.lower(), name)

    for name in names:
        text = (MOD / "Source" / name).read_bytes().decode("cp1252", errors="replace")
        text = re.sub(r'(#\s*include\s*")([^"]+)', fix_include, text).encode("utf-8")
        target = folder / name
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


def write_coverage_report(program):
    tool = ["xcrun"] if sys.platform == "darwin" else []
    data = BUILD / "tests.profdata"
    subprocess.run([*tool, "llvm-profdata", "merge", "-sparse", *BUILD.glob("*.profraw"), "-o", data], check=True)
    options = [program, f"-instr-profile={data}", BUILD / "source"]
    subprocess.run([*tool, "llvm-cov", "show", *options, f"-output-dir={BUILD / 'report'}"], check=True)
    subprocess.run([*tool, "llvm-cov", "report", *options], check=True)


def run_program(program, only):
    """Runs the tests in several programs at the same time. Returns whether all of them passed."""
    for old in BUILD.glob("*.profraw"):
        old.unlink()
    parts = 1 if only else min(4, os.cpu_count() or 1)

    def run(part):
        # The mod's data stays in memory until the program ends, which isn't a leak worth reporting.
        env = {**os.environ, "ASAN_OPTIONS": "detect_leaks=0:alloc_dealloc_mismatch=1", "UBSAN_OPTIONS": "halt_on_error=1:print_stacktrace=1",
               "LLVM_PROFILE_FILE": str(BUILD / f"tests{part}.profraw"), "PART": f"{(part - 1) * COMPUTERS + COMPUTER} of {parts * COMPUTERS}"}
        return subprocess.run([program, TESTS / "fixtures/xml", MOD / "Assets/xml", *only], env=env,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")

    passed = True
    with concurrent.futures.ThreadPoolExecutor(parts) as pool:
        for result in pool.map(run, range(1, parts + 1)):
            print(result.stdout, flush=True)
            if result.returncode != 0:
                print(f"The tests above failed (exit code {result.returncode})")
                passed = False
    return passed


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
        link = subprocess.run(["clang++", *MODES[MODE], *objects, "-o", program])
        if link.returncode != 0:
            return "Linking failed"
    only = [arg for arg in sys.argv[1:] if not arg.startswith("--")]
    wrong_checks = not only and any([check_texts.main(), check_python.main(), check_names.main(), check_calls.main(), check_strategies.main()])
    passed = run_program(program, only)
    if MODE == "coverage":
        write_coverage_report(program)
    return not passed or wrong_checks


if __name__ == "__main__":
    sys.exit(main())

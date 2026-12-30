#!/usr/bin/env python3
"""Checks that the AI's plans aren't mixed up. AI_STRATEGY_... and AI_VICTORY_... are numbers of two different lists,
so AI_isDoStrategy(AI_VICTORY_CONQUEST3) compiles, but asks about AI_STRATEGY_FINAL_WAR."""
import re
import sys
from pathlib import Path

SOURCE = Path(__file__).resolve().parent.parent / "Civ4 Reimagined/Source"
CALL = re.compile(r"AI_is(?:AnyMember)?Do(Victory)?Strategy(?:Level\d)?\s*\(([^()]*)\)")


def main():
    calls = wrong = 0
    for path in sorted(SOURCE.glob("*.cpp")):
        for number, line in enumerate(path.read_text(encoding="latin1").splitlines(), 1):
            for call in CALL.finditer(line.split("//")[0]):
                calls += 1
                if ("AI_STRATEGY_" if call[1] else "AI_VICTORY_") in call[2]:
                    wrong += 1
                    print(f"{path.name}:{number}: {call[0]} asks about a number of the other list")
    print(f"{calls} questions about the AI's plans checked, {wrong} wrong")
    return wrong > 0


if __name__ == "__main__":
    sys.exit(main())

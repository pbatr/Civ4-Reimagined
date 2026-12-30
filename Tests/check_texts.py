#!/usr/bin/env python3
"""Checks that getText(...) in C++ and Python gets a value for every placeholder of the text, such as %s1_CityName or %d2.

A missing value shows garbage or crashes the game. Only knows the mod's texts, not those of the base game.
Also checks that no text exists twice with different contents, because the game only shows one of them.
"""
import pathlib
import re
import sys

MOD = pathlib.Path(__file__).resolve().parent.parent / "Civ4 Reimagined"


def load_texts():
    """tag -> highest number of a placeholder, in any language; and the tags that exist twice with different contents"""
    texts, contents, contradicting = {}, {}, []
    for file in sorted((MOD / "Assets/xml/Text").glob("*.xml"), key=lambda f: f.name.lower()):
        xml = re.sub(r"<!--.*?-->", "", file.read_bytes().decode("cp1252", errors="replace"), flags=re.S)
        for entry in re.findall(r"<TEXT>(.*?)</TEXT>", xml, flags=re.S):
            tag = re.search(r"<Tag>\s*(.*?)\s*</Tag>", entry, flags=re.S)
            if tag:
                texts[tag[1]] = max([int(n) for n in re.findall(r"(?<!%)%[sdDFc](\d+)", entry)], default=0)
                if contents.setdefault(tag[1], "".join(entry.split())) != "".join(entry.split()):
                    contradicting.append(f"{file.name}: {tag[1]} exists twice with different contents")
    return texts, contradicting


def split_arguments(source):
    """Splits the text after an opening bracket at the commas, up to the closing bracket."""
    arguments, depth, start = [], 0, 0
    for match in re.finditer(r'"(?:\\.|[^"\\])*"|[(){}\[\],]', source):
        char = match[0]
        if char in "([{":
            depth += 1
        elif char == "," and depth == 0 or char in ")]}":
            if depth == 0:
                arguments.append(source[start:match.start()].strip())
                start = match.end()
                if char != ",":
                    break
            else:
                depth -= 1
    return arguments


def main():
    texts, problems = load_texts()
    checked = 0
    for file in sorted((MOD / "Source").glob("*.cpp")):
        source = file.read_bytes().decode("cp1252", errors="replace")
        # Blank out comments, but keep the line numbers.
        source = re.sub(r'"(?:\\.|[^"\\\n])*"|/\*.*?\*/|//[^\n]*',
                        lambda m: m[0] if m[0][0] == '"' else re.sub(r"[^\n]", " ", m[0]), source, flags=re.S)
        for call in re.finditer(r"\bgetText\(", source):
            tag, *values = split_arguments(source[call.end():call.end() + 5000]) or [""]
            tag = re.fullmatch(r'L?"(\w+)"', tag)
            if not tag or tag[1] not in texts:
                continue
            checked += 1
            # TEXT_COLOR(...) stands for four values.
            count = len(values) + 3 * sum(value.startswith("TEXT_COLOR(") for value in values)
            if texts[tag[1]] > count:
                line = source.count("\n", 0, call.start()) + 1
                problems.append(f"{file.name}:{line}: {tag[1]} needs {texts[tag[1]]} values, but only gets {count}")
    for file in sorted((MOD / "Assets/Python").rglob("*.py")):
        source = file.read_bytes().decode("cp1252", errors="replace")
        source = re.sub(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|#[^\n]*', lambda m: "" if m[0][0] == "#" else m[0], source)
        for call in re.finditer(r"""getText\(\s*["'](\w+)["']\s*,\s*\(""", source):
            if call[1] not in texts:
                continue
            checked += 1
            count = len([value for value in split_arguments(source[call.end():call.end() + 5000]) if value])
            if texts[call[1]] > count:
                line = source.count("\n", 0, call.start()) + 1
                problems.append(f"{file.name}:{line}: {call[1]} needs {texts[call[1]]} values, but only gets {count}")
    print("\n".join(problems + [f"{checked} uses of texts checked, {len(problems)} problems"]))
    return len(problems) > 0 or checked == 0


if __name__ == "__main__":
    sys.exit(main())

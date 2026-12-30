#!/usr/bin/env python3
"""Checks that functions of the mod's Python files get the right number of values from other Python functions.

Only checks calls where the function is clear: function(), File.function(), self.function() and Class().
Also checks that texts like "%s has %d" get the right number of values.
"""
import ast
import re
import sys
import warnings

from check_names import MOD, load_modules, stored_names


def functions(body):
    """name -> functions with it, also those in "if" and "try" """
    result = {}
    for node in body:
        if isinstance(node, ast.FunctionDef):
            result.setdefault(node.name, []).append(node)
        elif isinstance(node, (ast.If, ast.Try)):
            for part in (node.body, node.orelse, *[handler.body for handler in getattr(node, "handlers", [])]):
                for name, found in functions(part).items():
                    result.setdefault(name, []).extend(found)
    return result


def plain_text(node):
    if isinstance(node, ast.Constant) and isinstance(node.value, str):
        return node.value
    if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Add):
        parts = plain_text(node.left), plain_text(node.right)
        return None if None in parts else "".join(parts)
    return None


def check_formats(module):
    checked, problems = 0, []
    for node in ast.walk(module.tree):
        text = plain_text(node.left) if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Mod) else None
        if text is None or "%(" in text:
            continue
        gaps = [gap for gap in re.findall(r"%[#0\- +]*(\*|\d+)?(?:\.(\*|\d+))?[hlL]?(.)", text) if gap[2] != "%"]
        wanted = len(gaps) + sum(gap[:2].count("*") for gap in gaps)
        checked += 1
        if isinstance(node.right, ast.Tuple):
            count = len(node.right.elts)
        elif wanted == 0 or isinstance(node.right, (ast.Constant, ast.BinOp)):
            count = 1
        else: # may be a tuple
            continue
        if count != wanted:
            problems.append(f"{module.file.relative_to(MOD)}:{node.lineno}: {text[:60]!r} needs {wanted} values, but gets {count}")
    return checked, problems


class Calls:
    def __init__(self):
        self.modules, self.problems = load_modules()
        self.checked = 0
        self.functions = {name: functions(module.tree.body) for name, module in self.modules.items()}
        self.members = {id(cls): functions(cls.body) for module in self.modules.values() for cls in module.classes.values()}
        self.imported = {}
        for name, module in self.modules.items():
            for node in ast.walk(module.tree):
                if isinstance(node, ast.ImportFrom):
                    self.imported.update({(name, alias.asname or alias.name): (alias.name, node.module) for alias in node.names})

    def find(self, name, module, seen=()):
        """The functions with this name, or the class and its module"""
        if module not in self.modules or module in seen:
            return None, None
        if name in self.functions[module]:
            return self.functions[module][name], None
        if name in self.modules[module].classes:
            return self.modules[module].classes[name], module
        if (module, name) in self.imported:
            return self.find(*self.imported[module, name], (*seen, module))
        for star in self.modules[module].stars:
            found = self.find(name, star, (*seen, module))
            if found[0]:
                return found
        return None, None

    def method(self, cls, name, module):
        if name in self.members[id(cls)]:
            return self.members[id(cls)][name]
        for base in cls.bases:
            found = None, None
            if isinstance(base, ast.Name) and base.id != cls.name:
                found = self.find(base.id, module)
            elif isinstance(base, ast.Attribute) and isinstance(base.value, ast.Name):
                found = self.find(base.attr, self.modules[module].imports.get(base.value.id))
            if isinstance(found[0], ast.ClassDef) and self.method(found[0], name, found[1]):
                return self.method(found[0], name, found[1])
        return None

    def check(self, call, candidates, own, module, label):
        """own: the first parameter is self"""
        if not candidates or any(function.decorator_list for function in candidates):
            return
        if any(isinstance(value, ast.Starred) for value in call.args) or any(value.arg is None for value in call.keywords):
            return
        self.checked += 1
        count, wanted = len(call.args) + len(call.keywords), []
        for function in candidates:
            parameters = len(function.args.args) - own
            least = parameters - len(function.args.defaults)
            if least <= count and (count <= parameters or function.args.vararg or function.args.kwarg):
                return
            wanted.append(str(least) if least == parameters else f"{least} to {parameters}")
        where = self.modules[module].file.relative_to(MOD)
        self.problems.append(f"{where}:{call.lineno}: {label} needs {' or '.join(wanted)} values, but gets {count}")

    def visit(self, node, module, cls, local):
        for child in ast.iter_child_nodes(node):
            if isinstance(child, ast.ClassDef):
                self.visit(child, module, child, local)
                continue
            if isinstance(child, ast.FunctionDef):
                self.visit(child, module, cls, local | stored_names(child))
                continue
            if isinstance(child, ast.Call):
                called, found, label = child.func, (None, None), None
                if isinstance(called, ast.Name) and called.id not in local:
                    found, label = self.find(called.id, module), called.id
                elif isinstance(called, ast.Attribute) and isinstance(called.value, ast.Name):
                    label = f"{called.value.id}.{called.attr}"
                    if called.value.id == "self" and cls:
                        self.check(child, self.method(cls, called.attr, module), True, module, label)
                    elif called.value.id not in local:
                        found = self.find(called.attr, self.modules[module].imports.get(called.value.id))
                if isinstance(found[0], ast.ClassDef):
                    self.check(child, self.method(found[0], "__init__", found[1]), True, module, label)
                else:
                    self.check(child, found[0], False, module, label)
            self.visit(child, module, cls, local)


def main():
    warnings.simplefilter("ignore")
    calls = Calls()
    for name, module in calls.modules.items():
        calls.visit(module.tree, name, None, set())
    formats = 0
    for module in calls.modules.values():
        checked, problems = check_formats(module)
        formats += checked
        calls.problems += problems
    print("\n".join(calls.problems + [f"{calls.checked} calls between Python functions and {formats} texts with values checked, {len(calls.problems)} problems"]))
    return len(calls.problems) > 0 or calls.checked == 0


if __name__ == "__main__":
    sys.exit(main())

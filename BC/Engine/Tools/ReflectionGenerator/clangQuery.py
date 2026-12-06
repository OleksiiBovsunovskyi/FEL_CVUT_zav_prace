"""
Runs clang-query on one module interface and returns the matched declarations as dump trees.
"""

import re
import subprocess
from pathlib import Path
from typing import NamedTuple

from .clangDump import DumpNode, parseDump
from .compileDatabase import ModuleInterface

ANNOTATED = 'hasAttr("attr::Annotate"), isExpansionInMainFile()'

TREE_QUERY = 'match decl(isExpansionInMainFile(), hasParent(translationUnitDecl())).bind("top")'
ENUM_FIELD_QUERY = (f"match fieldDecl({ANNOTATED}, hasType(hasUnqualifiedDesugaredType("
                    'enumType(hasDeclaration(enumDecl().bind("enum")))))).bind("field")')
STRUCT_FIELD_QUERY = (f"match fieldDecl({ANNOTATED}, hasType(hasUnqualifiedDesugaredType("
                      'recordType(hasDeclaration(cxxRecordDecl().bind("struct")))))).bind("field")')
RESULT_TYPE_QUERY =(f"match cxxMethodDecl({ANNOTATED}, returns(hasUnqualifiedDesugaredType("
                     'recordType(hasDeclaration(cxxRecordDecl().bind("result")))))).bind("method")')
OBJECT_CHILD_QUERY = (f'match cxxRecordDecl({ANNOTATED}, isDerivedFrom(cxxRecordDecl(hasName("::Object"))))'
                      '.bind("objectChild")')
CLASS_BASE_QUERY = (f"match cxxRecordDecl({ANNOTATED}, hasDirectBase(hasType("
                    'cxxRecordDecl(hasAttr("attr::Annotate")).bind("base")))).bind("derived")')
QUERIES: list[str] = [TREE_QUERY, ENUM_FIELD_QUERY, STRUCT_FIELD_QUERY, RESULT_TYPE_QUERY, OBJECT_CHILD_QUERY,
                      CLASS_BASE_QUERY]

# Bindings of one match, by binding name.
Match = dict[str, DumpNode]


class ModuleQuery(NamedTuple):
    interface: ModuleInterface
    # Top-level declarations of the interface file
    tree: list[DumpNode]
    # "field" and "enum": a marked enum field and its enum, wherever that is declared
    enumFields: list[Match]
    # "field" and "struct": a marked field of class type and that class
    structFields: list[Match]
    # "method" and "result": a marked function returning a class, and that class
    resultTypes: list[Match]
    # "objectChild": a marked class deriving from Object
    objectChildren: list[Match]
    # "derived" and "base": a marked class and a marked direct base
    classBases: list[Match]
    # Compiler errors and clang-query failures; the other fields are empty when set
    errors: list[str]


_MATCH_COUNT = re.compile(r"^\d+ match(?:es)?\.$")
_MATCH_START = re.compile(r"^Match #\d+:$")
_BINDING_START = re.compile(r'^Binding for "(\w+)":$')


def endsQueryOutput(line: str) -> bool:
    """
    True for the `2 matches.` line clang-query prints after each query.
    """
    return _MATCH_COUNT.match(line) is not None


def startsMatch(line: str) -> bool:
    """
    True for `Match #1:`.
    """
    return _MATCH_START.match(line) is not None


def startedBinding(line: str) -> str | None:
    """
    `Binding for "record":` -> "record"; any other line -> None.
    """
    match = _BINDING_START.match(line)
    return match.group(1) if match else None


def splitQueryOutput(output: str) -> list[list[Match]]:
    """
    @return the matches of each query, in query order
    """
    results: list[list[Match]] = []
    matches: list[Match] = []
    binding: str | None = None
    lines: list[str] = []

    def closeBinding() -> None:
        if binding is not None and matches and (node := parseDump(lines)) is not None:
            matches[-1][binding] = node

    for line in output.splitlines():
        if endsQueryOutput(line.strip()):
            closeBinding()
            binding, lines = None, []
            results.append(matches)
            matches = []
        elif startsMatch(line.strip()):
            closeBinding()
            binding, lines = None, []
            matches.append({})
        elif (name := startedBinding(line.strip())) is not None:
            closeBinding()
            binding, lines = name, []
        elif binding is not None:
            lines.append(line)
    return results


def queryModule(clangQuery: Path, interface: ModuleInterface) -> ModuleQuery:
    """
    Parses the interface with its build arguments against the built BMIs of its imports.
    """
    command = [str(clangQuery), str(interface.source), "-c", "set output dump", "-c", "set bind-root false"]
    for query in QUERIES:
        command += ["-c", query]
    command += ["--", *interface.arguments]
    completed = subprocess.run(command, cwd=interface.directory, capture_output=True, text=True, encoding="utf-8")

    errors = [line for line in completed.stderr.splitlines() if ": error:" in line or ": fatal error:" in line]
    if completed.returncode != 0 and not errors:
        errors = [f"clang-query exited with {completed.returncode}: {completed.stderr.strip()}"]
    results = splitQueryOutput(completed.stdout)
    if not errors and len(results) != len(QUERIES):
        errors = [f"clang-query printed {len(results)} query results, expected {len(QUERIES)}"]
    if errors:
        return ModuleQuery(interface, [], [], [], [], [], [], errors)

    tree, enumFields, structFields, resultTypes, objectChildren, classBases = results
    return ModuleQuery(interface, [m["top"] for m in tree if "top" in m], enumFields, structFields, resultTypes,
                       objectChildren, classBases, [])

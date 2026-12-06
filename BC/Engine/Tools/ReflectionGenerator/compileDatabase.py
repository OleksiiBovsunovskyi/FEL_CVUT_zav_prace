"""
Reads compile_commands.json: the module interfaces under the source roots and the arguments clang-query parses them with.
"""

import json
from pathlib import Path
from typing import NamedTuple, NotRequired, TypedDict, cast


class CompileCommand(TypedDict):
    directory: str
    file: str
    command: NotRequired[str]
    arguments: NotRequired[list[str]]


class ModuleInterface(NamedTuple):
    source: Path
    # Working directory the arguments are relative to
    directory: Path
    # Compiler arguments without the compiler, the source, -c, -o and -fmodule-output; response files expanded
    arguments: list[str]


MODULE_INTERFACE_SUFFIXES: frozenset[str] = frozenset({".ixx", ".cppm"})


def splitCommandLine(command: str) -> list[str]:
    """
    Splits a command line on whitespace; double quotes group, a backslash before a quote escapes it.
    -DX="" a\\"b -> ["-DX=", 'a"b']
    """
    tokens: list[str] = []
    current: list[str] = []
    quoted = False
    inToken = False
    i = 0
    while i < len(command):
        c = command[i]
        if c == "\\" and i + 1 < len(command) and command[i + 1] == '"':
            current.append('"')
            inToken = True
            i += 1
        elif c == '"':
            quoted = not quoted
            inToken = True
        elif c.isspace() and not quoted:
            if inToken:
                tokens.append("".join(current))
            current = []
            inToken = False
        else:
            current.append(c)
            inToken = True
        i += 1
    if inToken:
        tokens.append("".join(current))
    return tokens


def isUnder(path: Path, roots: list[Path]) -> bool:
    return any(path.is_relative_to(root) for root in roots)


def writesModuleOutput(argument: str) -> bool:
    """
    True for -fmodule-output=<file>: parsing for reflection never writes the BMI the build owns.
    """
    return argument.startswith("-fmodule-output")


def parseArguments(entry: CompileCommand, source: Path) -> list[str]:
    """
    @return the entry's compiler arguments for a parse of source: no compiler, source, -c, -o or module output
    """
    directory = Path(entry["directory"])
    tokens = entry["arguments"] if "arguments" in entry else splitCommandLine(entry.get("command", ""))
    arguments: list[str] = []
    skipNext = False
    for token in tokens[1:]:
        if skipNext:
            skipNext = False
        elif token == "-o":
            skipNext = True
        elif token == "-c" or writesModuleOutput(token) or (directory / token).resolve() == source:
            continue
        elif token.startswith("@"):
            responseFile = directory / token[1:]
            expanded = splitCommandLine(responseFile.read_text(encoding="utf-8"))
            arguments += [argument for argument in expanded if not writesModuleOutput(argument)]
        else:
            arguments.append(token)
    return arguments


def loadModuleInterfaces(path: Path, sourceRoots: list[Path]) -> list[ModuleInterface]:
    """
    @param path compile_commands.json
    @param sourceRoots only interfaces under these are returned
    """
    roots = [root.resolve() for root in sourceRoots]
    entries = cast(list[CompileCommand], json.loads(path.read_text(encoding="utf-8")))
    interfaces: dict[Path, ModuleInterface] = {}
    for entry in entries:
        directory = Path(entry["directory"])
        source = (directory / entry["file"]).resolve()
        if source.suffix.lower() in MODULE_INTERFACE_SUFFIXES and isUnder(source, roots) and source not in interfaces:
            interfaces[source] = ModuleInterface(source, directory, parseArguments(entry, source))
    return list(interfaces.values())

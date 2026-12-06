"""
Generates the registration of every CLASS() type under the source roots:
runs clang-query on each module interface that uses the reflection macros, writes registerReflectedTypes().
"""

import os
import re
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import NamedTuple

from .astReader import readModel
from .clangQuery import ModuleQuery, queryModule
from .compileDatabase import loadModuleInterfaces
from .diagnostic import Diagnostic
from .registrationWriter import registrationSource


class ReflectionSettings(NamedTuple):
    compileDatabase: Path
    sourceRoots: list[Path]
    # Generated .cpp defining registerReflectedTypes()
    output: Path
    clangQuery: Path


_REFLECTION_MACRO_USE = re.compile(r"\b(?:CLASS|PROPERTY|EDITOR_FUNCTION)\s*\(")


def usesReflectionMacros(source: str) -> bool:
    """
    True when the source text calls CLASS(), PROPERTY() or EDITOR_FUNCTION().
    """
    return _REFLECTION_MACRO_USE.search(source) is not None


def writeIfChanged(path: Path, lines: list[str]) -> None:
    """
    Writes lines, keeping the file's timestamp when the content is unchanged.
    """
    text = "\n".join(lines) + "\n"
    if path.exists() and path.read_text(encoding="utf-8") == text:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def generateReflection(settings: ReflectionSettings) -> bool:
    """
    Writes settings.output when its content changes.
    @return False when a query or the validation failed; the errors are printed
    """
    interfaces = [i for i in loadModuleInterfaces(settings.compileDatabase, settings.sourceRoots)
                  if usesReflectionMacros(i.source.read_text(encoding="utf-8"))]
    with ThreadPoolExecutor(max_workers=os.cpu_count()) as pool:
        queries: list[ModuleQuery] = list(pool.map(lambda i: queryModule(settings.clangQuery, i), interfaces))

    failed = [q for q in queries if q.errors]
    for query in failed:
        print(f"error: clang-query failed on {query.interface.source}")
        for line in query.errors:
            print(line)
    if failed:
        return False

    model, errors = readModel(queries)
    if errors:
        return _printErrors(errors)
    writeIfChanged(settings.output, registrationSource(model))
    return True


def _printErrors(errors: list[Diagnostic]) -> bool:
    for error in errors:
        print(error)
    return False

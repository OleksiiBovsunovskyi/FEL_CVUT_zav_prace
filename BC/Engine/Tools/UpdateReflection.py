"""
Generates registerReflectedTypes() from the CLASS() types of the source roots; see ReflectionGenerator.
"""

import argparse
import sys
from pathlib import Path

from ReflectionGenerator import ReflectionSettings, generateReflection


def main() -> int:
    arguments = argparse.ArgumentParser(description=__doc__)
    arguments.add_argument("--compile-db", type=Path, required=True)
    arguments.add_argument("--source-root", type=Path, action="append", required=True)
    arguments.add_argument("--output", type=Path, required=True)
    arguments.add_argument("--stamp", type=Path, required=True, help="touched after every successful run")
    arguments.add_argument("--clang-query", type=Path, required=True, help="clang-query executable")
    parsed = arguments.parse_args()

    settings = ReflectionSettings(
        compileDatabase=parsed.compile_db,
        sourceRoots=parsed.source_root,
        output=parsed.output,
        clangQuery=parsed.clang_query,
    )
    if not generateReflection(settings):
        return 1
    parsed.stamp.touch()
    return 0


if __name__ == "__main__":
    sys.exit(main())

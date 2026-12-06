"""
Error at a source location.
"""

from pathlib import Path
from typing import NamedTuple


class Diagnostic(NamedTuple):
    file: Path
    line: int
    message: str

    def __str__(self) -> str:
        """
        file(line): error: message, the form IDEs and Ninja link to the source.
        """
        return f"{self.file}({self.line}): error: {self.message}"

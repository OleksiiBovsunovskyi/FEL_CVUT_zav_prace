"""
Parses clang's text AST dump, as clang-query prints it with `set output dump`, into a tree of nodes.
"""

import os
import re
from dataclasses import dataclass, field
from pathlib import Path
from typing import Iterator, NamedTuple


class SourcePosition(NamedTuple):
    file: Path
    line: int
    column: int

    @property
    def key(self) -> tuple[str, int, int]:
        """
        Identity of the position across dumps of different translation units.
        """
        return os.path.normcase(os.path.abspath(self.file)), self.line, self.column


@dataclass
class DumpNode:
    # First word of the line: CXXRecordDecl, FieldDecl, value:, public
    kind: str
    # Rest of the line after the address, source range and location: flags, name, quoted types
    details: str
    position: SourcePosition | None
    children: list["DumpNode"] = field(default_factory=list)

    def childrenOfKind(self, kind: str) -> Iterator["DumpNode"]:
        return (child for child in self.children if child.kind == kind)

    def descendants(self) -> Iterator["DumpNode"]:
        for child in self.children:
            yield child
            yield from child.descendants()

    def words(self) -> list[str]:
        """
        Words of details before the first quoted type: flags and the declared name.
        """
        return self.details.split("'", 1)[0].split()

    def quotedTypes(self) -> list[str]:
        """
        'int32_t':'int' -> ["int32_t", "int"]: the type as written, then its desugared form when it differs.
        """
        return _QUOTED.findall(self.details)

    def quotedString(self) -> str | None:
        """
        AnnotateAttr ... "reflect_class" -> "reflect_class".
        """
        match = _DOUBLE_QUOTED.search(self.details)
        return match.group(1) if match else None

    def declaredName(self) -> str:
        """
        Name of a declaration: the last word before its type; for a record, the word after its tag.
        """
        words = self.words()
        for tag in ("class", "struct", "union"):
            if tag in words and words.index(tag) + 1 < len(words):
                return words[words.index(tag) + 1]
        return words[-1] if words else ""

    def owningModule(self) -> str | None:
        """
        Module named after `in` in the flags: "in VkScene:Event" -> "VkScene:Event".
        """
        words = self.words()
        return words[words.index("in") + 1] if "in" in words and words.index("in") + 1 < len(words) else None


_QUOTED = re.compile(r"'([^']*)'")
_DOUBLE_QUOTED = re.compile(r'"((?:[^"\\]|\\.)*)"')
_TREE_PREFIX = re.compile(r"^[| `-]*")
_ADDRESSES = re.compile(r"^0x[0-9a-f]+\s*(?:(?:parent|prev) 0x[0-9a-f]+\s*)*")
_LOCATION = re.compile(r"^(<invalid sloc>|col:\d+|line:\d+:\d+|\S+:\d+:\d+)(?:\s+|$)")


def treeDepth(line: str) -> int:
    """
    `| |-FieldDecl ...` -> 2: two characters of tree drawing per level.
    """
    return len(_TREE_PREFIX.match(line).group(0)) // 2  # type: ignore[union-attr]


def withoutAddresses(text: str) -> str:
    """
    `0x1aeb32258e8 <...>` and `0x1aeb32258e8 parent 0x1aeb3220010 prev 0x1aeb3221230 <...>` -> `<...>`.
    """
    return _ADDRESSES.sub("", text, count=1)


def leadingLocation(text: str) -> tuple[str | None, str]:
    """
    `col:22 in M hidden x 'int'` -> ("col:22", "in M hidden x 'int'"); text without a location -> (None, text).
    """
    match = _LOCATION.match(text)
    return (match.group(1), text[match.end():]) if match else (None, text)


def leadingRange(text: str) -> tuple[list[str], str]:
    """
    `<a.ixx:1:2, col:5> rest` -> (["a.ixx:1:2", "col:5"], "rest"); nested <invalid sloc> stays one token.
    """
    if not text.startswith("<"):
        return [], text
    depth = 0
    for index, character in enumerate(text):
        depth += {"<": 1, ">": -1}.get(character, 0)
        if depth == 0:
            return [token.strip() for token in _splitTopLevel(text[1:index])], text[index + 1:].lstrip()
    return [], text


def _splitTopLevel(text: str) -> list[str]:
    tokens: list[str] = []
    depth = 0
    start = 0
    for index, character in enumerate(text):
        depth += {"<": 1, ">": -1}.get(character, 0)
        if character == "," and depth == 0:
            tokens.append(text[start:index])
            start = index + 1
    tokens.append(text[start:])
    return tokens


class _PositionTracker:
    """
    Resolves locations the dump elides: `col:N` keeps the last file and line, `line:N:M` keeps the last file.
    """

    def __init__(self) -> None:
        self.file: Path | None = None
        self.line = 0

    def resolve(self, token: str) -> SourcePosition | None:
        if token.startswith("<"):
            return None
        parts = token.rsplit(":", 2)
        if token.startswith("col:"):
            column = int(parts[-1])
        elif token.startswith("line:"):
            self.line, column = int(parts[-2]), int(parts[-1])
        else:
            self.file, self.line, column = Path(parts[0]), int(parts[1]), int(parts[2])
        return SourcePosition(self.file, self.line, column) if self.file is not None else None


def parseDump(lines: list[str]) -> DumpNode | None:
    """
    @param lines dump of one node and its subtree, in print order
    @return the root node
    """
    tracker = _PositionTracker()
    stack: list[tuple[int, DumpNode]] = []
    root: DumpNode | None = None
    for line in lines:
        if not line.strip():
            continue
        depth = treeDepth(line)
        kind, _, rest = line[_TREE_PREFIX.match(line).end():].partition(" ")  # type: ignore[union-attr]
        rangeTokens, rest = leadingRange(withoutAddresses(rest))
        position = None
        for token in rangeTokens:
            resolved = tracker.resolve(token)
            position = position or resolved
        locationToken, details = leadingLocation(rest)
        if locationToken is not None:
            position = tracker.resolve(locationToken) or position

        node = DumpNode(kind, details.strip(), position)
        while stack and stack[-1][0] >= depth:
            stack.pop()
        if stack:
            stack[-1][1].children.append(node)
        else:
            root = node
        stack.append((depth, node))
    return root

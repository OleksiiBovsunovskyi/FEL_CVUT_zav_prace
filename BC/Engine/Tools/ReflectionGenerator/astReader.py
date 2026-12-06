"""
Builds the reflection model from the clang-query results of the modules that use the reflection macros,
and reports every misuse of the macros.
"""

from dataclasses import dataclass, field
from typing import Iterator, Literal

from .clangDump import DumpNode
from .clangQuery import ModuleQuery
from .diagnostic import Diagnostic
from .reflectionModel import (EnumModel, EnumeratorModel, FunctionModel, MemberModel, ObjectTypeModel,
                              PropertyModel, ReflectionModel, StructModel)

# Annotation strings ReflectionMacros.h expands to.
CLASS_KEY: str = "reflect_class"
PROPERTY_KEY: str = "reflect_property"
FUNCTION_KEY: str = "reflect_function"

PROPERTY_KINDS: dict[str, Literal["Bool", "Int", "Float"]] = {"bool": "Bool", "int": "Int", "float": "Float"}
RECORD_TEMPLATE_KINDS: frozenset[str] = frozenset({"ClassTemplateDecl", "ClassTemplatePartialSpecializationDecl"})
# Flags the dump prints before a namespace's name
NAMESPACE_FLAGS: frozenset[str] = frozenset({"hidden", "used", "referenced", "inline", "implicit", "imported"})

# SourcePosition.key of a declaration
DeclarationKey = tuple[str, int, int]


@dataclass
class _StructField:
    """
    PROPERTY field whose type is a CLASS() value struct; stands for one property per field of that struct.
    """
    member: MemberModel
    struct: DeclarationKey


@dataclass
class _Record:
    node: DumpNode
    fullName: str
    module: str
    exported: bool
    inTemplate: bool
    isObject: bool = False
    properties: list[PropertyModel | _StructField] = field(default_factory=list)
    functions: list[FunctionModel] = field(default_factory=list)
    bases: list[DeclarationKey] = field(default_factory=list)

    @property
    def reflected(self) -> bool:
        return hasMarker(self.node, CLASS_KEY)


def hasMarker(node: DumpNode, key: str) -> bool:
    return any(attribute.quotedString() == key for attribute in node.childrenOfKind("AnnotateAttr"))


def primaryModule(name: str) -> str:
    """
    VkScene:Event -> VkScene, the name an importer writes.
    """
    return name.split(":")[0]


def namespaceName(node: DumpNode) -> str | None:
    """
    @return the name of a NamespaceDecl, or None for an anonymous namespace
    """
    words = node.words()
    if "in" in words:
        index = words.index("in")
        del words[index:index + 2]
    names = [word for word in words if word not in NAMESPACE_FLAGS]
    return names[-1] if names else None


def _records(nodes: list[DumpNode], scope: list[str], exported: bool, inTemplate: bool) -> Iterator[_Record]:
    """
    Every class definition under nodes, nested ones included, with its qualified name.
    """
    for node in nodes:
        if node.kind == "ExportDecl":
            yield from _records(node.children, scope, True, inTemplate)
        elif node.kind == "LinkageSpecDecl":
            yield from _records(node.children, scope, exported, inTemplate)
        elif node.kind == "NamespaceDecl":
            name = namespaceName(node)
            yield from _records(node.children, scope + [name or "(anonymous namespace)"], exported, inTemplate)
        elif node.kind in RECORD_TEMPLATE_KINDS:
            yield from _records(node.children, scope, exported, True)
        elif node.kind == "CXXRecordDecl" and node.position is not None:
            words = node.words()
            if "implicit" in words or "definition" not in words:
                continue
            name = node.declaredName()
            yield _Record(node, "::".join(scope + [name]), primaryModule(node.owningModule() or ""), exported,
                          inTemplate)
            yield from _records(node.children, scope + [name], exported, inTemplate)


def enumModel(node: DumpNode) -> EnumModel:
    """
    @param node EnumDecl; enumerators without an initializer count up from the previous one
    """
    enumerators: list[EnumeratorModel] = []
    fullName = node.declaredName()
    nextValue = 0
    for constant in node.childrenOfKind("EnumConstantDecl"):
        types = constant.quotedTypes()
        fullName = types[0] if types else fullName
        values = [d.details.split()[-1] for d in constant.descendants() if d.kind == "value:"]
        value = int(values[0]) if values else nextValue
        enumerators.append({"name": constant.declaredName(), "value": value})
        nextValue = value + 1
    return {"fullName": fullName, "enumerators": enumerators}


class _ModelReader:
    def __init__(self, queries: list[ModuleQuery]) -> None:
        self.errors: list[Diagnostic] = []
        self.enumByField: dict[DeclarationKey, EnumModel] = {}
        self.structByField: dict[DeclarationKey, DeclarationKey] = {}
        self.resultByFunction: dict[DeclarationKey, DeclarationKey] = {}
        self.records: dict[DeclarationKey, _Record] = {}
        objectChildren: set[DeclarationKey] = set()
        bases: dict[DeclarationKey, list[DeclarationKey]] = {}

        for query in queries:
            for match in query.enumFields:
                if (fieldNode := match.get("field")) and (enum := match.get("enum")) and fieldNode.position:
                    self.enumByField[fieldNode.position.key] = enumModel(enum)
            for match in query.structFields:
                fieldNode, struct = match.get("field"), match.get("struct")
                if fieldNode and struct and fieldNode.position and struct.position:
                    self.structByField[fieldNode.position.key] = struct.position.key
            for match in query.resultTypes:
                method, result = match.get("method"), match.get("result")
                if method and result and method.position and result.position:
                    self.resultByFunction[method.position.key] = result.position.key
            for match in query.objectChildren:
                if (child := match.get("objectChild")) and child.position:
                    objectChildren.add(child.position.key)
            for match in query.classBases:
                derived, base = match.get("derived"), match.get("base")
                if derived and base and derived.position and base.position:
                    bases.setdefault(derived.position.key, []).append(base.position.key)
            for record in _records(query.tree, [], False, False):
                self.records[record.node.position.key] = record  # type: ignore[union-attr]

        for key, record in self.records.items():
            record.isObject = key in objectChildren
            record.bases = bases.get(key, [])

    def error(self, node: DumpNode, fallback: DumpNode, message: str) -> None:
        position = node.position or fallback.position
        if position is not None:
            self.errors.append(Diagnostic(position.file, position.line, message))

    def structName(self, key: DeclarationKey) -> str | None:
        record = self.records.get(key)
        return record.fullName if record is not None and record.reflected and not record.isObject else None

    def readMembers(self, record: _Record) -> None:
        access = "private" if "class" in record.node.words() else "public"
        for member in record.node.children:
            if member.kind == "AccessSpecDecl" and member.words():
                access = member.words()[-1]
            elif member.kind == "VarDecl" and hasMarker(member, PROPERTY_KEY):
                self.error(member, record.node, f"PROPERTY {record.fullName}::{member.declaredName()} is static")
            elif member.kind == "FieldDecl" and hasMarker(member, PROPERTY_KEY):
                self.readProperty(record, member, access)
            elif member.kind == "CXXMethodDecl" and hasMarker(member, FUNCTION_KEY):
                self.readFunction(record, member, access)

    def readProperty(self, record: _Record, member: DumpNode, access: str) -> None:
        name = member.declaredName()
        where = f"PROPERTY {record.fullName}::{name}"
        if not record.reflected:
            self.error(member, record.node, f"{where} is in a type without CLASS()")
            return
        types = member.quotedTypes() or [""]
        if access != "public":
            self.error(member, record.node, f"{where} is not public")
        if types[0].startswith("const ") or types[-1].startswith("const "):
            self.error(member, record.node, f"{where} is const")
        enum = self.enumByField.get(member.position.key) if member.position else None
        struct = self.structByField.get(member.position.key) if member.position else None
        path: list[MemberModel] = [{"owner": record.fullName, "name": name}]
        if enum is not None:
            record.properties.append({"name": name, "kind": "Enum", "enum": enum, "path": path})
        elif types[-1] in PROPERTY_KINDS:
            record.properties.append({"name": name, "kind": PROPERTY_KINDS[types[-1]], "enum": None, "path": path})
        elif struct is not None and self.structName(struct) is not None:
            record.properties.append(_StructField(path[0], struct))
        else:
            self.error(member, record.node, f"{where} has type {types[0]}; "
                                            "property types are bool, int, float, enums and CLASS() value structs")

    def readFunction(self, record: _Record, member: DumpNode, access: str) -> None:
        name = member.declaredName()
        where = f"EDITOR_FUNCTION {record.fullName}::{name}"
        if not record.reflected:
            self.error(member, record.node, f"{where} is in a type without CLASS()")
            return
        if not record.isObject:
            self.error(member, record.node, f"{where} is in a value struct; editor functions are members of Object children")
            return
        if access != "public":
            self.error(member, record.node, f"{where} is not public")
        if "static" in member.words():
            self.error(member, record.node, f"{where} is static")
        if any(True for _ in member.childrenOfKind("ParmVarDecl")):
            self.error(member, record.node, f"{where} has parameters; editor functions take none")

        functionType = (member.quotedTypes() or [""])[0]
        result = self.resultByFunction.get(member.position.key) if member.position else None
        if functionType.startswith("void ("):
            record.functions.append({"name": name, "resultStruct": None})
        elif result is not None and (structName := self.structName(result)) is not None:
            record.functions.append({"name": name, "resultStruct": structName})
        else:
            returned = functionType.split(" (")[0]
            self.error(member, record.node, f"{where} returns {returned}; editor functions return void or a CLASS() value struct")

    def allProperties(self, record: _Record) -> list[PropertyModel]:
        """
        PROPERTY fields of the record and of its CLASS() bases, bases first.
        A CLASS() value struct field is replaced by the properties of the struct, named "field.member".
        """
        properties = [p for key in record.bases if (base := self.records.get(key)) and base.reflected
                      for p in self.allProperties(base)]
        for entry in record.properties:
            if not isinstance(entry, _StructField):
                properties.append(entry)
                continue
            outer = entry.member
            properties += [{"name": f"{outer['name']}.{inner['name']}", "kind": inner["kind"], "enum": inner["enum"],
                            "path": [outer, *inner["path"]]}
                           for inner in self.allProperties(self.records[entry.struct])]
        return properties

    def read(self) -> ReflectionModel:
        for record in self.records.values():
            if record.reflected and record.inTemplate:
                self.error(record.node, record.node, f"CLASS() type {record.fullName} is a template")
            elif record.reflected and not record.exported:
                self.error(record.node, record.node, f"CLASS() type {record.fullName} is not exported from module {record.module}")
            self.readMembers(record)

        reflected = [r for r in self.records.values() if r.reflected]
        structs: list[StructModel] = [{"fullName": r.fullName, "module": r.module, "fields": self.allProperties(r)}
                                      for r in reflected if not r.isObject]
        objectTypes: list[ObjectTypeModel] = [{"fullName": r.fullName, "module": r.module,
                                               "properties": self.allProperties(r), "functions": r.functions}
                                              for r in reflected if r.isObject]
        return {"structs": structs, "objectTypes": objectTypes}


def readModel(queries: list[ModuleQuery]) -> tuple[ReflectionModel, list[Diagnostic]]:
    """
    @param queries clang-query results of every module that uses the reflection macros
    @return the model, and the errors; the model is only complete when there are none
    """
    reader = _ModelReader(queries)
    model = reader.read()
    return model, reader.errors

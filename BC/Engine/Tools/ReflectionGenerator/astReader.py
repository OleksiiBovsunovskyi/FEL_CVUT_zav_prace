"""
Builds the reflection model from the clang-query results of the modules that use the reflection macros,
and reports every misuse of the macros.
"""

from dataclasses import dataclass, field
from typing import Iterator, Literal

from .clangDump import DumpNode
from .clangQuery import ModuleQuery
from .diagnostic import Diagnostic
from .reflectionModel import (ACCESS_TYPE, EnumModel, EnumeratorModel, FunctionModel, MemberModel, ObjectTypeModel,
                              PropertyModel, ReflectionModel, StructModel)

# Annotation strings ReflectionMacros.h expands to.
CLASS_KEY: str = "reflect_class"
PROPERTY_KEY: str = "reflect_property"
FUNCTION_KEY: str = "reflect_function"

# By desugared type name; __1 is libc++'s inline namespace, which the dump prints in some modules only
PROPERTY_KINDS: dict[str, Literal["Bool", "Int", "Float", "Vec3", "Quat", "String"]] = {
    "bool": "Bool", "int": "Int", "float": "Float", "glm::vec<3, float>": "Vec3", "glm::qua<float>": "Quat",
    "std::basic_string<char>": "String", "std::__1::basic_string<char>": "String"}
PROPERTY_TYPES: str = "bool, int, float, glm::vec3, glm::quat, std::string, enums and CLASS() value structs"
# First word of a base class line in a class's dump
BASE_SPECIFIERS: frozenset[str] = frozenset({"public", "protected", "private", "virtual"})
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
    name: str
    member: MemberModel
    struct: DeclarationKey
    onChanged: MemberModel | None


@dataclass
class _Record:
    node: DumpNode
    fullName: str
    module: str
    exported: bool
    inTemplate: bool
    isObject: bool = False
    # Base of a CLASS() Object type without being an Object itself; its members belong to that type.
    isObjectBase: bool = False
    properties: list[PropertyModel | _StructField] = field(default_factory=list)
    functions: list[FunctionModel] = field(default_factory=list)
    bases: list[DeclarationKey] = field(default_factory=list)

    @property
    def reflected(self) -> bool:
        return hasMarker(self.node, CLASS_KEY)

    @property
    def grantsAccess(self) -> bool:
        """
        True when the class has `friend ReflectionAccess;`.
        """
        return any(name.split()[-1].removeprefix("::") == ACCESS_TYPE
                   for friend in self.node.childrenOfKind("FriendDecl") for name in friend.quotedTypes())


def markerArgument(node: DumpNode, key: str) -> str | None:
    """
    "reflect_property:onMoved" -> "onMoved"; "reflect_property" -> ""; None for a node without the marker.
    """
    for attribute in node.childrenOfKind("AnnotateAttr"):
        marker, _, argument = (attribute.quotedString() or "").partition(":")
        if marker == key:
            return argument
    return None


def hasMarker(node: DumpNode, key: str) -> bool:
    return markerArgument(node, key) is not None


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
        objectTypes: set[DeclarationKey] = set()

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
            for match in query.objectTypes:
                if (objectType := match.get("objectType")) and objectType.position:
                    objectTypes.add(objectType.position.key)
            for record in _records(query.tree, [], False, False):
                self.records[record.node.position.key] = record  # type: ignore[union-attr]

        self.keysByName: dict[str, DeclarationKey] = {r.fullName: key for key, r in self.records.items()}
        for key, record in self.records.items():
            record.isObject = key in objectTypes
            record.bases = self.baseKeys(record)
        for record in self.records.values():
            if record.isObject and record.reflected:
                self.markObjectBases(record)

    def baseKeys(self, record: _Record) -> list[DeclarationKey]:
        """
        Direct bases declared in the queried modules, in declaration order.
        """
        keys: list[DeclarationKey] = []
        for specifier in record.node.children:
            if specifier.kind not in BASE_SPECIFIERS or not (types := specifier.quotedTypes()):
                continue
            # The dump prints a base as written; its name is looked up from the innermost scope outwards.
            scope = record.fullName.split("::")[:-1]
            candidates = ["::".join(scope[:depth] + [types[-1]]) for depth in range(len(scope), -1, -1)]
            key = next((self.keysByName[name] for name in candidates if name in self.keysByName), None)
            if key is not None:
                keys.append(key)
        return keys

    def reflectedBases(self, record: _Record) -> list[_Record]:
        return [base for key in record.bases if (base := self.records[key]).reflected]

    def markObjectBases(self, record: _Record) -> None:
        for base in self.reflectedBases(record):
            base.isObjectBase = not base.isObject
            self.markObjectBases(base)

    def error(self, node: DumpNode, fallback: DumpNode, message: str) -> None:
        position = node.position or fallback.position
        if position is not None:
            self.errors.append(Diagnostic(position.file, position.line, message))

    def structName(self, key: DeclarationKey) -> str | None:
        record = self.records.get(key)
        isValueStruct = record is not None and record.reflected and not record.isObject and not record.isObjectBase
        return record.fullName if record is not None and isValueStruct else None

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
        if access != "public" and not record.grantsAccess:
            self.error(member, record.node, f"{where} is not public and {record.fullName} has no `friend {ACCESS_TYPE};`")
        if types[0].startswith("const ") or types[-1].startswith("const "):
            self.error(member, record.node, f"{where} is const")
        enum = self.enumByField.get(member.position.key) if member.position else None
        struct = self.structByField.get(member.position.key) if member.position else None
        path: list[MemberModel] = [{"owner": record.fullName, "name": name}]
        shownName = name.removesuffix("_")
        onChanged = self.readCallback(record, member, where)
        if enum is not None:
            record.properties.append({"name": shownName, "kind": "Enum", "enum": enum, "onChanged": onChanged,
                                      "path": path})
        elif types[-1] in PROPERTY_KINDS:
            record.properties.append({"name": shownName, "kind": PROPERTY_KINDS[types[-1]], "enum": None,
                                      "onChanged": onChanged, "path": path})
        elif struct is not None and self.structName(struct) is not None:
            record.properties.append(_StructField(shownName, path[0], struct, onChanged))
        else:
            self.error(member, record.node, f"{where} has type {types[0]}; property types are {PROPERTY_TYPES}")

    def readCallback(self, record: _Record, member: DumpNode, where: str) -> MemberModel | None:
        """
        @return the member function named in PROPERTY(callback), None when there is none
        """
        callback = markerArgument(member, PROPERTY_KEY)
        if not callback:
            return None
        if not callback.isidentifier():
            self.error(member, record.node, f"{where} takes the name of one member function, got {callback}")
        elif not record.isObject and not record.isObjectBase:
            self.error(member, record.node, f"{where} is in a value struct; change callbacks are members of Object types")
        return {"owner": record.fullName, "name": callback}

    def readFunction(self, record: _Record, member: DumpNode, access: str) -> None:
        name = member.declaredName()
        where = f"EDITOR_FUNCTION {record.fullName}::{name}"
        if not record.reflected:
            self.error(member, record.node, f"{where} is in a type without CLASS()")
            return
        if not record.isObject and not record.isObjectBase:
            self.error(member, record.node, f"{where} is in a value struct; editor functions are members of Object types")
            return
        if access != "public" and not record.grantsAccess:
            self.error(member, record.node, f"{where} is not public and {record.fullName} has no `friend {ACCESS_TYPE};`")
        if "static" in member.words():
            self.error(member, record.node, f"{where} is static")
        if any(True for _ in member.childrenOfKind("ParmVarDecl")):
            self.error(member, record.node, f"{where} has parameters; editor functions take none")

        functionType = (member.quotedTypes() or [""])[0]
        result = self.resultByFunction.get(member.position.key) if member.position else None
        if functionType.startswith("void ("):
            record.functions.append({"owner": record.fullName, "name": name, "resultStruct": None})
        elif result is not None and (structName := self.structName(result)) is not None:
            record.functions.append({"owner": record.fullName, "name": name, "resultStruct": structName})
        else:
            returned = functionType.split(" (")[0]
            self.error(member, record.node, f"{where} returns {returned}; editor functions return void or a CLASS() value struct")

    def allProperties(self, record: _Record) -> list[PropertyModel]:
        """
        PROPERTY fields of the record and of its CLASS() bases, bases first.
        A CLASS() value struct field is replaced by the properties of the struct, named "field.member".
        """
        properties = [p for base in self.reflectedBases(record) for p in self.allProperties(base)]
        for entry in record.properties:
            if not isinstance(entry, _StructField):
                properties.append(entry)
                continue
            properties += [{"name": f"{entry.name}.{inner['name']}", "kind": inner["kind"], "enum": inner["enum"],
                            "onChanged": entry.onChanged, "path": [entry.member, *inner["path"]]}
                           for inner in self.allProperties(self.records[entry.struct])]
        return properties

    def allFunctions(self, record: _Record) -> list[FunctionModel]:
        """
        EDITOR_FUNCTIONs of the record and of its CLASS() bases, bases first.
        A function replaces the base function of the same name.
        """
        functions = {f["name"]: f for base in self.reflectedBases(record) for f in self.allFunctions(base)}
        functions |= {f["name"]: f for f in record.functions}
        return list(functions.values())

    def checkInheritance(self, record: _Record) -> None:
        if record.isObject and record.fullName != "Object" and not any(b.isObject for b in self.reflectedBases(record)):
            self.error(record.node, record.node,
                       f"CLASS() type {record.fullName} derives from Object through a class without CLASS()")
        names: set[str] = set()
        for name in (p["name"] for p in self.allProperties(record)):
            if name in names:
                self.error(record.node, record.node, f"CLASS() type {record.fullName} has two properties named {name}")
            names.add(name)

    def read(self) -> ReflectionModel:
        for record in self.records.values():
            if record.reflected and record.inTemplate:
                self.error(record.node, record.node, f"CLASS() type {record.fullName} is a template")
            elif record.reflected and not record.exported:
                self.error(record.node, record.node, f"CLASS() type {record.fullName} is not exported from module {record.module}")
            self.readMembers(record)

        reflected = [r for r in self.records.values() if r.reflected and not r.isObjectBase]
        for record in reflected:
            self.checkInheritance(record)
        structs: list[StructModel] = [{"fullName": r.fullName, "module": r.module, "fields": self.allProperties(r)}
                                      for r in reflected if not r.isObject]
        objectTypes: list[ObjectTypeModel] = [{"fullName": r.fullName, "module": r.module,
                                               "properties": self.allProperties(r), "functions": self.allFunctions(r)}
                                              for r in reflected if r.isObject]
        modules = sorted({r.module for r in self.records.values() if r.reflected})
        return {"modules": modules, "structs": structs, "objectTypes": objectTypes}


def readModel(queries: list[ModuleQuery]) -> tuple[ReflectionModel, list[Diagnostic]]:
    """
    @param queries clang-query results of every module that uses the reflection macros
    @return the model, and the errors; the model is only complete when there are none
    """
    reader = _ModelReader(queries)
    model = reader.read()
    return model, reader.errors

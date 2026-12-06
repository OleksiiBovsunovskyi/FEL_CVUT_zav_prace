"""
CLASS() types found in the source roots, as registrationWriter turns them into registerReflectedTypes().
"""

from typing import Literal, TypedDict


class EnumeratorModel(TypedDict):
    name: str
    value: int


class EnumModel(TypedDict):
    fullName: str
    enumerators: list[EnumeratorModel]


class PropertyModel(TypedDict):
    name: str
    kind: Literal["Bool", "Int", "Float", "Enum"]
    enum: EnumModel | None


class StructModel(TypedDict):
    fullName: str
    # Module an importer names: the primary module of a partition
    module: str
    fields: list[PropertyModel]


class FunctionModel(TypedDict):
    name: str
    # Full name of the returned CLASS() value struct; None for void
    resultStruct: str | None


class ObjectTypeModel(TypedDict):
    fullName: str
    module: str
    properties: list[PropertyModel]
    functions: list[FunctionModel]


class ReflectionModel(TypedDict):
    structs: list[StructModel]
    objectTypes: list[ObjectTypeModel]

from __future__ import annotations

from dataclasses import dataclass, field
from pathlib import Path
import hashlib
import re
import xml.etree.ElementTree as ET


IDENTIFIER = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
BUILTIN_TYPES = {
    "HLAinteger16BE", "HLAinteger16LE", "HLAinteger32BE", "HLAinteger32LE",
    "HLAinteger64BE", "HLAinteger64LE", "HLAfloat32BE", "HLAfloat32LE",
    "HLAfloat64BE", "HLAfloat64LE", "HLAoctet", "HLAboolean",
    "HLAASCIIchar", "HLAunicodeChar", "HLAASCIIstring", "HLAunicodeString",
    "HLAopaqueData",
}
DIRECTIONS = {"Publish", "Subscribe", "PublishSubscribe", "Neither"}
CPP_KEYWORDS = {
    "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch",
    "char", "class", "const", "constexpr", "continue", "default", "delete", "do",
    "double", "else", "enum", "explicit", "export", "extern", "false", "float", "for",
    "friend", "goto", "if", "inline", "int", "long", "namespace", "new", "noexcept",
    "not", "nullptr", "operator", "or", "private", "protected", "public", "register",
    "reinterpret_cast", "return", "short", "signed", "sizeof", "static", "struct",
    "switch", "template", "this", "throw", "true", "try", "typedef", "typename",
    "union", "unsigned", "using", "virtual", "void", "volatile", "wchar_t", "while",
}


def cpp_member(name: str) -> str:
    value = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", name)
    return re.sub(r"[^A-Za-z0-9_]", "_", value).lower()


def local_name(tag: str) -> str:
    return tag.rsplit("}", 1)[-1]


def children(element: ET.Element, name: str) -> list[ET.Element]:
    return [child for child in element if local_name(child.tag) == name]


def first(element: ET.Element, name: str) -> ET.Element | None:
    return next((child for child in element if local_name(child.tag) == name), None)


def text(element: ET.Element, name: str, default: str = "") -> str:
    child = first(element, name)
    return (child.text or "").strip() if child is not None else default


@dataclass(frozen=True)
class Field:
    name: str
    data_type: str


@dataclass
class DataType:
    name: str
    kind: str
    representation: str = ""
    fields: list[Field] = field(default_factory=list)
    enumerators: list[tuple[str, int]] = field(default_factory=list)
    element_type: str = ""
    cardinality: int | None = None


@dataclass
class MessageClass:
    name: str
    full_name: str
    kind: str
    fields: list[Field]
    sharing: str


@dataclass(frozen=True)
class BindingSpec:
    name: str
    cpp_type: str
    kind: str
    direction: str


@dataclass
class Contract:
    data_types: dict[str, DataType]
    objects: dict[str, MessageClass]
    interactions: dict[str, MessageClass]
    bindings: list[BindingSpec]
    errors: list[str]


def parse_xml(path: Path) -> ET.Element:
    try:
        return ET.parse(path).getroot()
    except ET.ParseError as exc:
        raise ValueError(f"{path}: invalid XML: {exc}") from exc


def _parse_data_types(root: ET.Element, errors: list[str]) -> dict[str, DataType]:
    result: dict[str, DataType] = {}
    containers = [node for node in root.iter() if local_name(node.tag) == "dataTypes"]
    if not containers:
        errors.append("FDD does not contain <dataTypes>")
        return result

    def add(data_type: DataType) -> None:
        if not data_type.name:
            errors.append(f"Unnamed {data_type.kind} data type")
        elif not IDENTIFIER.match(data_type.name):
            errors.append(f"Invalid data type identifier: {data_type.name}")
        elif data_type.name in CPP_KEYWORDS:
            errors.append(f"Data type name is a C++ keyword: {data_type.name}")
        elif data_type.name in result or data_type.name in BUILTIN_TYPES:
            errors.append(f"Duplicate or reserved data type: {data_type.name}")
        else:
            result[data_type.name] = data_type

    for node in containers[0].iter():
        kind = local_name(node.tag)
        if kind == "enumeratedData":
            values: list[tuple[str, int]] = []
            for item in children(node, "enumerator"):
                enum_name = text(item, "name")
                raw = text(item, "values")
                try:
                    value = int(raw, 0)
                except ValueError:
                    errors.append(f"Invalid enumerator value {raw!r} in {text(node, 'name')}")
                    continue
                values.append((enum_name, value))
            add(DataType(text(node, "name"), "enum", text(node, "representation"), enumerators=values))
        elif kind == "fixedRecordData":
            fields = [Field(text(item, "name"), text(item, "dataType")) for item in children(node, "field")]
            add(DataType(text(node, "name"), "record", fields=fields))
        elif kind == "fixedArrayData":
            raw_cardinality = text(node, "cardinality")
            try:
                cardinality = int(raw_cardinality)
            except ValueError:
                errors.append(f"Invalid fixed-array cardinality {raw_cardinality!r} in {text(node, 'name')}")
                cardinality = 0
            add(DataType(text(node, "name"), "fixed_array", element_type=text(node, "dataType"), cardinality=cardinality))
        elif kind == "variableArrayData":
            add(DataType(text(node, "name"), "variable_array", element_type=text(node, "dataType")))

    return result


def _parse_classes(root: ET.Element, tag: str, kind: str, errors: list[str]) -> dict[str, MessageClass]:
    result: dict[str, MessageClass] = {}
    container_name = "objects" if kind == "object" else "interactions"
    container = next((node for node in root.iter() if local_name(node.tag) == container_name), None)
    if container is None:
        errors.append(f"FDD does not contain <{container_name}>")
        return result

    field_tag = "attribute" if kind == "object" else "parameter"

    def walk(node: ET.Element, parent: str = "", inherited: list[Field] | None = None) -> None:
        name = text(node, "name")
        if not name:
            errors.append(f"Unnamed {kind} class")
            return
        full_name = f"{parent}.{name}" if parent else name
        own_fields = [Field(text(item, "name"), text(item, "dataType")) for item in children(node, field_tag)]
        fields = list(inherited or []) + own_fields
        if full_name in result:
            errors.append(f"Duplicate {kind} class: {full_name}")
        result[full_name] = MessageClass(name, full_name, kind, fields, text(node, "sharing", "Neither"))
        for child in children(node, tag):
            walk(child, full_name, fields)

    for class_node in children(container, tag):
        walk(class_node)
    return result


def _parse_bindings(path: Path, errors: list[str]) -> list[BindingSpec]:
    root = parse_xml(path)
    if local_name(root.tag) != "bindings":
        errors.append("Bindings root must be <bindings>")
        return []
    if root.attrib.get("standard") != "IEEE1516-2000":
        errors.append("Bindings standard must be IEEE1516-2000")
    result: list[BindingSpec] = []
    seen: set[tuple[str, str]] = set()
    for node in root:
        kind = local_name(node.tag)
        if kind not in {"object", "interaction"}:
            errors.append(f"Unsupported bindings element: {kind}")
            continue
        binding = BindingSpec(
            node.attrib.get("name", "").strip(),
            node.attrib.get("cpp_type", "").strip(),
            kind,
            node.attrib.get("direction", "").strip(),
        )
        key = (binding.kind, binding.name)
        if key in seen:
            errors.append(f"Duplicate binding: {binding.kind} {binding.name}")
        seen.add(key)
        if not IDENTIFIER.match(binding.cpp_type):
            errors.append(f"Invalid C++ type identifier: {binding.cpp_type!r}")
        elif binding.cpp_type in CPP_KEYWORDS:
            errors.append(f"Binding C++ type is a keyword: {binding.cpp_type}")
        if binding.direction not in DIRECTIONS:
            errors.append(f"Invalid direction for {binding.name}: {binding.direction}")
        result.append(binding)
    if not result:
        errors.append("Bindings file does not select any object or interaction")
    return result


def load_contract(fdd_path: Path, bindings_path: Path) -> Contract:
    errors: list[str] = []
    root = parse_xml(fdd_path)
    if local_name(root.tag) != "objectModel":
        errors.append("FDD root must be <objectModel>")
    types = _parse_data_types(root, errors)
    objects = _parse_classes(root, "objectClass", "object", errors)
    interactions = _parse_classes(root, "interactionClass", "interaction", errors)
    bindings = _parse_bindings(bindings_path, errors)

    known_types = BUILTIN_TYPES | set(types)
    for data_type in types.values():
        referenced = [field.data_type for field in data_type.fields]
        if data_type.element_type:
            referenced.append(data_type.element_type)
        if data_type.representation:
            referenced.append(data_type.representation)
        for reference in referenced:
            if reference not in known_types:
                errors.append(f"{data_type.name} references unknown data type: {reference}")
        field_names = [item.name for item in data_type.fields]
        if len(field_names) != len(set(field_names)):
            errors.append(f"Duplicate field in data type: {data_type.name}")
        enum_names = [item[0] for item in data_type.enumerators]
        if len(enum_names) != len(set(enum_names)):
            errors.append(f"Duplicate enumerator in data type: {data_type.name}")
        for enum_name in enum_names:
            if not IDENTIFIER.match(enum_name) or enum_name in CPP_KEYWORDS:
                errors.append(f"Invalid C++ enumerator in {data_type.name}: {enum_name}")
        if data_type.kind == "enum" and not data_type.enumerators:
            errors.append(f"Enumerated data type has no enumerators: {data_type.name}")
        if data_type.kind == "fixed_array" and (data_type.cardinality or 0) <= 0:
            errors.append(f"Fixed-array cardinality must be positive: {data_type.name}")

    for message in list(objects.values()) + list(interactions.values()):
        if message.sharing not in DIRECTIONS:
            errors.append(f"Invalid sharing for {message.full_name}: {message.sharing}")
        names = [item.name for item in message.fields]
        if len(names) != len(set(names)):
            errors.append(f"Duplicate field in {message.full_name}")
        for item in message.fields:
            if not IDENTIFIER.match(item.name):
                errors.append(f"Invalid field identifier in {message.full_name}: {item.name}")
            elif cpp_member(item.name) in CPP_KEYWORDS:
                errors.append(f"Field becomes a C++ keyword in {message.full_name}: {item.name}")
            if item.data_type not in known_types:
                errors.append(f"{message.full_name}.{item.name} references unknown data type: {item.data_type}")

    for binding in bindings:
        classes = objects if binding.kind == "object" else interactions
        if binding.name not in classes:
            errors.append(f"Binding references missing {binding.kind}: {binding.name}")
        else:
            sharing = classes[binding.name].sharing
            wants_publish = binding.direction in {"Publish", "PublishSubscribe"}
            wants_subscribe = binding.direction in {"Subscribe", "PublishSubscribe"}
            allows_publish = sharing in {"Publish", "PublishSubscribe"}
            allows_subscribe = sharing in {"Subscribe", "PublishSubscribe"}
            if wants_publish and not allows_publish:
                errors.append(f"Binding publishes {binding.name}, but FDD sharing is {sharing}")
            if wants_subscribe and not allows_subscribe:
                errors.append(f"Binding subscribes {binding.name}, but FDD sharing is {sharing}")

    cpp_types = [binding.cpp_type for binding in bindings]
    if len(cpp_types) != len(set(cpp_types)):
        errors.append("Bindings contain duplicate C++ type names")
    for cpp_type in cpp_types:
        if cpp_type in types:
            errors.append(f"Binding C++ type conflicts with FDD data type: {cpp_type}")
    for message in list(objects.values()) + list(interactions.values()):
        members = [cpp_member(item.name) for item in message.fields]
        if len(members) != len(set(members)):
            errors.append(f"Fields collide after C++ name conversion in {message.full_name}")

    return Contract(types, objects, interactions, bindings, errors)


def contract_digest(fdd_path: Path, bindings_path: Path) -> str:
    digest = hashlib.sha256()
    digest.update(fdd_path.read_bytes())
    digest.update(b"\0MAKRTI-BINDINGS\0")
    digest.update(bindings_path.read_bytes())
    return digest.hexdigest()

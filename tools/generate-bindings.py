#!/usr/bin/env python3
from __future__ import annotations

import argparse
from pathlib import Path
import re

from fom_model import BindingSpec, Contract, DataType, MessageClass, contract_digest, load_contract


CPP_BUILTINS = {
    "HLAinteger16BE": "std::int16_t", "HLAinteger16LE": "std::int16_t",
    "HLAinteger32BE": "std::int32_t", "HLAinteger32LE": "std::int32_t",
    "HLAinteger64BE": "std::int64_t", "HLAinteger64LE": "std::int64_t",
    "HLAfloat32BE": "float", "HLAfloat32LE": "float",
    "HLAfloat64BE": "double", "HLAfloat64LE": "double",
    "HLAoctet": "std::byte", "HLAboolean": "bool",
    "HLAASCIIchar": "char", "HLAunicodeChar": "char16_t",
    "HLAASCIIstring": "std::string", "HLAunicodeString": "std::u16string",
    "HLAopaqueData": "std::vector<std::byte>",
}


def snake(name: str) -> str:
    value = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", name)
    return re.sub(r"[^A-Za-z0-9_]", "_", value).lower()


def cpp_type(name: str, contract: Contract) -> str:
    if name in CPP_BUILTINS:
        return CPP_BUILTINS[name]
    item = contract.data_types[name]
    if item.kind == "fixed_array":
        return f"std::array<{cpp_type(item.element_type, contract)}, {item.cardinality}>"
    if item.kind == "variable_array":
        return f"std::vector<{cpp_type(item.element_type, contract)}>"
    return item.name


def ordered_types(contract: Contract) -> list[DataType]:
    result: list[DataType] = []
    pending = dict(contract.data_types)
    while pending:
        progressed = False
        for name, item in list(pending.items()):
            refs = [field.data_type for field in item.fields]
            if item.element_type:
                refs.append(item.element_type)
            if all(ref in CPP_BUILTINS or any(done.name == ref for done in result) for ref in refs):
                result.append(item)
                del pending[name]
                progressed = True
        if not progressed:
            raise ValueError("Cyclic or unresolved custom data types: " + ", ".join(sorted(pending)))
    return result


def render_messages(contract: Contract) -> str:
    lines = [
        "// Generated from definitions/fom/Simulation.xml. Do not edit.",
        "#pragma once", "", "#include <array>", "#include <cstddef>",
        "#include <cstdint>", "#include <string>", "#include <vector>", "",
        "namespace makrti::generated {", "",
    ]
    for item in ordered_types(contract):
        if item.kind == "enum":
            base = cpp_type(item.representation, contract)
            lines.append(f"enum class {item.name} : {base} {{")
            lines.extend(f"    {name} = {value}," for name, value in item.enumerators)
            lines.extend(["};", ""])
        elif item.kind == "record":
            lines.append(f"struct {item.name} {{")
            lines.extend(f"    {cpp_type(field.data_type, contract)} {snake(field.name)}{{}};" for field in item.fields)
            lines.extend(["};", ""])
        elif item.kind in {"fixed_array", "variable_array"}:
            lines.append(f"using {item.name} = {cpp_type(item.name, contract)};")
            lines.append("")
    for binding in contract.bindings:
        source = contract.objects[binding.name] if binding.kind == "object" else contract.interactions[binding.name]
        lines.append(f"struct {binding.cpp_type} {{")
        lines.extend(f"    {cpp_type(field.data_type, contract)} {snake(field.name)}{{}};" for field in source.fields)
        lines.extend(["};", ""])
    lines.extend(["} // namespace makrti::generated", ""])
    return "\n".join(lines)


ENCODER_METHODS = {
    "HLAinteger16BE": "write_i16_be", "HLAinteger16LE": "write_i16_le",
    "HLAinteger32BE": "write_i32_be", "HLAinteger32LE": "write_i32_le",
    "HLAinteger64BE": "write_i64_be", "HLAinteger64LE": "write_i64_le",
    "HLAfloat32BE": "write_f32_be", "HLAfloat32LE": "write_f32_le",
    "HLAfloat64BE": "write_f64_be", "HLAfloat64LE": "write_f64_le",
    "HLAoctet": "write_octet", "HLAboolean": "write_bool",
    "HLAASCIIchar": "write_ascii_char", "HLAunicodeChar": "write_unicode_char",
    "HLAASCIIstring": "write_ascii_string", "HLAunicodeString": "write_unicode_string",
    "HLAopaqueData": "write_opaque",
}
DECODER_METHODS = {name: method.replace("write_", "read_") for name, method in ENCODER_METHODS.items()}

TYPE_ALIGNMENTS = {
    "HLAinteger16BE": 2, "HLAinteger16LE": 2,
    "HLAinteger32BE": 4, "HLAinteger32LE": 4,
    "HLAinteger64BE": 8, "HLAinteger64LE": 8,
    "HLAfloat32BE": 4, "HLAfloat32LE": 4,
    "HLAfloat64BE": 8, "HLAfloat64LE": 8,
    "HLAoctet": 1, "HLAboolean": 4,
    "HLAASCIIchar": 1, "HLAunicodeChar": 2,
    "HLAASCIIstring": 4, "HLAunicodeString": 4, "HLAopaqueData": 4,
}


def octet_boundary(type_name: str, contract: Contract) -> int:
    if type_name in TYPE_ALIGNMENTS:
        return TYPE_ALIGNMENTS[type_name]
    item = contract.data_types[type_name]
    if item.kind == "enum":
        return octet_boundary(item.representation, contract)
    if item.kind == "record":
        return max((octet_boundary(field.data_type, contract) for field in item.fields), default=1)
    if item.kind == "fixed_array":
        return octet_boundary(item.element_type, contract)
    if item.kind == "variable_array":
        return max(4, octet_boundary(item.element_type, contract))
    raise ValueError(type_name)


def encode_lines(type_name: str, expression: str, indent: str, contract: Contract, encoder: str = "encoder") -> list[str]:
    if type_name in ENCODER_METHODS:
        return [f"{indent}{encoder}.{ENCODER_METHODS[type_name]}({expression});"]
    item = contract.data_types[type_name]
    if item.kind == "enum":
        return encode_lines(item.representation, f"static_cast<{cpp_type(item.representation, contract)}>({expression})", indent, contract, encoder)
    if item.kind == "record":
        lines: list[str] = [f"{indent}{encoder}.align_to({octet_boundary(type_name, contract)});"]
        for field in item.fields:
            lines += encode_lines(field.data_type, f"{expression}.{snake(field.name)}", indent, contract, encoder)
        return lines
    if item.kind == "fixed_array":
        return [f"{indent}{encoder}.align_to({octet_boundary(type_name, contract)});", f"{indent}for (const auto& element : {expression}) {{"] + encode_lines(item.element_type, "element", indent + "    ", contract, encoder) + [f"{indent}}}"]
    if item.kind == "variable_array":
        boundary = octet_boundary(type_name, contract)
        lines = [f"{indent}{encoder}.align_to({boundary});", f"{indent}{encoder}.write_u32_be(static_cast<std::uint32_t>({expression}.size()));", f"{indent}{encoder}.align_to({boundary});", f"{indent}for (const auto& element : {expression}) {{"]
        lines += encode_lines(item.element_type, "element", indent + "    ", contract, encoder)
        return lines + [f"{indent}}}"]
    raise ValueError(type_name)


def decode_lines(type_name: str, target: str, indent: str, contract: Contract, decoder: str = "decoder") -> list[str]:
    if type_name in DECODER_METHODS:
        return [f"{indent}{target} = {decoder}.{DECODER_METHODS[type_name]}();"]
    item = contract.data_types[type_name]
    if item.kind == "enum":
        base = cpp_type(item.representation, contract)
        method = DECODER_METHODS[item.representation]
        return [f"{indent}{target} = static_cast<generated::{item.name}>({decoder}.{method}());"]
    if item.kind == "record":
        lines: list[str] = [f"{indent}{decoder}.align_to({octet_boundary(type_name, contract)});"]
        for field in item.fields:
            lines += decode_lines(field.data_type, f"{target}.{snake(field.name)}", indent, contract, decoder)
        return lines
    if item.kind == "fixed_array":
        return [f"{indent}{decoder}.align_to({octet_boundary(type_name, contract)});", f"{indent}for (auto& element : {target}) {{"] + decode_lines(item.element_type, "element", indent + "    ", contract, decoder) + [f"{indent}}}"]
    if item.kind == "variable_array":
        boundary = octet_boundary(type_name, contract)
        lines = [f"{indent}{decoder}.align_to({boundary});", f"{indent}const auto count = {decoder}.read_u32_be();", f"{indent}{decoder}.align_to({boundary});", f"{indent}{target}.resize(count);", f"{indent}for (auto& element : {target}) {{"]
        lines += decode_lines(item.element_type, "element", indent + "    ", contract, decoder)
        return lines + [f"{indent}}}"]
    raise ValueError(type_name)


def render_bindings_header(contract: Contract) -> str:
    lines = [
        "// Generated from the FDD and client bindings. Do not edit.", "#pragma once", "",
        "#include <makrti/binding.hpp>", "#include <makrti/export.hpp>",
        "#include <makrti/generated/messages.hpp>", "",
        "namespace makrti {", "",
    ]
    for binding in contract.bindings:
        enum_value = "Object" if binding.kind == "object" else "Interaction"
        lines += [
            f"template <> struct MAKRTI_API Binding<generated::{binding.cpp_type}> {{",
            f"    static constexpr MessageKind kind = MessageKind::{enum_value};",
            f"    static constexpr const char* name = \"{binding.name}\";",
            f"    static RawValues encode(const generated::{binding.cpp_type}& value);",
            f"    static generated::{binding.cpp_type} decode(const RawValues& values);",
            "};", "",
        ]
    lines += ["} // namespace makrti", ""]
    return "\n".join(lines)


def render_bindings_source(contract: Contract) -> str:
    lines = [
        "// Generated from the FDD and client bindings. Do not edit.",
        "#include <makrti/generated/bindings.hpp>", "#include <makrti/encoding.hpp>", "",
        "namespace makrti {", "",
    ]
    for binding in contract.bindings:
        message = contract.objects[binding.name] if binding.kind == "object" else contract.interactions[binding.name]
        lines += [f"RawValues Binding<generated::{binding.cpp_type}>::encode(const generated::{binding.cpp_type}& value) {{", "    RawValues result;"]
        for field in message.fields:
            member = snake(field.name)
            lines += ["    {", "        encoding::Encoder encoder;"]
            lines += encode_lines(field.data_type, f"value.{member}", "        ", contract)
            lines += [f"        result.emplace(\"{field.name}\", encoder.take());", "    }"]
        lines += ["    return result;", "}", ""]
        lines += [f"generated::{binding.cpp_type} Binding<generated::{binding.cpp_type}>::decode(const RawValues& values) {{", f"    generated::{binding.cpp_type} result;"]
        for field in message.fields:
            member = snake(field.name)
            lines += ["    {", f"        const auto& bytes = require_value(values, \"{field.name}\");", "        encoding::Decoder decoder(bytes);"]
            lines += decode_lines(field.data_type, f"result.{member}", "        ", contract)
            lines += ["        decoder.require_end();", "    }"]
        lines += ["    return result;", "}", ""]
    lines += ["} // namespace makrti", ""]
    return "\n".join(lines)


def write_if_changed(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file() and path.read_text(encoding="utf-8") == content:
        return
    path.write_text(content, encoding="utf-8", newline="\n")


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate typed MAKRTI C++ bindings")
    parser.add_argument("--fdd", required=True, type=Path)
    parser.add_argument("--bindings", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    contract = load_contract(args.fdd.resolve(), args.bindings.resolve())
    if contract.errors:
        raise SystemExit("Contract validation failed:\n" + "\n".join(contract.errors))

    write_if_changed(args.output / "include/makrti/generated/messages.hpp", render_messages(contract))
    write_if_changed(args.output / "include/makrti/generated/bindings.hpp", render_bindings_header(contract))
    write_if_changed(args.output / "src/bindings.cpp", render_bindings_source(contract))
    write_if_changed(args.output / "contract.sha256", contract_digest(args.fdd, args.bindings) + "\n")
    print(f"Generated {len(contract.bindings)} binding(s) in {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

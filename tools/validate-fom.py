#!/usr/bin/env python3
from __future__ import annotations

import argparse
from pathlib import Path
import sys

from fom_model import contract_digest, load_contract


def main() -> int:
    parser = argparse.ArgumentParser(description="Validate the MAKRTI IEEE 1516-2000 contract")
    parser.add_argument("--fdd", required=True, type=Path)
    parser.add_argument("--bindings", required=True, type=Path)
    parser.add_argument("--generated", type=Path)
    args = parser.parse_args()

    for path in (args.fdd, args.bindings):
        if not path.is_file():
            print(f"ERROR: required file does not exist: {path}", file=sys.stderr)
            return 2

    try:
        contract = load_contract(args.fdd.resolve(), args.bindings.resolve())
    except ValueError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1

    errors = list(contract.errors)
    if args.generated:
        manifest = args.generated / "contract.sha256"
        if not manifest.is_file():
            errors.append(f"Generated contract manifest is missing: {manifest}")
        else:
            expected = contract_digest(args.fdd, args.bindings)
            actual = manifest.read_text(encoding="ascii").strip()
            if actual != expected:
                errors.append("Generated bindings are stale; run build.ps1 -Generate")

    if errors:
        for error in errors:
            print(f"ERROR: {error}", file=sys.stderr)
        return 1

    selected_objects = sum(item.kind == "object" for item in contract.bindings)
    selected_interactions = sum(item.kind == "interaction" for item in contract.bindings)
    print(
        "Contract valid: "
        f"types={len(contract.data_types)}, objects={len(contract.objects)}, "
        f"interactions={len(contract.interactions)}, "
        f"bindings={selected_objects} object/{selected_interactions} interaction."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

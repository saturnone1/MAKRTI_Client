from __future__ import annotations

from pathlib import Path
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

from fom_model import contract_digest, load_contract  # noqa: E402


class ContractTests(unittest.TestCase):
    def setUp(self) -> None:
        self.fdd = ROOT / "definitions" / "fom" / "Simulation.xml"
        self.bindings = ROOT / "definitions" / "bindings" / "client-bindings.xml"

    def test_repository_contract_is_valid(self) -> None:
        contract = load_contract(self.fdd, self.bindings)
        self.assertEqual([], contract.errors)
        self.assertEqual(2, len(contract.bindings))

    def test_unknown_bound_class_is_rejected(self) -> None:
        text = self.bindings.read_text(encoding="utf-8").replace(
            "HLAobjectRoot.Aircraft", "HLAobjectRoot.DoesNotExist"
        )
        with tempfile.TemporaryDirectory() as directory:
            changed = Path(directory) / "bindings.xml"
            changed.write_text(text, encoding="utf-8")
            contract = load_contract(self.fdd, changed)
        self.assertTrue(any("DoesNotExist" in error for error in contract.errors))

    def test_contract_digest_is_deterministic(self) -> None:
        self.assertEqual(
            contract_digest(self.fdd, self.bindings),
            contract_digest(self.fdd, self.bindings),
        )

    def test_leaf_class_contains_inherited_fields(self) -> None:
        source = self.fdd.read_text(encoding="utf-8")
        source = source.replace(
            "<semantics>IEEE 1516 object root.</semantics>",
            "<semantics>IEEE 1516 object root.</semantics>"
            "<attribute><name>RootId</name><dataType>HLAinteger32BE</dataType></attribute>",
        )
        with tempfile.TemporaryDirectory() as directory:
            changed = Path(directory) / "Simulation.xml"
            changed.write_text(source, encoding="utf-8")
            contract = load_contract(changed, self.bindings)
        self.assertEqual([], contract.errors)
        fields = contract.objects["HLAobjectRoot.Aircraft"].fields
        self.assertEqual("RootId", fields[0].name)

    def test_binding_direction_must_match_fdd_sharing(self) -> None:
        text = self.bindings.read_text(encoding="utf-8").replace(
            'direction="PublishSubscribe"', 'direction="Subscribe"', 1
        )
        fdd_text = self.fdd.read_text(encoding="utf-8").replace(
            "<sharing>PublishSubscribe</sharing>", "<sharing>Publish</sharing>", 1
        )
        with tempfile.TemporaryDirectory() as directory:
            changed_bindings = Path(directory) / "bindings.xml"
            changed_fdd = Path(directory) / "Simulation.xml"
            changed_bindings.write_text(text, encoding="utf-8")
            changed_fdd.write_text(fdd_text, encoding="utf-8")
            contract = load_contract(changed_fdd, changed_bindings)
        self.assertTrue(any("subscribes" in error for error in contract.errors))


if __name__ == "__main__":
    unittest.main()

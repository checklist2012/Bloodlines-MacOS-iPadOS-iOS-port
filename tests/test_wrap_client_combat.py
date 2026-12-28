import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("wrap", Path(__file__).resolve().parents[1] / "tools/wrap_client_combat.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class TestWrap(unittest.TestCase):
    def test_wrap_and_reject_repeat(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "client.llasm").write_text("include seg01_code.llinc\n")
            p = root / "seg01_code.llinc"
            original = "load eax, loc_104D3E38, 4\nPOP tmp1\nadd esp, esp, 4\ntcall tmp1\nendp\n"
            p.write_text("proc loc_10104460\n" + original)
            (root / "seg02_data.llinc").write_text("dlabel loc_104D3E38\n")
            module.wrap(root)
            output = p.read_text()
            self.assertEqual(output.count("proc loc_10104460\n"), 1)
            self.assertIn("proc client_CombatBitsOrig global c_client_CombatBitsOrig\n" + original, output)
            self.assertIn("call bl_client_CombatBits $", output)
            self.assertIn("mov eax, loc_104D3E38", output)
            with self.assertRaises(ValueError):
                module.wrap(root)

    def test_missing_layout(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "client.llasm").write_text("proc loc_10104460\nendp\n")
            with self.assertRaises(ValueError):
                module.wrap(root)


if __name__ == "__main__":
    unittest.main()

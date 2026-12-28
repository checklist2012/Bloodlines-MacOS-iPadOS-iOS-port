import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("wrap", Path(__file__).resolve().parents[1] / "tools/wrap_gameplay.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class TestWrap(unittest.TestCase):
    def test_wrappers(self):
        for name, hooks in module.HOOKS.items():
            with tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                main = root / (name + ".llasm")
                main.write_text("include seg01_code.llinc\n")
                code = root / "seg01_code.llinc"
                original = "mov eax, 1\nPOP tmp1\ntcall tmp1\nendp\n"
                code.write_text("".join(f"proc loc_{address}\n{original}" for address, _, _ in hooks))
                (root / "seg02_data.llinc").write_text("dlabel loc_1073A2DC\ndlabel loc_105E8588\n")
                module.wrap(root, name)
                output = code.read_text()
                for address, hook, args in hooks:
                    self.assertIn(f"proc loc_{address}\ncall bl_{hook} $", output)
                    self.assertIn(f"proc {hook}Orig global c_{hook}Orig\n" + original, output)
                    if args:
                        self.assertIn(f"call bl_{hook} $\nPOP tmp1\nadd esp, esp, {args}", output)
                with self.assertRaises(ValueError):
                    module.wrap(root, name)

    def test_missing_layout_fails_without_writing(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            p = root / "client.llasm"
            s = "proc loc_10106240\nendp\n"
            p.write_text(s)
            with self.assertRaises(ValueError):
                module.wrap(root, "client")
            self.assertEqual(p.read_text(), s)


if __name__ == "__main__":
    unittest.main()

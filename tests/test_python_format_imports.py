import importlib.util
import pathlib
import unittest
import tempfile
from unittest.mock import patch

root = pathlib.Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("gen_extern", root / "tools/gen_extern.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

class PythonFormatImports(unittest.TestCase):
    def test_only_python_string_formats(self):
        for name, sym in mod.PYTHON_FORMAT_IMPORTS.items():
            self.assertEqual(mod.python_format_import("vampire_python21", "MSVCRT.DLL", name), sym)
            self.assertIsNone(mod.python_format_import("engine", "msvcrt.dll", name))
            self.assertIsNone(mod.python_format_import("vampire_python21", "other.dll", name))
            wrappers = (root / "runtime/llasm/crt.llasm").read_text()
            self.assertIn(f"proc {sym} public\n        call {sym}_c $\n        Call_Asm_Return 0", wrappers)
        for name in ("malloc", "free", "fopen", "fprintf", "memcpy"):
            self.assertIsNone(mod.python_format_import("vampire_python21", "msvcrt.dll", name))

    def test_generated_import_references(self):
        imports = [("MSVCRT.dll", n) for n in ("sprintf", "vsprintf", "_snprintf", "_vsnprintf", "malloc")]
        with tempfile.TemporaryDirectory() as d:
            base = pathlib.Path(d)
            source = base / "vampire_python21.llasm"
            source.write_text("".join(f"proc {n} external\n" for _, n in imports) +
                              "proc loc_10000000\ntcall sprintf\nendp\n"
                              "datasegment t\ndaddr _vsnprintf\nendd\n")
            with patch.object(mod, "pe_tables", return_value=([], imports)), patch.object(
                    mod.sys, "argv", ["gen_extern.py", d, source.name, "vampire_python21", "test.pe"]):
                self.assertEqual(mod.main(), None)
            text = source.read_text()
            self.assertIn("tcall bl_python_sprintf", text)
            self.assertIn("daddr bl_python_vsnprintf", text)
            self.assertIn("proc msvcrt_malloc external", text)
            self.assertNotIn("proc msvcrt_sprintf", text)

if __name__ == "__main__":
    unittest.main()

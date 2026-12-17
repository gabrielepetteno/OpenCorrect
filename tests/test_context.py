"""Small synthetic corpus, no network or private input."""
import importlib.util
import unittest
from pathlib import Path

class ContextTest(unittest.TestCase):
    def test_training_split_and_backoff(self):
        path = Path(__file__).resolve().parents[1] / "tools/dictionaries/build_context.py"
        spec = importlib.util.spec_from_file_location("build_context", path)
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        vocab = "a casa oggi domani presto torno resto sempre ora".split()
        lines = [f"{i*10}\tita\tTorno a casa." for i in range(10)]
        for n in range(1, 10):
            lines.extend(f"{n}\tita\tTorno a {end}." for end in ("oggi", "domani", "presto", "casa"))
        lines.extend(["19\teng\tTorno a casa.", "21\tita\tTorno a, casa."])
        rows, held = mod.train(lines, vocab)
        self.assertIn("Torno a casa.", held)
        self.assertIn((6, 1), rows)
        self.assertNotIn(2, rows[6, 1])
        self.assertEqual(len(set(rows[0, 1])), 3)

if __name__ == "__main__":
    unittest.main()

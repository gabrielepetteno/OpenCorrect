"""Validate the actual multi-resolution Windows icon assets without a GUI."""
from pathlib import Path
import struct
import unittest

ROOT = Path(__file__).resolve().parents[1]


class TrayIcons(unittest.TestCase):
    def test_variants(self):
        variants = []
        resources = (ROOT / "src/tray/resource.rc").read_text(encoding="utf-8")
        for name in ("PredictiveInput.ico", "OpenCorrectPaused.ico"):
            self.assertIn(name, resources)
            data = (ROOT / "resources/icons" / name).read_bytes()
            reserved, kind, count = struct.unpack_from("<HHH", data)
            self.assertEqual((reserved, kind), (0, 1))
            sizes = {}
            for i in range(count):
                w, h, _, _, planes, bits, length, offset = struct.unpack_from("<4B2H2I", data, 6 + 16*i)
                self.assertEqual((w, planes, bits), (h, 1, 32))
                frame = data[offset:offset+length]
                self.assertEqual(len(frame), length)
                self.assertEqual(frame[:8], b"\x89PNG\r\n\x1a\n")
                self.assertEqual(struct.unpack_from(">II", frame, 16), (w or 256, h or 256))
                self.assertEqual(frame[25], 6)  # RGBA
                sizes[w or 256] = frame
            self.assertTrue({16, 20, 24, 32, 40, 48, 64, 256} <= sizes.keys())
            variants.append(sizes)
        self.assertEqual(variants[0].keys(), variants[1].keys())
        for size, frame in variants[0].items():
            self.assertNotEqual(frame, variants[1][size])


if __name__ == "__main__":
    unittest.main()

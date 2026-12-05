import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_version_bump as c


class Tests(unittest.TestCase):
    def test_read_version(self):
        text = 'substitutions:\n  name: cr-box\n  version: "1.0.0"\n'
        self.assertEqual(c.read_version(text), "1.0.0")

    def test_parse(self):
        self.assertGreater(c.parse("v1.0.10"), c.parse("1.0.9"))
        with self.assertRaises(ValueError):
            c.parse("1.0")

    def test_is_firmware_path(self):
        for p in ["cr-box.yaml", "packages/network-wifi.yaml",
                  "components/cr_fans/cr_fans.cpp"]:
            self.assertTrue(c.is_firmware_path(p), p)
        for p in ["README.md", "docs/x.md", "tests/a.cpp",
                  ".github/workflows/ci.yml", "static/index.html",
                  "scripts/check_version_bump.py"]:
            self.assertFalse(c.is_firmware_path(p), p)

    def test_check(self):
        self.assertIsNone(c.check(["README.md"], "1.0.0", "v1.0.0"))
        self.assertIn("1.0.0", c.check(["cr-box.yaml"], "1.0.0", "v1.0.0"))
        self.assertIsNone(c.check(["cr-box.yaml"], "1.0.1", "v1.0.0"))
        self.assertIsNone(c.check(["cr-box.yaml"], "1.0.0", None))


if __name__ == "__main__":
    unittest.main()

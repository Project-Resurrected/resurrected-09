import subprocess
import tempfile
import unittest
from pathlib import Path

import build_stamp as bs


class BuildStampTest(unittest.TestCase):
    def test_describe_ties_dll_to_commit(self):
        with tempfile.TemporaryDirectory() as d:
            d = Path(d)
            subprocess.run(["git", "-C", str(d), "init", "-q"], check=True)
            (d / "f").write_text("x")
            subprocess.run(["git", "-C", str(d), "add", "f"], check=True)
            subprocess.run(["git", "-C", str(d), "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-qm", "c"], check=True)
            (d / "a.dll").write_bytes(b"abc")
            (d / "b.dll").write_bytes(b"abc")
            line = bs.describe(d / "a.dll", d / "b.dll", d)
            self.assertIn(bs.git(d, "rev-parse", "HEAD"), line)
            self.assertIn(bs.sha256(d / "a.dll"), line)
            self.assertIn("same DLL", line)
            self.assertNotIn("dirty", line)
            (d / "b.dll").write_bytes(b"abd")
            (d / "f").write_text("y")
            line = bs.describe(d / "a.dll", d / "b.dll", d)
            self.assertIn("DIFFERENT DLL", line)
            self.assertIn("dirty tree", line)


if __name__ == "__main__":
    unittest.main()

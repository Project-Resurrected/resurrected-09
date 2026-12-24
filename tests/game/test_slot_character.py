import tempfile
import unittest
from pathlib import Path

import test_skill_batch_checks  # puts the toolkit on the path

if test_skill_batch_checks.c:
    import slot_character


@unittest.skipIf(test_skill_batch_checks.c is None, "toolkit not found")
class FilesKeptTest(unittest.TestCase):
    def test_the_character_is_put_back_after_a_failure(self):
        with tempfile.TemporaryDirectory() as d:
            d = Path(d)
            (d / "testama.d2s").write_bytes(b"save")
            (d / "testama.d2rl").write_bytes(b"side")
            (d / "other.d2s").write_bytes(b"other")
            with self.assertRaises(RuntimeError), slot_character.files_kept(d / "testama.d2s") as copy:
                (d / "testama.d2s").write_bytes(b"played")
                (d / "testama.d2rl").unlink()
                (d / "testama.map").write_bytes(b"new")
                (d / "other.d2s").write_bytes(b"changed")
                raise RuntimeError
            self.assertEqual({f.name: f.read_bytes() for f in d.iterdir()},
                             {"testama.d2s": b"save", "testama.d2rl": b"side", "other.d2s": b"changed"})
            self.assertFalse(copy.exists())


if __name__ == "__main__":
    unittest.main()

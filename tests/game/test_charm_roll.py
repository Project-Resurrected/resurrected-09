"""Unit test of the testtreasure file reader (#61):  python -m unittest discover -s tests/game"""
import unittest

from charm_roll import HIGH, is_charm, read_drops, tally

FILE = ("idx\tname\tlevel\tmodtype\tcat\n"
        "0\tGrand Charm\t87\tmag\t0\n"
        "1\tRing\t87\tuni\t0\n"
        "2\tSmall Charm\t87\tmag\t0\n"
        "3\tCrown\t87\trar\t0\n"
        "4\tcm1\t87\tmag\t0\n"
        "5\tBattle Axe\t87\tset\t0\n"
        "\n")


class CharmRollReaderTest(unittest.TestCase):
    def test_reads_names_and_qualities(self):
        drops = read_drops(FILE)
        self.assertEqual(len(drops), 6)
        self.assertEqual(drops[0], ("Grand Charm", "mag"))

    def test_short_line_fails(self):
        with self.assertRaisesRegex(ValueError, "1 line"):
            read_drops(FILE + "short\tline\n")

    def test_charm_names(self):
        for name in ("Small Charm", "Grand Charm of Life", "Annihilus", "Hellfire Torch", "Gheed's Fortune", "cm2"):
            self.assertTrue(is_charm(name), name)
        for name in ("Crown", "Amulet", "cm4", "Ring"):
            self.assertFalse(is_charm(name), name)

    def test_tally_splits_charms_from_the_rest(self):
        charms, other, names = tally(read_drops(FILE))
        self.assertEqual(dict(charms), {"mag": 3})
        self.assertEqual(dict(other), {"uni": 1, "rar": 1, "set": 1})
        self.assertEqual(names["Grand Charm"], 1)
        self.assertTrue(HIGH >= {"rar", "set", "uni"})

    def test_a_non_magic_charm_is_counted_as_such(self):
        charms, _, _ = tally(read_drops(FILE + "6\tGrand Charm\t87\tuni\t0\n"))
        self.assertEqual(dict(charms), {"mag": 3, "uni": 1})


if __name__ == "__main__":
    unittest.main()

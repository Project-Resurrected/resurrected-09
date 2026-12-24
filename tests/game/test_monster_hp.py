import unittest

import monster_hp as mh


class MonsterHpTest(unittest.TestCase):
    def test_table(self):
        self.assertEqual([mh.percent(n) for n in range(1, 9)], [0, 100, 200, 275, 350, 425, 475, 525])

    def test_zero_reads_as_one_and_nine_adds_nothing(self):
        self.assertEqual(mh.percent(0), 0)
        self.assertEqual(mh.percent(9), 525)
        self.assertEqual(mh.percent(10), 575)

    def test_experience(self):
        self.assertEqual([mh.exp_percent(n) for n in range(0, 11)], [0, 0, 75, 150, 225, 275, 300, 325, 350, 350, 355])

    def test_life(self):
        self.assertEqual(mh.life(80, 1), 80)
        self.assertEqual(mh.life(80, 3), 240)
        self.assertEqual(mh.life(80, 8), 80 + 80 * 525 // 100)
        self.assertEqual(mh.life(55, 4), 55 + 55 * 275 // 100)

    def test_possible(self):
        self.assertEqual(mh.possible(55, 80, 1), set(range(55, 81)))
        self.assertTrue(all(v % 3 == 0 for v in mh.possible(55, 80, 3)))
        self.assertEqual(len(mh.possible(55, 80, 8)), 26)


if __name__ == "__main__":
    unittest.main()

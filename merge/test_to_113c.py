"""to_113c: 1.09d -> 1.13c-shaped -> 1.09d gives the 1.09d tables back, except the column map's drop columns."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import column_map as M  # noqa: E402

# Byte fields in 1.09d's loaders (field type 4: uniqueitems D2Common 0x6fd4fb70, setitems 0x6fd50560), so a blank cell
# loads as 0. The flags come back as 0 where 1.09d left them blank.
BLANK_IS_ZERO = {("uniqueitems", "transform"), ("uniqueitems", "invtransform"), ("uniqueitems", "transformcolor"),
                 ("setitems", "transformcolor")}

def differences(t9: dict, again: dict, column_map: dict) -> list[str]:
    out = []
    for name, src in sorted(t9.items()):
        got = again[name]
        if len(got.rows) != len(src.rows):
            out.append(f"{name}: {len(src.rows)} rows came back as {len(got.rows)}")
            continue
        cols = column_map["tables"][name]["columns"]
        for i, col in enumerate(src.header):
            if not col or cols[col]["kind"] == "drop":  # every copy of a repeated name counts
                continue
            bad, zero = [], (name, col) in BLANK_IS_ZERO
            for n, (a, b) in enumerate(zip(src.rows, got.rows)):
                if not src.is_record(a) and i > 0:  # separator rows ("Expansion") are not records: only their key counts
                    continue
                x, y = (a[i] if i < len(a) else ""), b[i]
                if zero:
                    x, y = x or "0", y or "0"
                if x != y and (x.strip() or y.strip()):  # a whitespace-only cell is a blank one
                    bad.append(f"row {n} {x!r} -> {y!r}")
            if bad:
                k = src.header[:i].count(col)
                out.append(f"{name}.{col}{f' copy {k + 1}' if k else ''}: {len(bad)} cells, e.g. {', '.join(bad[:3])}")
    return out


@unittest.skipUnless(M.TOOLKIT and (M.TOOLKIT / "modkit" / "tsv.py").exists(), "d2rAI-toolkit not on this machine")
class LookupTests(unittest.TestCase):
    def test_a_lookup_that_merges_two_values_cannot_be_reversed(self):
        import to_113c as C
        lk = C.Lookup("t", {"aura": "", "none": ""})
        self.assertEqual(lk.fwd("aura"), "")
        with self.assertRaises(C.stage.MapError):
            lk.inv("")

    def test_references_by_row_number(self):
        import to_113c as C
        lk = C.refs("skills row", ["Attack", "Kick"], "0")
        self.assertEqual([lk.fwd("1"), lk.fwd("0")], ["Kick", ""])
        self.assertEqual([lk.inv("Kick"), lk.inv("")], ["1", "0"])
        with self.assertRaises(C.stage.MapError):
            lk.fwd("7")

    def test_ai_slot_map(self):
        import to_113c as C
        slot = lambda ai, p: dict(zip(C.AIP_TARGETS, C.ai_params(C.SLOT_MAP.get(ai), p)))  # noqa: E731
        skel = slot("Skeleton", ["10", "75", "15", "50", "0"])
        self.assertEqual([skel["aip1"], skel["aip2"], skel["aip3"], skel["aip3(H)"], skel["aip5"]], ["10", "15", "75", "75", "0"])
        hawk = slot("BloodHawk", ["0"] * 5)  # 1.09d hard-codes these; its params are all 0
        self.assertEqual([hawk["aip1"], hawk["aip2"], hawk["aip4"], hawk["aip5(N)"]], ["30", "89", "50", "100"])  # aip1: 1.09d's constant 30%; aip2: 89% vel -50
        self.assertEqual(slot("Arach", ["1", "2", "3", "4", "5"])["aip2"], "3")  # 1.09d reads P3 where D2R reads aip2
        zombie = slot("Zombie", ["5", "60", "40", "0", "0"])
        self.assertEqual([zombie[f"aip2{d}"] for d in C.DIFF], ["5", "10", "15"])  # range +5 per difficulty
        self.assertEqual([zombie[f"aip1{d}"] for d in C.DIFF], ["60", "70", "80"])  # P2 + 10 per difficulty
        self.assertEqual([slot("Brute", ["75", "30", "0", "0", "0"])[f"aip4{d}"] for d in C.DIFF], ["70"] * 3)  # 100-P2
        thorn, other = slot("ThornHulk", ["1"] * 5), slot("Skeleton", ["1"] * 5)
        self.assertEqual([thorn["aip6"], other["aip6"]], ["5", ""])  # past aip5: blank unless set; keep_slots fills it
        self.assertEqual(C.ai_params(C.SLOT_MAP["Zombie"], ["5", "60", "40", "0", "0"])[-1], "5,60,40,0,0")  # for the way back
        self.assertEqual(slot("Trap-Missile", ["1"] * 5)["aip3"], "")  # keep: keep_slots fills it from 1.13c
        self.assertEqual([slot("Swarm", ["0"] * 5)[f"aip3{d}"] for d in C.DIFF], ["50"] * 3)  # 1.09d's constant, every difficulty
        self.assertEqual([slot("Mosquito", ["2", "4", "40", "40", "0"])[f"aip5{d}"] for d in C.DIFF], ["5"] * 3)  # 1.09d's constant (#354)
        self.assertEqual(slot("GargoyleTrap", ["24", "20", "12", "0", "0"])["aip4"], "12")  # P3 is both waits (#354)
        plain = C.ai_params(None, ["1", "2", "", "4", "5"])
        self.assertEqual((plain[:3], plain[6:9], plain[-1]), (["1"] * 3, [""] * 3, ""))  # an AI it does not name: the copy

    def test_srcdam_units(self):
        import to_113c as C
        self.assertEqual([C.times16("6"), C.times16("-1"), C.by16("96")], ["96", "-1", "6"])
        with self.assertRaises(C.stage.MapError):
            C.by16("100")


@unittest.skipUnless(M.installs_present(), "1.09d reference install, 1.13c patch or the toolkit not on this machine")
class RoundTripTests(unittest.TestCase):
    def test_109d_comes_back_except_drop_columns(self):
        import to_113c as C
        ex = M.extract()
        t9, t13 = C.tables(ex["y109"]), C.tables(ex["y113"])
        out = C.forward(t9, t13)
        self.assertEqual(differences(t9, C.back(out, t9, t13), C.MAP), [])

    def test_the_known_conversions(self):
        import to_113c as C
        ex = M.extract()
        t9, t13 = C.tables(ex["y109"]), C.tables(ex["y113"])
        out = C.forward(t9, t13)
        sk = out["skills"]
        self.assertEqual(sk.get(sk.need("Multiple Shot", "skill"), "SrcDam"), "96")  # 1.09d 6 eighths
        self.assertIn("Angelical Raiment", {r[0] for r in out["sets"].records()})
        skill = {r[sk.col("Id")]: r[0] for r in sk.records()}
        self.assertEqual([skill["311"], skill["312"]], ["mon inferno sentry", "mon death sentry"])  # 1.10's rename
        # #188: skills.State1-3 are form codes (1 wolf, 2 bear), not states rows (1 freeze, 2 poison)
        cell = lambda name, c: sk.get(sk.need(name, "skill"), c)  # noqa: E731
        self.assertEqual([cell("Feral Rage", f"State{i}") for i in (1, 2, 3)], ["wolf", "", ""])
        self.assertEqual([cell("Maul", f"State{i}") for i in (1, 2, 3)], ["bear", "", ""])
        self.assertEqual([cell("Hunger", f"State{i}") for i in (1, 2, 3)], ["wolf", "bear", ""])
        self.assertEqual([cell("Attack", f"State{i}") for i in (1, 2, 3)], ["", "wolf", "bear"])
        ms9 = t9["monstats"]
        sentry = ms9.find("Inferno Sentry")
        self.assertEqual(out["monstats"].get(out["monstats"].records()[ms9.records().index(sentry)], "Skill1"), "mon inferno sentry")
        isc, isc13 = out["itemstatcost"], t13["itemstatcost"]
        op13 = {r[isc13.col("ID")]: r[isc13.col("op")] for r in isc13.records()}
        mine = {r[isc.col("ID")]: r[isc.col("op")] for r in isc.records() if r[isc.col("op")]}
        self.assertEqual(len(mine), 77)
        self.assertEqual({k: v for k, v in mine.items() if op13.get(k) and op13[k] != v}, {})  # 1.10's op where it has one
        for name, col in [("armor", "mindam"), ("armor", "maxdam"), ("automap", "Type2"), ("chartemplate", "SkillName")]:
            self.assertEqual(out[name].header.count(col), t13[name].header.count(col), f"{name}.{col}")
        ct = out["chartemplate"].header
        self.assertEqual([ct[i + 1] for i, c in enumerate(ct) if c == "SkillName"], [f"Skill{n}" for n in range(1, 10)])
        ms = out["monstats"]
        self.assertEqual(ms.get(ms.records()[0], "minHP"), t9["monstats"].get(t9["monstats"].records()[0], "MinHP"))
        # #93: BaseId is an AI-table index. Each value pairs with one AI, and every converted row's AI is 1.13c's own
        pairing = C.MAP["value_maps"]["monstats.BaseId"]
        self.assertEqual((len(pairing), {v["agree"] for v in pairing.values()}), (265, {1.0}))
        m13 = t13["monstats"]
        self.assertEqual([ms.get(r, "AI") for r in ms.records()], [m13.get(r, "AI") for r in m13.records()][:len(ms.records())])
        self.assertNotIn("BaseId", ms.header)  # D2R keeps its own
        rows = list(zip(t9["monstats"].records(), ms.records(), m13.records()))
        for a, b, c in rows:
            ai = ms.get(b, "AI")
            if ai == "Skeleton":
                self.assertEqual(ms.get(b, "aip3"), t9["monstats"].get(a, "AIParam2"))
            if ai == "DoomKnight":  # 1.09d's hard-coded 90, on every difficulty (D2R has it on Normal only)
                self.assertEqual([ms.get(b, f"aip1{d}") for d in C.DIFF], ["90"] * 3)
            if ai in ("Trap-Missile", "Trap-Nova"):  # keep: 1.13c's cell
                self.assertEqual([ms.get(b, f"aip3{d}") for d in C.DIFF], [m13.get(c, f"aip3{d}") for d in C.DIFF])
            if "aip6" not in C.SLOT_MAP.get(ai, {}):  # no AIParam6 in 1.09d: 1.13c's
                self.assertEqual(ms.get(b, "aip6"), m13.get(c, "aip6"))
        self.assertIn("Skeleton", {ms.get(b, "AI") for _, b, _ in rows})


if __name__ == "__main__":
    unittest.main()

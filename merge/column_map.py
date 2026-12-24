"""Regenerate the 1.09d -> 1.13c excel column map (109d-to-113c-column-map.json and .tsv, beside this file).

Run `python merge/column_map.py`; never hand-edit the map. Change a curated rule in `build` and rerun. Sources: merge/README.md.
"""
import hashlib
import json
import os
import re
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASELINE = json.loads((HERE.parent / "09-baseline.json").read_text(encoding="utf-8"))
PATCH_113C = "b976e7847dda696f54198a9477819f96579c4894f54381c72afb4937e919e0a9"  # 1.13c Patch_D2.mpq
# d2rAI-toolkit's MPQ reader (shared/classic_import), found by the toolkit finder and checked against toolkit.version
sys.path.insert(0, str(HERE.parent))
import toolkit_boot  # noqa: E402

try:
    TOOLKIT, TOOLKIT_ERROR = toolkit_boot.find(HERE), None
except toolkit_boot.ToolkitUnavailable as e:  # importers (the tests) skip; the scripts exit in require_toolkit()
    TOOLKIT, TOOLKIT_ERROR = None, str(e)
# The d2-patches folder: D2_PATCHES, else the one beside the toolkit.
PATCHES = Path(os.environ.get("D2_PATCHES") or (TOOLKIT or HERE.parent).parent / "d2-patches")
I109, I113 = PATCHES / "LoD" / "1.09d", PATCHES / "LoD" / "1.13c"
MPQ_READER = TOOLKIT and TOOLKIT / "shared" / "classic_import" / "mpq.py"
EXCEL = "data\\global\\excel\\"
JSON_OUT, TSV_OUT = HERE / "109d-to-113c-column-map.json", HERE / "109d-to-113c-column-map.tsv"
# No listfile names the excel folder, so every known table name is probed as .txt and .bin.
KNOWN = """aiparms arena armtype armor automagic automap belts bodylocs books charstats chartemplate colors compcode composit
cubemain cubemod cubetype difficultylevels elemtypes events experience gamble gems hiredesc hireling hitclass inventory itemratio
itemstatcost itemtypes leveldefs levels lowqualityitems lvlmaze lvlprest lvlsub lvltypes lvlwarp magicprefix magicsuffix misc
misscalc missiles monai monequip monitempercent monlvl monmode monname monplace monpreset monprop monseq monsounds monstats
monstats2 montype monumod npc objects objgroup objmode objtype objpreset overlay pettype playerclass plrmode plrtype properties qualityitems
rareprefix raresuffix runes setitems sets shrines skillcalc skilldesc skills soundenviron sounds states storepage superuniques
treasureclass treasureclassex uniqueappellation uniqueitems uniqueprefix uniquesuffix uniquetitle weaponclass weapons
wanderingmon skilltree misscode itemscode""".split()
# 1.13c's patch ships only .bin for these: table -> (item-type slot offset in a 1.09d record, in a 1.13c record, slot count:
# itype1-7 + etypes). 1.10 widened the slots from bytes to words; nothing else in the record changed.
AFFIX = {"automagic": (105, 106, 12), "rareprefix": (16, 16, 11), "raresuffix": (16, 16, 11)}
# ai-slot-map.tsv: a slot, and a value: an expression in the 1.09d AIParams P1-P5 and the difficulty d (0 Normal, 1 Nightmare, 2 Hell)
SLOT, VALUE = re.compile(r"aip[1-8]"), re.compile(r"(\d+|P[1-5]|\d+\*d)([+-](\d+|P[1-5]|\d+\*d))*")


def require_toolkit() -> Path:
    if TOOLKIT is None:
        sys.exit(f"error: {TOOLKIT_ERROR}")
    return TOOLKIT


def installs_present() -> bool:
    return TOOLKIT is not None and all(p.exists() for p in (*(I109 / n for n in ("Patch_D2.mpq", "d2exp.mpq", "d2data.mpq")),
                                    I113 / "Patch_D2.mpq", MPQ_READER))


def checked(path: Path, want: str) -> Path:
    got = hashlib.sha256(path.read_bytes()).hexdigest()
    if got != want:
        sys.exit(f"{path}: SHA-256 {got} is not the recorded {want}")
    return path


def stack(paths: list[Path]) -> dict[str, bytes]:
    """Excel files by name, read as the game does: the first archive (highest priority) that has a file wins."""
    sys.path.insert(0, str(require_toolkit()))
    from shared.classic_import.mpq import Archive
    arcs = [Archive(p) for p in paths]
    names = {f"{k}.{e}" for k in KNOWN for e in ("txt", "bin")}
    for a in arcs:
        try:
            names |= {n.lower().replace("/", "\\").split("\\")[-1] for n in a.names() if "excel" in n.lower()}
        except KeyError:  # no listfile
            pass
    out = {}
    for n in sorted(names):
        for a in arcs:
            if a.has(EXCEL + n):
                out[n] = a.read(EXCEL + n)
                break
    return out


def records(data: bytes) -> list[bytes]:
    n = count(data)
    if not n or (len(data) - 4) % n:
        sys.exit(f"a .bin of {len(data)} bytes does not hold {n} equal records")
    size = (len(data) - 4) // n
    return [data[4 + i * size:4 + (i + 1) * size] for i in range(n)]


def widened(old: bytes, new: bytes, at_old: int, at_new: int, n: int) -> bool:
    """True if `new` is `old` with its n byte slots at at_old stored as words at at_new (0xFF = none = 0xFFFF), padding aside."""
    if any(new[at_old:at_new]):
        return False
    words = struct.pack(f"<{n}H", *(0xFFFF if v == 0xFF else v for v in old[at_old:at_old + n]))
    a, b = old[:at_old] + words + old[at_old + n:], new[:at_old] + new[at_new:]
    k = min(len(a), len(b))
    return a[:k] == b[:k] and not a[k:].strip(b"\0") and not b[k:].strip(b"\0")


def extract() -> dict[str, dict[str, bytes]]:
    a = BASELINE["archives"]
    base = [checked(I109 / n, a[n]) for n in ("d2exp.mpq", "d2data.mpq")]
    y109 = stack([checked(I109 / "Patch_D2.mpq", a["Patch_D2.mpq"])] + base)
    # 1.13c's base MPQs are 1.09d's, byte for byte (README.md), so only its patch differs.
    y113 = stack([checked(I113 / "Patch_D2.mpq", PATCH_113C)] + base)
    for t, (o9, o13, n) in AFFIX.items():
        old, new = records(y109[f"{t}.bin"]), records(y113[f"{t}.bin"])
        if len(old) != len(new) or not all(
                widened(x, y, o9, o13, n) for x, y in zip(old, new)):
            sys.exit(f"1.13c {t}.bin is no longer 1.09d's {t}.txt compiled: find 1.13c's real {t}.txt")
    return {"y109": y109, "y113": y113}


def count(data: bytes | None) -> int | None:
    return struct.unpack_from("<I", data)[0] if data else None


def build(EX: dict[str, dict[str, bytes]]) -> tuple[dict, str]:
    """The map (JSON document, TSV text) from extract()'s tables."""
    def load(v, t):
        d = EX[v].get(f"{t}.txt")
        if d is None: return None
        ls = d.decode("latin-1").replace("\r", "").split("\n")
        h = [x.strip() for x in ls[0].split("\t")]
        rows = [[c.strip() for c in l.split("\t")] for l in ls[1:] if l.strip()]
        return h, rows

    T109 = sorted(n[:-4] for n in EX["y109"] if n.endswith(".txt"))
    T113 = sorted(n[:-4] for n in EX["y113"] if n.endswith(".txt"))


    # Curated entries: table -> {1.09d column: (targets, kind, transform)}; a target "t.c" lives in another 1.13c table.
    # kinds: rename, split (one 1.09d value feeds several 1.13c columns), moved (other table), recode (same column,
    # value encoding changed), drop (no 1.13c home), restructure (row layout changed; transform says how).
    R = defaultdict(dict)
    def cur(t, col, to, kind, tr=""): R[t][col] = (to if isinstance(to, list) else ([to] if to else []), kind, tr)

    DMG = ("1.09d has 3 skill-level brackets (2-8, 9-16, 17+: D2Common 0x6fda4100 adds LevDam1 per level up to 8, LevDam2 to 16, LevDam3 "
           "after); 1.10+ has 5 (2-8, 9-16, 17-22, 23-28, 29+) and split min/max: copy bracket 3 into 4 and 5, so every level sums the same")
    for t, pfx in (("skills", ""), ("missiles", "")):
        for i in (1, 2, 3):
            cur(t, f"LevDam{i}", [f"MinLevDam{i}", f"MaxLevDam{i}"] + ([f"MinLevDam{j}" for j in (4, 5)] + [f"MaxLevDam{j}" for j in (4, 5)] if i == 3 else []), "split", DMG)
    cur("skills", "SrcDam", "SrcDam", "recode", "units: 1.09d eighths (8 = 100% weapon damage), 1.13c 128ths (128 = 100%): multiply by 16. Code: 1.09d D2Common "
        "0x6fda4185 and 0x6fdac0b1 (weapon damage * SrcDam >> 3), D2R 0x14028cd09 (>> 7)")
    cur("missiles", "SrcDamage", "SrcDamage", "recode", "units: eighths -> 128ths, multiply by 16 (-1 kept)")
    for i in (1, 2, 3):
        cur("skills", f"ELev{i}", [f"EMinLev{i}", f"EMaxLev{i}"] + ([f"EMinLev{j}" for j in (4, 5)] + [f"EMaxLev{j}" for j in (4, 5)] if i == 3 else []), "split", DMG)
        cur("missiles", f"ELev{i}", [f"MinELev{i}", f"MaxELev{i}"] + ([f"MinELev{j}" for j in (4, 5)] + [f"MaxELev{j}" for j in (4, 5)] if i == 3 else []), "split", DMG)
    for i in range(1, 7):
        cur("skills", f"Param{i} Description", f"*Param{i} Description", "rename", "comment column")
    cur("missiles", "Param1 Comment", "*param1 desc", "rename", "comment column")
    cur("missiles", "Param2 Comment", "*param2 desc", "rename", "comment column")
    for t in ("skills", "missiles"):
        for c in ("Open", "Beta"): cur(t, c, None, "drop", "dev bookkeeping flag")
    cur("missiles", "Skill", "Skill", "recode", "1.09d skills row number -> skills name (resolve via 1.09d skills.txt)")
    cur("missiles", "Missile", "Missile", "restructure", "row key: the 1.13c name of the missile in the same record (1.13c lower-cases and renames "
        "some, and keeps 1.09d's duplicate names apart); 1.09d's Id column restarts at 0 after record 384, so records pair by position")
    for c in ("Done", "What's left? - code", "What's Left - art", "effect", "leveleffect", "ClassReq", "Monster"):
        cur("skills", c, None, "drop", "comment/bookkeeping; no 1.13c column (ClassReq/Monster were editor flags)")
    cur("skills", "isaura", "aura", "rename", "")
    cur("skills", "leftskl", "leftskill", "rename", "")
    cur("skills", "SearchMonsterNear", "SearchEnemyNear", "rename", "")
    cur("skills", "SelectDead", "TargetCorpse", "rename", "best guess, unverified (all 0 in 1.09d)")
    cur("skills", "Shiver", None, "drop", "no 1.13c column; shiver behaviour is hardcoded/derived in 1.10+")
    cur("skills", "caster state", None, "drop", "empty in 1.09d")
    for i in range(1, 7):
        cur("skills", f"itemclass{i}", None, "drop",
            "1.09d weapon-class codes (bow, 1hs, !bw, xxx = none); 1.13c's itypea/b item types were rewritten per skill, so no value "
            "table exists: D2R's restrictions stay (docs/differences.md, not yet)")
    for c in ("SkillPage", "SkillRow", "SkillColumn", "IconCel"):
        cur("skills", c, f"skilldesc.{c}", "moved", "row: skilldesc named by 1.13c's skills.skilldesc for the skill (else its name); a name an earlier skill took gets ' #<Id>'")
    cur("skills", "anim", ["anim", "*anim 1.09d"], "recode", "value_maps['skills.anim']: 1.09d mode words -> plrmode codes. Several words share a code "
        "(a1/attack, aura/none), so the 1.09d word also goes to the comment column")
    cur("skills", "monanim", ["monanim", "*monanim 1.09d"], "recode", "value_maps['skills.monanim']: 1.09d mode words -> monmode codes; a1/attack share A1, "
        "so the 1.09d word also goes to the comment column")
    for i in (1, 2, 3):
        cur("skills", f"State{i}", f"State{i}", "recode",
            "1.09d form code (0 = none, 1 = wolf, 2 = bear), not a states row number -> the form's states name (#188)")
    cur("skills", "skill", "skill", "recode", "row key: 1.13c's name of the same record (same Id). 1.10 renamed 311 inferno sentry -> "
        "mon inferno sentry and 312 death sentry -> mon death sentry, which differ from the assassin's Inferno/Death Sentry only "
        "in case; every reference to a skill (row number or name) takes the 1.13c name too")
    cur("skills", "reqskill1", "reqskill1", "recode", "same encoding (skill name), renamed as skills.skill")

    # monstats: graphics columns moved to monstats2, AI/element/resist renames, absolute stats kept as is
    ABS = "1.09d absolute value, kept as is (option C, the owner's decision through the orchestrator, recorded in PR #72): D2R reads this column as a monlvl percent, so 09-rules' "
    ABS += "monster-init hook (#59) must apply it as absolute. A percent cannot hold it: monlvl bases exceed 100, so one percent step is more than one point"
    MS2 = {"SizeX": "SizeX", "SizeY": "SizeY", "Height": "Height", "OverlayHeight": "OverlayHeight", "MeleeRng": "MeleeRng",
           "BaseW": "BaseW", "HitClass": "HitClass", "TotalPieces": "TotalPieces", "PixHeight": "pixHeight",
           "NoMap": "noMap", "NoOverlays": "noOvly", "IsSel": "isSel", "IsSel2": "alSel", "NeverSel": "noSel",
           "CorpseSel": "corpseSel", "IsAtt": "isAtt", "IsCritter": "critter", "Bleed": "Bleed", "Shadow": "Shadow",
           "Light": "Light", "NoUniqueShift": "noUniqueShift", "CompositeDeath": "compositeDeath", "LightR": "light-r",
           "LightG": "light-g", "LightB": "light-b", "Soft": "soft", "Heart": "Heart", "BodyPart": "BodyPart",
           "Restore": "restore", "DeadCollision": "deadCol", "UnflatDead": "unflatDead", "BloodLocal": "localBlood",
           "NoGfxHitTest": "noGfxHitTest", "HitTestTop": "htTop", "HitTestLeft": "htLeft", "HitTestWidth": "htWidth",
           "HitTestHeight": "htHeight", "AutomapCel": "automapCel", "ObjectCollision": "objCol", "Inert": "inert",
           "eSpawnCol": "spawnCol", "eLarge": "large", "eSmall": "small"}
    for p in "HD TR LG RA LA RH LH SH S1 S2 S3 S4 S5 S6 S7 S8".split(): MS2[p] = p
    for m, c in zip("DH N W GH A1 A2 B C S1 S2 S3 S4 DD KB SQ RN".split(), "DT NU WL GH A1 A2 BL SC S1 S2 S3 S4 DD KB SQ RN".split()):
        MS2[f"Mode{m}"] = f"m{c}"
    for m, c in (("A1Move", "A1mv"), ("A2Move", "A2mv"), ("S1Move", "S1mv"), ("S2Move", "S2mv"), ("S3Move", "S3mv"), ("S4Move", "S4mv"), ("Cmove", "SCmv")):
        MS2[m] = c
    for k, v in MS2.items(): cur("monstats", k, f"monstats2.{v}", "moved", "row: monstats2 named by monstats.MonStatsEx (= monstats Id)")
    cur("monstats", "Class", "NameStr", "rename", "1.09d display name; 1.13c NameStr is a string-table key (values match 99.6%)")
    cur("monstats", "Descriptor", "DescStr", "rename", "")
    cur("monstats", "Type", None, "drop", "comment: 1.09d's monstats loader (D2Common 0x6fd5ad40) has no Type field (Class, Descriptor, BaseId, ...)")
    cur("monstats", "BaseId", ["AI", "*BaseId 1.09d"], "recode", "1.09d AI-table index (the loader D2Common 0x6fd5ad40 reads it into "
        "record +0x168; 266 records), not a monstats row: value_maps['monstats.BaseId'] -> AI (the D2R AI of the rows that hold it; "
        "rows pair by position). D2R keeps its own BaseId; the 1.09d value goes to the comment column (#93)")
    cur("monstats", "PopulateId", None, "drop", "1.09d row index of the populate chain; 1.13c uses NextInClass/hcIdx")
    cur("monstats", "namco", None, "drop", "comment")
    for c in ("Spawned", "Beta", "ClientOnly", "CanStealFrom", "SpawnComponents", "Switch"):
        cur("monstats", c, None, "drop", "no 1.13c column")
    cur("monstats", "IsNPC", "npc", "rename", "")
    cur("monstats", "DeathDamage", "deathDmg", "rename", "")
    for a, b in (("eLUndead", "lUndead"), ("eHUndead", "hUndead"), ("eDemon", "demon"), ("eFlying", "flying"),
                 ("eOpenDoors", "opendoors"), ("eBoss", "boss")):
        cur("monstats", a, b, "rename", "")
    cur("monstats", "eMagicUsing", None, "drop", "no 1.13c column")
    # The AI slot map (curated from docs/research/monster-ai-functions.tsv; AIs it does not name keep the plain copy)
    SLOTS = defaultdict(dict)
    for line in (HERE / "ai-slot-map.tsv").read_text(encoding="utf-8").splitlines()[1:]:
        ai, slot, value, _ = line.split("\t")
        if not SLOT.fullmatch(slot) or not (value == "keep" or VALUE.fullmatch(value)) or slot in SLOTS[ai]:
            sys.exit(f"ai-slot-map.tsv: bad or repeated line {line!r}")
        SLOTS[ai][slot] = value
    top = max(int(s[3:]) for v in SLOTS.values() for s in v)
    cur("monstats", "AIParam1", [f"aip{s}{d}" for s in range(1, top + 1) for d in ("", "(N)", "(H)")] + ["*AIParams 1.09d"], "recode",
        "all five AIParams -> aip1-aip%d per difficulty by value_maps['monstats.AIParam'] (the AI slot map, merge/ai-slot-map.tsv; "
        "AI from BaseId): an AI it names takes each slot it lists from a 1.09d AIParam, a constant or a difficulty formula, or "
        "keeps 1.13c's cell, and AIParam1-5 go to the comment column; any other slot, and every AI it does not name, is the "
        "plain copy AIParamN -> aipN, aipN(N), aipN(H) (#93)" % top)
    for i in range(2, 6):
        cur("monstats", f"AIParam{i}", None, "recode", "converted with AIParam1 (the AI slot map)")
    cur("monstats", "Comment", None, "drop", "comment (5 duplicate columns)")
    for i in range(1, 6):
        cur("monstats", f"Skill{i}", f"Skill{i}", "recode", "1.09d skills row number -> skills name")
        cur("monstats", f"Skill{i}Seq", [f"Sk{i}mode", f"*Skill{i}Seq 1.09d"], "recode", "value_maps['monstats.SkillSeq'] (all 5 slots pooled): 1.09d hardcoded sequence "
            "number -> monmode code or monseq sequence name, the most common pair; two numbers corrected by patches (docs/differences.md), so the number also goes to the comment column")
        cur("monstats", f"Skill{i}Lvl", f"Sk{i}lvl", "rename", "")
    for m in "A1 A2 S1 S2 S3 S4 C SQ".split():
        cur("monstats", f"Miss{m}", [f"Miss{m}", "*invalid refs 1.09d"], "recode", "1.09d missiles row number (65535 = none) -> missiles name "
            "(blank = none). A number past the last missile (one cell: VH MissA1 65536, a dword, so no missile) is blank too, and goes to the comment column")
    for e, n in (("Damage", "Dm"), ("Magic", "Ma"), ("Fire", "Fi"), ("Light", "Li"), ("Cold", "Co"), ("Poison", "Po")):
        for d in ("", "(N)", "(H)"):
            cur("monstats", f"{e}Resist{d}", f"Res{n}{d}", "rename", "")
    for a in ("A1", "A2", "S1"):
        for d in ("", "(N)", "(H)"):
            cur("monstats", f"{a}ToHit{d}", f"{a}TH{d}", "rename", ABS)
    for c in ("ElMode", "ElType"):
        cur("monstats", c, c.replace("El", "El1"), "rename", "1.13c has 3 element slots; 1.09d's one goes in slot 1")
    for c in ("ElPct", "ElMinD", "ElMaxD", "ElDur"):
        n = c.replace("El", "El1"); cur("monstats", c, [n, f"{n}(N)", f"{n}(H)"], "split", "1.09d single value for all difficulties: copy")
    cur("monstats", "ElOver", None, "drop", "element overlay; no 1.13c column")
    for c in ("MinHP", "MaxHP", "AC", "Exp", "A1MinD", "A1MaxD", "A2MinD", "A2MaxD", "S1MinD", "S1MaxD"):
        for d in ("", "(N)", "(H)"):
            tgt = {"MinHP": "minHP", "MaxHP": "maxHP"}.get(c, c) if d == "" else c
            cur("monstats", f"{c}{d}", f"{tgt}{d}", "same" if tgt == c + d else "rename", ABS)
    cur("monstats", "SpawnPctBonus", None, "drop", "no 1.13c column")
    cur("monstats", "ToBlock", ["ToBlock", "ToBlock(N)", "ToBlock(H)"], "split", "copy per difficulty")

    # montype: same file name, unrelated content
    for c in "DT NU WL GH A1 A2 BL SC S1 S2 S3 S4 DD KB SQ RN".split():
        cur("montype", f"{c}_Dir", f"monstats2.d{c}", "moved", "1.09d montype.txt is a per-monster direction table (row = monstats row); 1.13c montype.txt is a type hierarchy")
    cur("montype", "Name", None, "drop", "row label (= monstats Class)"); cur("montype", "Token", None, "drop", "= monstats Code")

    # levels
    for i in range(1, 26):
        cur("levels", f"M{i}", [f"mon{i}", f"nmon{i}", "*unused M 1.09d"] if i <= 10 else [], "recode" if i <= 10 else "drop",
            "1.09d monstats row number -> monstats Id; 1.09d has one list, so nmon (NM/Hell list) gets a copy; M11-25 unused (max Mtot 8). "
            "A slot past Mtot is left blank and its 1.09d value goes to the comment column (one cell: Mephisto 3 M3; assumed unused, unverified)")
        cur("levels", f"U{i}", f"umon{i}" if i <= 10 else None, "recode" if i <= 10 else "drop", "monstats row number -> Id; U11-25 unused")
        cur("levels", f"S{i}", None, "drop", "1.09d 'spawned' list, 3 non-zero cells in the whole file; no 1.13c column")
    for i in range(1, 6):
        for a, b in (("C", "cmon"), ("CA", "cpct"), ("CD", "camt")):
            cur("levels", f"{a}{i}", f"{b}{i}" if i <= 4 else None, ("recode" if a == "C" else "rename") if i <= 4 else "drop",
                ("critter monstats row number -> Id" if a == "C" else "") + ("; slot 5 unused in 1.09d" if i == 5 else ""))
    cur("levels", "Mtot", None, "drop", "count of M columns; 1.13c NumMon is a different setting (how many types spawn)")
    cur("levels", "Utot", None, "drop", "count of U columns")
    for c in ("SizeX", "SizeY", "MonDen", "MonUMin", "MonUMax"):
        cur("levels", c, [c, f"{c}(N)", f"{c}(H)"], "split", "1.10 made these per difficulty: copy")

    # items
    for t in ("armor", "weapons", "misc"):
        cur(t, "sound", ["dropsound", "usesound"], "recode", f"value_maps['{t}.sound']: 1.09d item sound-class number -> sounds name")
    cur("misc", "namco", "*name", "rename", "comment column")
    cur("uniqueitems", "name", "index", "rename", "row key")
    cur("uniqueitems", "completed", "enabled", "rename", "")
    cur("uniqueitems", "beta", None, "drop", "")
    cur("uniqueitems", "Level", "lvl", "rename", ""); cur("uniqueitems", "LevelReq", "lvl req", "rename", "")
    cur("uniqueitems", "type", "*type", "rename", "comment column")
    cur("uniqueitems", "transform", None, "recode", "flag; folded into chrtransform (blank when 0)")
    cur("uniqueitems", "transformcolor", "chrtransform", "recode", "colors.txt row number -> colors code (value_maps['colors'])")
    cur("uniqueitems", "invtransform", "invtransform", "recode", "0/1 flag -> colors code (same as chrtransform when 1)")
    for i in range(1, 11):
        for a, b in (("Code", "prop"), ("Param", "par"), ("Min", "min"), ("Max", "max")):
            cur("uniqueitems", f"ItemMod{i}{a}", f"{b}{i}", "rename", "")
    cur("uniqueitems", "End", "*eol", "rename", "")
    cur("setitems", "*", None, "restructure",
        "1.09d: one row per SET with Item1-6 blocks. 1.13c: sets.txt (one row per set: name, version, level, PCode2a-5b, FCode1-8) + setitems.txt (one row per item: index=ItemN Suffix, set=Name, item=ItemN, rarity, lvl, lvl req, cost mult/add, add func=ItemN Add, prop1-2 <- INCode1-2, aprop1a-5a <- INCodeA-E). PCodeN -> sets PCodeNa; FCodeN -> sets FCodeN.")
    RS = "restructure"
    cur("setitems", "Name", ["sets.name", "set"], RS, "set name -> sets row key and every item row's set")
    cur("setitems", "version", "sets.version", RS, ""); cur("setitems", "level", ["sets.level", "lvl"], RS, "set level; items take it as lvl")
    cur("setitems", "NumItems", None, "drop", "derived (count of item blocks)")
    cur("setitems", "transform", None, RS, "flag; folded into chrtransform")
    cur("setitems", "transformcolor", "chrtransform", RS, "colors row number -> colors code, on every item row of the set")
    for n in range(1, 7):
        for a, b in (("", "item"), (" Suffix", "index"), (" Rarity", "rarity"), (" Add", "add func"), (" Lvlreq", "lvl req"),
                     (" LvlReq", "lvl req"), (" cost mult", "cost mult"), (" cost add", "cost add")):
            if f"Item{n}{a}" in load("y109", "setitems")[0]: cur("setitems", f"Item{n}{a}", b, RS, f"item {n}'s own setitems row")
        for i, (a, b) in enumerate((("Code", "prop"), ("Param", "par"), ("Min", "min"), ("Max", "max"))):
            for k in (1, 2): cur("setitems", f"I{n}{a}{k}", f"{b}{k}", RS, f"item {n}'s row; always-on property")
            for j, L in enumerate("ABCDE", 1):
                cur("setitems", f"I{n}{a}{L}", f"a{b}{j}a", RS, f"item {n}'s row; add func 2: bonus with {j + 1} set items worn; add func 1: with the set's other item {j} (in set order) "
                    "(1.09d D2Common 0x6fd97030, D2R 0x1403d62c0 and 0x1403d3670)")
    for k in range(2, 6):
        for a in ("Code", "Param", "Min", "Max"): cur("setitems", f"P{a}{k}", f"sets.P{a}{k}a", RS, f"partial set bonus at {k} items")
    for k in range(1, 7):
        for a in ("Code", "Param", "Min", "Max"): cur("setitems", f"F{a}{k}", f"sets.F{a}{k}", RS, "full set bonus")
    cur("books", "SpellOffset", "pSpell", "rename", "1.09d values are 0 (function hardcoded): take 1.13c's")
    cur("books", "SkillScrollOffset", "ScrollSkill", "rename", "1.09d 0 -> 1.13c skill name; take 1.13c's")
    cur("books", "SkillBookOffset", "BookSkill", "rename", "as ScrollSkill")
    cur("hireling", "*", None, "restructure", "1.13c doubles the rows: Version 0 (classic) and Version 100 (expansion). 1.09d's 60 rows are one set; they become the Version 100 rows (and Version 0 if classic is kept)")
    for i in range(1, 7): cur("hireling", f"ChancePerLevel{i}", f"ChancePerLvl{i}", "rename", "")
    cur("inventory", "gridRows", "gridX", "rename", "values identical (1.09d header was mislabelled)")
    cur("inventory", "gridCols", "gridY", "rename", "values identical")
    cur("itemstatcost", "Stat", "Stat", "recode", "row key: STATS_FOO -> foo; rows match by ID; several 1.09d multi-slot stats (class skill points 83-87/179-180, SINGLESKILL1-3, SKILLONATTACK1-3 ..., CHARGED_SKILL0-9) collapse into one 1.13c stat + param")
    cur("itemstatcost", "Save Bits", ["1.09-Save Bits"], "rename", "1.13c keeps 1.09's item save layout in '1.09-Save Bits' (identical values by ID); its own 'Save Bits' differs for some stats")
    cur("itemstatcost", "Save Add", ["1.09-Save Add"], "rename", "as Save Bits")
    cur("itemstatcost", "Percent", "op", "recode", "Percent=1 -> op 13 (percent of op stat1)")
    cur("itemstatcost", "Target Stat", "op stat1", "recode", "1.09d stat ID (-1 none) -> stat name")
    cur("itemstatcost", "PerLevel", "op", "recode", "PerLevel=1 -> op 2 (value * clvl >> op param)")
    cur("itemstatcost", "PerLevelShift", "op param", "rename", "")
    cur("itemstatcost", "ByTime", "op", "recode", "ByTime=1 -> op 6 (by time of day)")
    cur("itemstatcost", "ItemSpecific", "itemspecific", "rename", "case")
    for c, d in (("Done", "*done"), ("Description", "*desc"), ("Param", "*param"), ("Min", "*min"), ("Max", "*max"), ("Additional Notes", "*notes")):
        cur("properties", c, d, "rename", "comment column")
    cur("properties", "ModFuncOffset", None, "drop", "comment column: 1.09d's properties loader (D2Common 0x6fd482c0, field table "
        "{'code', type 0x10} then 'end' at 0x6fdc5404) reads only 'code', and the names in this column (ARMORCLASS, "
        "FASTESTATTACKRATE...) are in none of D2Common, D2Game or Fog. 1.09d binds each property to a function in code; "
        "D2R's func1-7/stat1-7 for the code stay, not compared (docs/differences.md)")
    cur("sounds", "Handle", "Sound", "recode", "row key: ESOUND_FOO -> foo")
    cur("states", "state", "state", "recode", "row key: STATE_FOO -> foo; every other states column is new (hardcoded in 1.09d)")
    cur("superuniques", "Class", "Class", "recode", "1.09d monstats row number -> monstats Id")
    cur("treasureclassex", "SumDrop", None, "drop", "spreadsheet calc column"); cur("treasureclassex", "Better", None, "drop", "spreadsheet calc column")
    cur("cubemain", "start day", None, "drop", "unused date gate"); cur("cubemain", "stop day", None, "drop", "unused date gate")
    cur("cubemain", "weekday", None, "drop", "unused date gate"); cur("cubemain", "term", "*eol", "rename", "")
    cur("difficultylevels", "ExtraUniqueMonsters", None, "drop", "1.09d only; no 1.13c column")
    cur("charstats", "StartSkill", "StartSkill", "recode", "1.09d skills row number (0 = none) -> skill name")
    cur("monmode", "Name", "name", "rename", "case"); cur("overlay", "Overlay", "overlay", "rename", "case/row key style changed")
    for t in ("uniqueappellation", "uniqueprefix", "uniquesuffix", "uniquetitle"):
        for i in range(1, 37): cur(t, f"MonType{i}", None, "drop", "1.09d restricted name parts to monster types; 1.13c has no restriction")

    # value maps derived from row pairs (1.09d value -> most common 1.13c value)
    def vmap(t, a, b, key=None, more=()):  # more: further (1.09d, 1.13c) column pairs pooled into the same map
        h1, r1 = load("y109", t); h2, r2 = load("y113", t); c = defaultdict(Counter)
        if key:
            k2 = {r[h2.index(key[1])].lower(): r for r in r2}
            pairs = [(r, k2.get(r[h1.index(key[0])].lower())) for r in r1]
        else:
            pairs = list(zip(r1, r2))
        for x, y in pairs:
            if y is None: continue
            for a1, b1 in ((a, b), *more):
                va = x[h1.index(a1)] if h1.index(a1) < len(x) else ""; vb = y[h2.index(b1)] if h2.index(b1) < len(y) else ""
                c[va][vb] += 1
        return {k: {"to": v.most_common(1)[0][0], "agree": round(v.most_common(1)[0][1] / sum(v.values()), 2), "n": sum(v.values())} for k, v in sorted(c.items())}
    VM = {"skills.anim": vmap("skills", "anim", "anim", ("skill", "skill")),
          "skills.monanim": vmap("skills", "monanim", "monanim", ("skill", "skill")),
          "monstats.SkillSeq": vmap("monstats", "Skill1Seq", "Sk1mode", more=[(f"Skill{i}Seq", f"Sk{i}mode") for i in range(2, 6)]),
          **{f"{t}.sound": vmap(t, "sound", "dropsound", ("code", "code")) for t in ("armor", "weapons", "misc")}}
    VM["monstats.BaseId"] = {k: v for k, v in vmap("monstats", "BaseId", "AI").items() if k}  # "": the Expansion separator row
    if bad := {k: v for k, v in VM["monstats.BaseId"].items() if v["agree"] != 1}:
        sys.exit(f"1.09d BaseId values that pair with more than one 1.13c AI: {bad}")
    ais = {v["to"] for v in VM["monstats.BaseId"].values()}
    if unknown := sorted(set(SLOTS) - ais):
        sys.exit(f"ai-slot-map.tsv names AIs no 1.09d monster has: {unknown}")
    VM["monstats.AIParam"] = {k: SLOTS[k] for k in sorted(SLOTS)}
    hc, rc = load("y113", "colors"); VM["colors"] = {str(i): r[hc.index("Code")] if "Code" in hc else r for i, r in enumerate(rc)}

    tables, tsv = {}, ["table\tcolumn_109d\ttable_113c\tcolumn_113c\tkind\ttransform"]
    for t in sorted(set(T109) | set(T113)):
        a, b = load("y109", t), load("y113", t)
        e = {"in": [v for v, x in (("1.09d", a), ("1.13c", b)) if x], "rows": {v: count(EX[k].get(f"{t}.bin")) for v, k in (("1.09d", "y109"), ("1.13c", "y113"))}}
        if a and b:
            h1, h2 = a[0], b[0]; lo2 = {x.lower(): x for x in h2}; cols = {}
            for col in dict.fromkeys(h1):
                if not col: continue
                if col in R[t]: to, kind, tr = R[t][col]
                elif col in h2: to, kind, tr = [col], "same", ""
                elif col.lower() in lo2: to, kind, tr = [lo2[col.lower()]], "rename", "case only"
                else: to, kind, tr = [], "unmapped", "REVIEW: no rule"
                cols[col] = {"to": to, "kind": kind, **({"transform": tr} if tr else {})}
                for x in (to or [""]):
                    tt, cc = (x.split(".", 1) if "." in x and x.split(".", 1)[0] in T113 else (t if x else "", x))
                    tsv.append(f"{t}\t{col}\t{tt}\t{cc}\t{kind}\t{tr}")
            if "*" in R[t]:
                e["restructure"] = R[t]["*"][2]; tsv.append(f"{t}\t*\t{t}\t*\trestructure\t{R[t]['*'][2]}")
            fed = {x for c in cols.values() for x in c["to"] if "." not in x}
            e["new_in_113c"] = [c for c in h2 if c and c not in fed]
            e["columns"] = cols
        tables[t] = e
    for t, col in [(t, c) for t in R for c in R[t]]:
        assert t in tables and (col == "*" or col in tables[t].get("columns", {})), (t, col)  # every curated rule names a real 1.09d column
    doc = {"about": "1.09d -> 1.13c excel column map, generated by merge/column_map.py (see merge/README.md). 'to' entries 't.c' live in another 1.13c table.",
           "sources": {"1.09d": "d2-patches/LoD/1.09d (09-baseline.json): Patch_D2.mpq > d2exp.mpq > d2data.mpq",
                       "1.13c": "d2-patches/LoD/1.13c/Patch_D2.mpq > 1.09d's d2exp.mpq > d2data.mpq (byte-identical to 1.13c's). automagic, rareprefix and raresuffix: 1.13c ships only .bin, compiled from the d2exp.mpq .txt (checked record by record; 1.10 only widened the item-type slots)"},
           "tables": tables, "value_maps": VM}
    return doc, "\n".join(tsv) + "\n"


def main():
    require_toolkit()
    if not installs_present():
        sys.exit(f"needs {I109}, {I113} (D2_PATCHES sets the d2-patches folder) and {MPQ_READER}")
    doc, tsv = build(extract())
    JSON_OUT.write_text(json.dumps(doc, indent=1) + "\n", encoding="utf-8", newline="\n")
    TSV_OUT.write_text(tsv, encoding="utf-8", newline="\n")
    cols = [v for e in doc["tables"].values() for v in e.get("columns", {}).values()]
    un = [(t, c) for t, e in doc["tables"].items() for c, v in e.get("columns", {}).items() if v["kind"] == "unmapped"]
    print("tables", len(doc["tables"]), "tsv rows", tsv.count("\n") - 1, "unmapped", un)
    print(Counter(v["kind"] for v in cols))


if __name__ == "__main__":
    main()

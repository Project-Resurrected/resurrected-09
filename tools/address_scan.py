"""Scan 09-rules' own engine addresses against a D2R dump: the starting point of the 3.4 signature slices (#308).

For every RVA literal in plugin/09-rules/*.cpp|h (5 or 6 hex digits, outside comments and strings) it
  1. reads the entry bytes the code records for it (an inline `{0x48, ...}`, a named uint8_t array in the row, or
     `<Name>Entry`) and compares them with the 93847 dump;
  2. makes a candidate pattern on the 93847 dump with the toolkit's rules (tools/make_signatures.py of d2rAI-toolkit:
     rip-relative displacements and branch targets wildcarded, exactly one match): Code, else Rip / Abs through a
     reference, else cache-only (pattern "");
  3. resolves the pattern on a second dump (build 95032) when given: unique, none or several matches.
and writes a TSV: file, name, kind, 93847 RVA, pattern, 3.4 result, 3.4 RVA, plus line, bytes93 and bytes34
(ok / differs / - when no bytes are recorded) and a note.

An RVA literal is not always an address (0x186a0 is a limit), and not always D2R.exe's. Three kinds of row
MUST NOT be used as exe patterns; each has a flag in the note column (read it before using a row's pattern):
  - "D2RCore.dll": the line, or the section it sits in, is about D2RCore.dll (the loader's own DLL, hooked through
    GetModuleHandleW), whose addresses mean nothing in D2R.exe, so any pattern the row got describes unrelated code;
  - "size expression": the literal is one side of `a - b` (a length such as 0x3d45b1 - 0x3d4582), not an address;
  - "chance match": a Rip or Abs pattern whose `next` is above 16 bytes: the displacement sits far from the end of the
    instruction, so a pattern unique on 93847 is likely to be an accident (and to break on 3.4).
An address whose recorded bytes differ from the 93847 dump is not made into a pattern (it is probably D2RCore.dll's,
not D2R.exe's): it is written cache-only with that note.

The TSV is named for the code that runs today: the image inside D2RLoader.exe 1.3.1 (stamp 0x6ab3782c, build 93847),
even in a 3.4 install (#309). The 3.4 columns (result34, rva34, bytes34) stay "-" until a D2RLoader release ships new
code and it is dumped; then run with --dump34.

Usage: python tools/address_scan.py --dump93 PATH [--dump34 PATH] [--out docs/research/address-scan-93847.tsv]
       python tools/address_scan.py --self-test
Needs numpy and capstone (pip install numpy capstone); the dumps come from the toolkit's tools/dump_image.py.
"""
import argparse
import importlib
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RULES = ROOT / "plugin" / "09-rules"
HEX = re.compile(r"(?<![\w.])0x([0-9a-fA-F]{5,6})\b")
ARRAY = re.compile(r"uint8_t\s+(\w+)\s*\[[^\]]*\]\s*=\s*\{([^}]*)\}")
COLUMNS = ["file", "name", "kind", "rva93847", "pattern", "result34", "rva34", "line", "bytes93", "bytes34", "note"]


def blank(src):
    """(code, text): `code` is src with comments and string contents blanked (same offsets); `text` keeps the strings."""
    code, text = list(src), list(src)
    i, n = 0, len(src)
    while i < n:
        two = src[i:i + 2]
        if two == "//" or two == "/*":
            end = src.find("\n", i) if two == "//" else src.find("*/", i) + 2
            end = n if end in (-1, 1) else end
            for j in range(i, end):
                if src[j] != "\n":
                    code[j] = text[j] = " "
            i = end
        elif src[i] == '"':
            j = i + 1
            while j < n and src[j] != '"' and src[j] != "\n":
                j += 2 if src[j] == "\\" else 1
            for k in range(i + 1, min(j, n)):
                code[k] = " "
            i = j + 1
        else:
            i += 1
    return "".join(code), "".join(text)


def byte_list(body):
    return bytes(int(t, 16) for t in re.findall(r"0x([0-9a-fA-F]{1,2})\b", body))


def core_lines(src):
    """The 1-based line numbers whose context is D2RCore.dll, not D2R.exe. A line is D2RCore when it says so; a section
    marker (a `// D2RCore...` comment line, or a code line naming D2RCore without exe) holds until a marker or a line
    naming the exe (`// D2R main module`, `exe + ...`) turns it off."""
    out, core = set(), False
    for n, line in enumerate(src.splitlines(), 1):
        s = line.strip()
        says_core, says_exe = "D2RCore" in s, bool(re.search(r"\bexe\b|D2R main", s))
        if s.startswith("//"):
            if re.match(r"//\s*D2RCore", s):
                core = True
            elif re.match(r"//\s*D2R (main module|exe)\b", s):
                core = False
        elif says_core or says_exe:
            if says_core:
                out.add(n)
            core = says_core and not says_exe
        if core:
            out.add(n)
    return out


def extract(src, file="x.cpp"):
    """[{file, name, rva, line, bytes, core, size}] for each RVA literal of `src`, one per (name, rva)."""
    code, text = blank(src)
    core_at = core_lines(src)
    arrays = {m.group(1): byte_list(m.group(2)) for m in ARRAY.finditer(code)}
    rows, seen = [], set()
    for m in HEX.finditer(code):
        start = m.start()
        before = code[max(0, start - 3):start].rstrip()
        if before.endswith(("&", "|", "^", "*", "<<", ">>", "~")):
            continue  # a mask or a factor
        line_start = code.rfind("\n", 0, start) + 1
        prefix = text[line_start:start]
        rva = int(m.group(1), 16)
        name = ""
        if (nm := re.search(r"(\w+)\s*=\s*$", prefix)):
            name = nm.group(1)
        elif (nm := re.search(r'\{\s*"([^"]+)"\s*,\s*$', prefix)):
            name = nm.group(1)
        tail = code[m.end():m.end() + 400]
        data = b""
        if (bm := re.match(r"\s*,\s*\{([^{}]*)\}", tail)):
            data = byte_list(bm.group(1))
        elif (bm := re.match(r"\s*,\s*(\w+)\s*,", tail)) and bm.group(1) in arrays:
            data = arrays[bm.group(1)]
        elif name:
            data = arrays.get(name + "Entry") or arrays.get(re.sub(r"^Rva|Rva$", "", name) + "Entry") or b""
        key = (name, rva)
        if key in seen:
            continue
        seen.add(key)
        line = code.count("\n", 0, start) + 1
        core = line in core_at
        if re.search(r"\bimage\s*\+\s*$", prefix):
            core = False  # `image + 0x...`: the game's image
        elif re.search(r"\bcore\s*\+\s*$", prefix, re.I):
            core = True
        size = before.endswith("-") or bool(re.match(r"\s*-\s*\w", code[m.end():m.end() + 8]))
        rows.append({"file": file, "name": name, "rva": rva, "line": line, "bytes": data, "core": core, "size": size})
    # the same address named in one place and bare in another: keep the named one
    named = {r["rva"] for r in rows if r["name"]}
    return [r for r in rows if r["name"] or r["rva"] not in named]


def load_toolkit():
    sys.path.insert(0, str(ROOT))
    import toolkit_boot
    tk = toolkit_boot.find(ROOT)
    sys.path.insert(0, str(Path(tk) / "tools"))
    return importlib.import_module("make_signatures")


def check_bytes(img, rva, data):
    if not data:
        return "-"
    return "ok" if img.data[rva:rva + len(data)] == data else "differs"


def classify(ms, img, rva, data):
    """(kind, at, next, pattern list, note) on the 93847 image."""
    if not (0 < rva < img.size):
        return "cache-only", 0, 0, [], "outside the image"
    if data and img.data[rva:rva + len(data)] != data:
        return "cache-only", 0, 0, [], "recorded bytes differ from the dump (D2RCore.dll's address?)"
    found = (ms.by_code(img, rva) if img.is_exec(rva) else None) or ms.by_reference(img, rva)
    if found is None or ms.resolve(img, *found) != rva:
        return "cache-only", 0, 0, [], "no unique pattern"
    return found[0], found[1], found[2], found[3], ""


CHANCE_NEXT = 16


def flags(r, kind, nxt):
    """The note text of a row that must not be used as an exe pattern (see the docstring); "" for the others."""
    out = []
    if r.get("core"):
        out.append("D2RCore.dll address, not D2R.exe: do not use the pattern")
    if r.get("size"):
        out.append("size expression (a - b), not an address")
    if kind in ("Rip", "Abs") and nxt > CHANCE_NEXT:
        out.append(f"chance match: next {nxt} > {CHANCE_NEXT}, do not trust the pattern")
    return "; ".join(out)


def resolve34(ms, img, kind, at, nxt, pat):
    """(result, rva) of an entry on another image: unique / none / several."""
    if not pat:
        return "none", ""
    n = len(img.matches(pat))
    if n == 0:
        return "none", ""
    if n > 1:
        return "several", ""
    rva = ms.resolve(img, kind, at, nxt, pat)
    return ("unique", f"{rva:#x}") if rva is not None else ("none", "")


def scan(ms, img93, img34, files):
    out = []
    for path in files:
        for r in extract(path.read_text(encoding="utf-8", errors="replace"), path.name):
            rva = r["rva"]
            kind, at, nxt, pat, note = classify(ms, img93, rva, r["bytes"]) if rva < img93.size else \
                ("cache-only", 0, 0, [], "outside the image")
            note = "; ".join(x for x in (note, flags(r, kind, nxt)) if x)
            row = {"file": r["file"], "name": r["name"] or f"line{r['line']}", "kind": kind, "rva93847": f"{rva:#x}",
                   "pattern": f"{kind}/{at}/{nxt}: {ms.text(pat)}" if pat else "", "line": r["line"],
                   "bytes93": check_bytes(img93, rva, r["bytes"]), "bytes34": "-", "result34": "-", "rva34": "", "note": note}
            if img34 is not None:
                row["result34"], row["rva34"] = resolve34(ms, img34, kind, at, nxt, pat) if pat else ("none", "")
                if row["rva34"] and r["bytes"]:
                    row["bytes34"] = check_bytes(img34, int(row["rva34"], 16), r["bytes"])
            out.append(row)
            print(f"{path.name} {row['name']} {row['rva93847']}: {kind} {row['result34']}", flush=True)
    return out


def write_tsv(rows, out):
    lines = ["\t".join(COLUMNS)] + ["\t".join(str(r[c]) for c in COLUMNS) for r in rows]
    Path(out).write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--dump93", type=Path, default=Path(os.environ.get("MODKIT_GHIDRA_WORK") or r"C:\ghidra-work") / "D2RLoader_6ab3782c_dump.exe")  # portability: ok (the toolkit's default)
    ap.add_argument("--dump34", type=Path)
    ap.add_argument("--out", type=Path, default=ROOT / "docs" / "research" / "address-scan-93847.tsv")
    ap.add_argument("--only", nargs="*", help="file names to scan (default: every 09-rules .cpp and .h)")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    if args.self_test:
        import test_address_scan
        return test_address_scan.run()
    ms = load_toolkit()
    img93 = ms.Image(args.dump93)
    img34 = ms.Image(args.dump34) if args.dump34 else None
    files = sorted(p for p in RULES.iterdir() if p.suffix in (".cpp", ".h") and (not args.only or p.name in args.only))
    write_tsv(scan(ms, img93, img34, files), args.out)
    print(f"wrote {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

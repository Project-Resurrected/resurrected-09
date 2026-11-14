"""Self-test of tools/address_scan.py: python tools/address_scan.py --self-test (or python -m pytest tools)."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import address_scan as a

SRC = r'''
// SandRaider 0x5b3530 (comment, not an address)
constexpr uint64_t PortalOperate = 0x58f680, Other = 0x490070;
constexpr uint8_t PortalOperateEntry[] = {0x48, 0x89, 0x4c};
constexpr uint8_t Site[] = {0x41, 0x89};
const char* s = "on: 0x5b3530 in a string";
mask = x & 0xffffff;
Row rows[] = {
	{"SandRaider", 0x5b3530, {0x48, 0x89, 0x5c, 0x24}, 14},
	{0x3513ff, Site, 2, "the site"},
};
'''


def test_extract():
    rows = {(r["name"], r["rva"]): r for r in a.extract(SRC)}
    assert set(rows) == {("PortalOperate", 0x58f680), ("Other", 0x490070), ("SandRaider", 0x5b3530), ("", 0x3513ff)}, rows
    assert rows[("PortalOperate", 0x58f680)]["bytes"] == bytes([0x48, 0x89, 0x4c])  # <Name>Entry
    assert rows[("SandRaider", 0x5b3530)]["bytes"] == bytes([0x48, 0x89, 0x5c, 0x24])  # inline
    assert rows[("", 0x3513ff)]["bytes"] == bytes([0x41, 0x89])  # named array
    assert rows[("Other", 0x490070)]["bytes"] == b""


def test_dump():
    """On the 93847 dump (skipped without one): cow_portal's hook entry gets a unique Code pattern that finds itself."""
    dump = Path(r"C:\ghidra-work\D2RLoader_6ab3782c_dump.exe")
    if not dump.exists():
        print("skip  dump test (no 93847 dump)")
        return
    ms = a.load_toolkit()
    img = ms.Image(dump)
    kind, at, nxt, pat, note = a.classify(ms, img, 0x58f680, bytes([0x48, 0x89, 0x4c, 0x24, 0x08, 0x55, 0x53, 0x56]))
    assert kind == "Code" and pat and ms.resolve(img, kind, at, nxt, pat) == 0x58f680, (kind, note)
    assert a.resolve34(ms, img, kind, at, nxt, pat) == ("unique", "0x58f680")
    assert a.classify(ms, img, 0x58f680, b"\x00\x01")[0] == "cache-only"  # recorded bytes differ: no pattern made


def run():
    for t in (test_extract, test_dump):
        t()
        print("ok   ", t.__name__)
    return 0


if __name__ == "__main__":
    sys.exit(run())

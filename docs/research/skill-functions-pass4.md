# Skill functions, pass 4 (partial): hand reads for #181

Part of [#181](https://github.com/synpoox/resurrected-09/issues/181). Research only. This file is separate from `skill-functions.tsv`, `skill-functions.md` and `docs/deviations.md` because PR #223 (pass 3) edits those. A later pass folds it into the tsv once #223 merges.

**Status: partial.** Two function pairs (covering skills 178, 311 and 244) were read by hand on both builds. The other 16 skills were not read; see "Not read". Builds: 1.09d `D2Game.dll` / `D2Client.dll` / `D2Common.dll`; D2R dump stamp `0x6ab3782c`. Ghidra 12.2 on private copies of both projects. Calc column offsets: `calc1`=+0x190, `calc2`=+0x194, `calc3`=+0x198.

## 178 FetishInferno and 311 inferno sentry (shared pairs)

### srvst: 1.09d `0x6fce7550` / D2R `0x57dba0` (178, 311)

- Verdict: **not settled**.
- Evidence: both set the sentry timer field to frame + N, set state 0xc if clear, return 1 (field: `Ordinal_10323`+`Ordinal_10980` -> +0x18 on 1.09d, `0x34ba40` +0x24 on D2R; the use functions read the same field back). 1.09d hard-codes N = 15, or 40 when the caster class is 0xf3. D2R takes N = max(1, formula of record calc2 `+0x194`, `0x3b5160`) and returns 0 on a missing record or data pointer. Table values: 178 calc2 = `par1` = 15, equal to 1.09d. 311 calc2 = `par1 + skill('Wake of Fire Sentry'.blvl)`, so 15 plus a level term that 1.09d does not have; the term's value for a sentry was not traced. Skill 193 (class 0xf3 case, 40 frames) shares the 1.09d function and was not checked.

### srvdo: 1.09d `0x6fce75a0` / D2R `0x57bc40` (178, 311)

- Verdict: **differs**.
- Evidence: the success branch re-arms the next event after frame + 2 (1.09d, event type 0) but after frame + calc3 (`+0x198`, `0x3b5160`) on D2R, and calc3 = 3 for both 178 and 311. The missile id and the end-of-sequence delay (6/1/0xe/7 by caster class) are constants in 1.09d; D2R reads the missile from record `+0x68` and the delay from a monstats byte. The missile range matches: 1.09d `rec range - 1 + level` equals D2R's fallback `level - 1 + missile +0x60` when calc1 < 1. The `0x4d` clamp on the path byte matches (`Ordinal_10188` and `0x342860`).

### 178 cltdo `0x6fac16b0` / `0x2231a0`, 311 cltdo `0x6fac0410` / `0x2b8560`, 311 srvst/srvdo above

- Not read (see below). Existing tsv verdicts stand.

## 244 Volcano

### srvdo: 1.09d `0x6fce0840` / D2R `0x577420`

- Verdict: **not settled**.
- Matching steps: the gate (1.09d `0x6fcef8d0` = D2R `0x434e90`, a collision test with the missile record's size byte at 1.09d `+0x6d` / D2R `+0x1b2`), the target point (`0x6fcede40` = `0x432b70`), the random byte (`Ordinal_10918` = rng step `*0x6ac690c5`), the missile create (`0x6fc52a00` = `0x5371a0`), the missile value set (`Ordinal_11140` = `0x3bd8a0`), flag 0x40 set, and the queued unit message of type 0xa3 (`0x6fcb41e0` = `0x5396d0`).
- Open: 1.09d creates missile 0x1df as a constant; D2R takes the missile id from `0x571700`, which reads the skill record by level (`+0x66..+0x6c`, fallback `+0x68`). Whether the table gives 0x1df at every level was not compared. D2R sets flag 0x40 before the create, 1.09d after it (unconditionally once the gate passes), and D2R's message carries the skill level as an extra argument that 1.09d's does not; its effect was not read.

## 59 size column (item 2 of the comment)

- Verdict: **not settled** (not finished).
- Found so far: the "+0x6d" is on the **missile** record, not the skill record. The 1.09d gate `0x6fcef8d0` loads `Ordinal_10589(missile id)` (record stride 0xe0) and passes byte `+0x6d` twice to `Ordinal_10120` (room collision test, flags 5). The D2R gate `0x434e90` loads `0x166040(missile id)` and passes byte `+0x1b2` twice to `0x364b20` (flags 5). The two calls have the same shape and arguments, so the two bytes are used for the same purpose. What remains is showing that +0x1b2 is filled from the same column as +0x6d (the likely `Size` column): a scan of the D2R dump for writers of `+0x1b2` was started and stopped; the 1.09d `Size` loader reference is at `0x6fd5a4c1` in `D2Common.dll` and was not read.

## Not read

Pairs not read in this pass: 178 cltdo; 213 cltst; 244 (no other pair); 247 srvdo; 250 srvdo; 256 srvdo and cltdo; 257 srvdo; 260 srvst and srvdo; 264 srvdo and cltst; 268 srvdo; 279 srvdo; 283 cltdo; 290 srvdo; 293 srvst; 299 srvdo; 311 cltdo; 315 srvdo; 318 srvdo and cltdo. Skills with nothing read: 213, 247, 250, 256, 257, 260, 264, 268, 279, 283, 290, 293, 299, 315, 318. Decompiles for all of their function pairs already exist in the author's scratch copy, not in the repo.

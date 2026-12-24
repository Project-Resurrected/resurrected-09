# Monster AI: 1.09d against D2R 3.3 (#54, partial)

Work in progress for [#54](https://github.com/Project-Resurrected/resurrected-09/issues/54), stopped early (capacity cut). Ghidra
only; nothing was run in game. Addresses are RVAs: 1.09d `D2Game.dll`/`D2Common.dll` (image base `0x6fc30000` for
D2Game) and the D2R 93847 dump `D2RLoader_6ab3782c_dump.exe` (base `0x140000000`).

## Status

- Blocked on a decision, reported to the orchestrator: the ticket's premise that AI parameters are "already handled by
  copying 1.09d's AI parameters to every difficulty" conflicts with 1.09d evidence (Finding 3). Open question: does #54
  also produce a per-AI parameter remap and a column-map fix ticket (#55), or stay on function bodies only?
- Done: both AI dispatch tables found, every 1.09d AI paired with its D2R AI, all 169 function pairs decompiled,
  9 pairs read.
- Left: read the other 160 pairs and the shared AI helpers, write the same/different table, add the "not yet" lines to
  `docs/deviations.md`, draft the build tickets, open the PR.

## Method

- Ghidra projects: the 1.09d DLLs ( SHA-256 checked against `09-baseline.json`)
  and the 93847 dump (stamp `0x6ab3782c`), copied and
  queried read-only with d2rAI-toolkit's `tools/ghidra_scripts` at pin `78c502f` (`StringXrefs`, `Decompile`) plus
  two scratch scripts (pointer-run search, record dump) that are not committed.
- Pairing: 1.09d `monstats` and D2R `monstats` rows line up by row number (hcIdx); for each 1.09d `BaseId` the D2R
  `AI` value of the same rows. Tables were read from the hash-checked 1.09d MPQs through `merge/column_map.extract()`
  into a temp folder; nothing extracted is committed.

## Findings (verified on both builds)

### 1. The AI dispatch tables

| | 1.09d | D2R 93847 |
|---|---|---|
| Source files (assert paths) | `D2Game\Ai\AiThink.cpp`, `AiGeneral.cpp`, `AiTatics.cpp`, `AiUtil.cpp`, `AiBaal.cpp` | `D2Game\src\Ai\AiThink.cpp`, `AiThink2.cpp`, `AiThink3.cpp`, `AiThink4.cpp`, `AiGeneral.cpp`, `AiTactics.cpp`, `AiUtil.cpp`, `AiBaal.cpp`, `AiPet.cpp`, `AiColossal.cpp` |
| AI table | `0xebac8`, 266 records of 16 bytes `{kind, thinkInit, think, next}` | `0x2396e90`, 155 records of 32 bytes `{kind, init, think, next}` |
| Special-state table | `0xecb68` (16 bytes) | `0x23981f0` (32 bytes) |
| Index | monstats record `+0x168` | monstats record `+0x52` (u16, `AI` column), bound `0x9a` at `0x4a36c0` |
| Who reads it | `0xa38e0` (sets the think function; falls back to `0x9a0d0` / `0x9a3ad0` when empty) | `0x4a36c0` (record lookup), `0x4a2a00` (the AI tick: kind switch, then calls the think function) |

### 2. 1.09d chooses AI by `BaseId`

1.09d `monstats` has no `AI` column (1.10 added `monai.txt` and `AI`). D2Common `0x1ad40` (monstats loader) reads
column `BaseId` as an int into record `+0x168`, the AI table index above. `BaseId` takes exactly 266 values (0-265),
the table length. Every `BaseId` maps to exactly one D2R `AI` row. D2R AI rows no 1.09d monster uses: `None` and the
post-1.09d ones (`ClawViperEx`, `ShadowMasterNoInit`, the four Uber AIs, `GenericPet`, the six Colossal AIs).

`merge/column_map.py:181` recodes `BaseId` as a monstats row number. That is wrong for 1.09d; the converter should
keep D2R's `AI` column (or derive it from `BaseId` through the pairing).

### 3. AI parameter slots moved in 1.10 (conflicts with the ticket)

The ticket and `merge/column_map.py:193` copy `AIParamN` into `aipN`, `aipN(N)`, `aipN(H)`. The code reads different
slots for the same decision:

| AI | 1.09d think | reads (monstats `+0x1e4..0x1e7` = AIParam1-4, byte) | D2R think | reads (`+0x90 + 6*(n-1) + 2*difficulty` = aipN, short) |
|---|---|---|---|---|
| Skeleton | `0x93620` | P1 approach %, P2 attack %, P3 idle frames, P4 attack 1 vs 2 | `0x5b43a0` | aip1 approach, aip3 attack %, aip2 idle, aip4 attack 1 vs 2 |
| Zombie | `0x96ec0` | P3 for attack 1 vs 2 | `0x5ba780` | aip4 for attack 1 vs 2 |
| BloodHawk | `0x95810` | none: 69 %, 10 %, +-50 hard-coded | `0x5aca20` | aip1, aip2, aip5 |

A plain copy gives Skeletons a 15 % attack chance instead of 75 %. For 83 of the 142 D2R AI rows 1.09d monsters use,
D2R's own `aip` values are not 1.09d's `AIParam` values in the same slots (a table comparison, not a code read; it marks
where slots may have moved). Each AI needs its slot map read from both think functions.

### 4. Pairs read so far

| D2R AI | 1.09d think | D2R think | Verdict |
|---|---|---|---|
| Idle (1.09d empty or default entries) | `0x0` / `0x8e250` / `0x9a0d0` | `0x4a3680` | same (idle 200 frames) |
| Skeleton | `0x93620` | `0x5b43a0` | same logic; parameter slots moved |
| Zombie | `0x96ec0` | `0x5ba780` | different (parameter slots; out-of-range branch differs, 1.09d decompile incomplete) |
| Bighead | `0x95930` | `0x5ac6e0` | same decision tree; D2R reads aip2-aip4 where 1.09d hard-codes 60 % |
| BloodHawk | `0x95810` | `0x5aca20` | different: 1.09d constants became parameters |
| Fallen | `0x962d0` | `0x5ae650` | not judged yet (D2R's flee chance is 1/20; 1.09d's RNG call lost its argument) |
| Brute | `0x8e9c0` | `0x5acc20` | same logic; parameter slots moved (P1/P2 -> aip3/aip4) |

Also seen: D2R folds identical think functions (Goatman and Swarm share `0x5b0490`). In 1.09d the necromancer's skeleton
and mage (`BaseId` 164, 165) use the Skeleton and SkeletonMage think functions; in D2R they use `NecroPet` `0x5c1400`.

## Assumptions and gaps

- The other 160 pairs are not read. A constant-fingerprint and token-similarity triage was tried and is not good enough
  to call any pair "same" without reading it.
- The shared helpers the think functions call (approach, attack, idle, circle: e.g. 1.09d `0x8d410`/`0x8d0f0`/`0x8d2b0`
  against D2R `0x4a8740`/`0x4a78e0`/`0x4a6d10`) are not compared. D2R's approach helper takes an extra argument.
- The `kind` field numbers differ between builds (SandMaggot 4 in 1.09d, 5 in D2R); the D2R kind switch is in `0x4a2a00`,
  the 1.09d one in `0xa3b40`. The mapping is not worked out.
- 1.09d decompiles often lose arguments (`unaff_*` registers, `Ordinal_10918()` = the RNG with no visible range); those
  pairs need the disassembly.
- `aiparms.txt` is the same file in 1.09d and 1.13c and does not describe the code; it is not evidence.

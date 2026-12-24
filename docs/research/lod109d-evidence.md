# LoD 1.09d gameplay baseline: evidence and comparison

Research for issue #3 of the project's first repository, checked 2026-11-06. Planning only; no game files downloaded, extracted, or executed.

Project 09 is independent of Project D2: Resurrected. The gameplay baseline is LoD **1.09d**, including reproducible historical bugs and quirks; the runtime target is **D2R 3.3** because of the project’s D2RLoader constraint. These are project requirements, not conclusions established by the sources below. A fidelity exception must be explicit.

## Finding

Use an authenticated, unmodified 1.09d installation as the behavioral reference, supported by its versioned data and contemporaneous first-party records. A live guide, a later patch’s bug-fix description, or a mod cannot establish exact 1.09d behavior alone. This investigation establishes an evidence collection method, not a verified 1.09d mechanics catalog or an available reference installation.

## Bounded evidence inventory

| Evidence | Access/provenance checked | What it can establish; limit |
| --- | --- | --- |
| Original owned Diablo II + LoD media, installed files, patch installer, and resulting runtime | Candidate primary artifacts; none supplied or inspected here | Exact bytes and observable behavior after version authentication. Preserve media edition, language, platform, patch path, version metadata, hashes, and acquisition chain. A filename or title-screen version alone is insufficient. |
| Installation’s original patch/change record and readme | Candidate primary documents; exact 1.09d copies not inspected | Publisher’s recorded changes, separated by patch. Preserve complete original, hash, location, and context. Do not treat a later cumulative copy as proof of which bytes shipped with 1.09d. |
| Versioned game data and executable modules from that installation | Candidate primary artifacts, not extracted here | Candidate tables, constants, assets, and code paths. Inventory archives and effective resolved files before inferring behavior; the reference runtime must adjudicate formulas, precedence, hardcoded behavior, or display discrepancies. This is a proposed collection procedure, not a verified extraction map. |
| Blizzard’s [Diablo II manual](https://download.blizzard.com/pub/misc/Diablo%20II%20Manual.pdf) | Official-hosted PDF indexed and readable through search | Original tutorial/control descriptions. It is Diablo II documentation, not an authenticated 1.09d LoD mechanical specification. Use for terminology and test setup, not precise expansion/patch numbers. |
| Blizzard’s [1.10 beta readme](https://classic.battle.net/diablo2exp/beta/readme.shtml) | Official page opened | Describes backing up 1.09 executables and characters, reverting them, exact reproduction steps, logs, saves, and screenshots. It refers to 1.09 without authenticating the letter revision. Useful historical evidence and a reporting pattern, not a substitute runtime. |
| Blizzard’s [1.10 beta change list](https://classic.battle.net/diablo2exp/beta/patchchanges.shtml) | Official page opened | Version-boundary clues and candidate regression cases. It explicitly warns that the list is incomplete and can contain errors; beta claims do not prove final 1.10 behavior or exact preceding 1.09d conditions. |
| Live [Arreat Summit FAQ](https://classic.battle.net/diablo2exp/faq/d2guide.shtml) | Official-hosted page opened | The publisher-hosted guide itself acknowledges errors and community corrections, warns pre-1.10 set-item stats may differ, and discusses synergy-related skill-stat uncertainty. Therefore the live site is not a frozen 1.09d dataset. A historical capture needs capture date, original URL, full content, and corroboration. |
| Blizzard’s [legacy files page](https://classic.battle.net/files.shtml) | Official page opened | Currently lists Diablo II/LoD 1.13 patches. Its separate Diablo 1.09 link is for Diablo I, not evidence of a Diablo II 1.09d download. |
| Controlled 1.09d observation bundle | Not collected in this task | New primary observations can establish behavior within the recorded setup, including quirks; one observation does not prove universality or historical Realm behavior. |

The candidate official-host URL `https://ftp.blizzard.com/pub/diablo2exp/patches/PC/LODPatch_109d.exe` was not accessible through the browsing tool. Its filename, availability, contents, publisher signature, and hash remain **unverified**; this note does not recommend it as a verified download. No authenticated official 1.09d binary hash, versioned data dump, expansion manual, or exact 1.09d patch-text copy was established in this pass. This is the principal provenance gap.

## Recommended evidence hierarchy

This is a research policy proposal, not a claim that every source above is equally authoritative.

1. **Exact-build observations plus artifact provenance.** An independently repeatable behavior on authenticated 1.09d is the strongest evidence for what players actually experience, including unintended behavior. Retain original artifacts privately and publish manifests, procedures, and lawful result summaries.
2. **Same-build data/code corroboration.** Resolve the actual loaded data and relevant executable behavior from that installation. A table entry alone cannot show whether the game uses it or in what order. A decompilation is an analysis of primary bytes, not Blizzard-released source; record tool/version, artifact hashes, addresses, and uncertainty.
3. **Contemporaneous first-party documents/change records.** Establish documented intent and version boundaries; use discrepancies to open an investigation, not silently overwrite observed quirks.
4. **Later first-party statements and accurately dated historical captures.** Generate hypotheses and narrow a search. Preserve the distinction between 1.09, 1.09b, 1.09d, a beta, and a final release.
5. **Secondary guides, mods, community code, and recollection.** Discovery leads only until independently checked. Their authors are primary authorities for their own modifications, not for Blizzard’s baseline. A later-version reimplementation must never silently fill a 1.09d gap.

When sources disagree, record both, the setup each covers, and the unresolved question. Do not resolve by popularity. A reproducible baseline bug stays baseline behavior unless an explicit fidelity exception is agreed.

## Practical comparison method

The following protocol can be adopted without downloading or running proprietary assets during planning.

1. **Authenticate and freeze both sides.** When a lawful reference becomes available, record original-media and patch provenance, file sizes and SHA-256 hashes, locale, OS, executable/module versions, title-screen version, launch arguments, and all loaded modifications. Inventory archives and extracted effective data with archive path/member, hash, extraction tool/version, and precedence evidence. For the target record the exact D2R 3.3 build, D2RLoader revision/configuration, and Project 09 revision. Keep untouched copies and separate disposable saves; do not connect a preserved reference to an update service.
2. **Define a narrow observation.** One claim per case: prerequisites, mode, expansion/classic flag, difficulty, class/level/stats/skills, equipment and item origin, quest flags, map/seed where obtainable, players/party settings, target state, and exact actions. Record legacy-item provenance separately from items newly generated under 1.09d. An imported save or editor can change the premise; disclose it and prefer in-game construction for the first reference result.
3. **Capture the actual outcome.** Keep pre/post save hashes, logs, screenshots/video with timestamps and capture rate, measured game events, repetitions, and failures. Distinguish tooltip/character-screen values from actual life loss, skill effects, item generation, or quest state. For timing measure game events rather than assuming a rendered frame equals a simulation tick. For random outcomes specify trial count and uncertainty; a small sample cannot establish a drop probability or absence.
4. **Reproduce independently.** Re-run from the same initial state and, for a suspected quirk, vary one boundary condition and include a negative control. A second observer or clean installation with matching hashes strengthens confidence. Establish the behavior before attempting a target fix.
5. **Compare equivalent states.** Reconstruct the same conditions in D2R 3.3; do not assume legacy and D2R saves, map seeds, RNG sequences, or binary layouts are interchangeable. Compare semantic outputs and distributions, with tolerance justified per case. Record baseline result, target result, evidence, and mismatch classification: data, executable behavior, display, environment/network, or unresolved.
6. **Decide explicitly.** Mark each case observed/corroborated, documented-only, hypothesis, or unknown, with the exact build/mode scope. A target match closes that case only. A deliberate divergence requires a linked fidelity exception, rationale, and acceptance criterion.

Suggested observation record:

```text
Case ID and claim:
Baseline artifact manifest / mode:
Target build + loader + Project 09 revision:
Initial state and item provenance:
Exact steps / repetitions / negative control:
Expected baseline evidence and actual outcomes:
Capture/save/log references and hashes:
Randomness/timing method and uncertainty:
Classification / confidence / unresolved conditions:
Fidelity exception link, if any:
```

## First cases and remaining gaps

The beta change list identifies dual-wield potion behavior, weapon damage calculation order, and missile immunity while standing on a player corpse as bug-fix areas. These are **candidate investigations**, not certified 1.09d specifications: the page supplies neither complete old formulas nor reproduction conditions. The same page’s explicit comparison of skeleton summon progression with 1.09 offers a bounded numeric candidate. Verify each on authenticated 1.09d before accepting it. [Blizzard beta changes, skill and major-bug sections](https://classic.battle.net/diablo2exp/beta/patchchanges.shtml)

Begin with one simple deterministic skill/item case, one candidate quirk with a negative control, and one random-output case to validate the procedure. Do not expand this into an exhaustive mechanics inventory before proving the evidence workflow.

Open questions:

- Who can provide lawful original media/patch provenance and an untouched, hash-manifested 1.09d reference? No execution evidence is available from this investigation.
- Which observable game modes are in scope? Single-player/TCP-IP results cannot establish inaccessible historical closed-Realm server behavior. Record server-dependent rules as unresolved unless contemporaneous evidence supports them.
- Do edition, language, platform, prior-patch saves, or legacy items change a case? Preserve those axes rather than assuming equivalence.
- Which exact tables, archive overrides, and hardcoded paths govern each selected case? Not extracted or analyzed here.
- Which baseline behaviors can D2R 3.3 reproduce through the approved loader? That is a separate feasibility question; inability to reproduce a bug does not redefine the baseline.

No proprietary assets, third-party executables, or external source code are needed to adopt this plan. Later reference work should retain provenance without committing game binaries, credentials, or keys to the repository.

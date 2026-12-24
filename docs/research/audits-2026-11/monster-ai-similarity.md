# Monster AI similarity review: what may already be close enough

Review date: **2026-11-13**. Audited repository: **Project-Resurrected/resurrected-09**, [main at 26a0dca](https://github.com/Project-Resurrected/resurrected-09/commit/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce). Comparison target: **LoD 1.09d versus D2R 3.3 build 93847**.

## Summary for the owner

**Yes: some functions or clearly bounded portions already match, and a small part of the backlog may be acceptable without a full replacement. The evidence does not establish any entire open family as both equivalent and imperceptible in the current mod.**

The strongest reuse findings are the **standard Idle stub, non-Drowned-Carcass Zombie decision tree, and Talic/Korlic's core decisions**. These are narrower than their parent tickets. **Foul Crow nests** are the best candidate for accepting a small difference: successful spawning is described as matching, with changes confined to far polling and failed-spawn retries.

I recommend narrowing work around those matching paths and evaluating the nest timing as a possible kept deviation. I do **not** recommend closing an entire issue from this review. Parameter conversion can invalidate otherwise matching logic, and several small-looking differences affect attack frequency, follow distance, trap lifetime or quest events.

Screening of all **95 open ledger entries** (94 AI rows plus one shared cast helper): **3 matching-subset entries, 1 low-impact candidate, 9 limited-similarity entries, 8 unresolved entries, and 74 other entries retained for material differences or insufficient basis to waive them**. These are review classifications, not changes to the repository's verdicts. There are eight rows in the limited-similarity table below because AssassinSentry and DeathSentry share a row.

## What was investigated, and what this review proves

I read the seven open implementation issues [#100](https://github.com/Project-Resurrected/resurrected-09/issues/100), [#101](https://github.com/Project-Resurrected/resurrected-09/issues/101), [#102](https://github.com/Project-Resurrected/resurrected-09/issues/102), [#104](https://github.com/Project-Resurrected/resurrected-09/issues/104), [#105](https://github.com/Project-Resurrected/resurrected-09/issues/105), [#106](https://github.com/Project-Resurrected/resurrected-09/issues/106), [#107](https://github.com/Project-Resurrected/resurrected-09/issues/107), their comments, the complete 141-row research matrix, its comparison caveats and review corrections, the earlier pairing/parameter research, and the current converter/merge code. The current main commit is unchanged from the port inventory's audit. The issue comments add a relevant Shadow AI cooldown interaction after the shared casting-delay change.

This is a **review and analysis of the repository's recorded reverse-engineering evidence**, plus a direct check of current conversion code. I did not independently decompile either game binary or run side-by-side game tests: those binaries/Windows test slots were not available through the tools used for this review. “Same” below cites the existing static read; “likely low impact” is my player-impact assessment. Neither is a new empirical claim that players failed to notice a difference.

My acceptance standard is whether ordinary reachable play preserves attack/cast choices, meaningful cadence, targeting, movement, summon lifecycle and quest progression. A helper rewrite or register change alone does not matter; a small constant matters if it changes repeated decisions. Similarity of the AI loop does not prove equivalence of damage, skill functions or spawn stats.

## Strongest matches and the best tolerance candidate

| AI / matching scope | Open issue | Evidence from the comparison | Player impact / confidence | Recommendation |
| --- | --- | --- | --- | --- |
| [Idle](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L73) — standard default-stub users | [#100](https://github.com/Project-Resurrected/resurrected-09/issues/100) | The source default function 0x9a0d0 and D2R 0x4a3680 both check the guard/room helper and idle 200 frames. | High for the recorded matching body; expected no visible difference for these users. This is an already-matching subset, not a judgment that every idle scheduling difference is harmless. | Exclude the verified default-stub pairing from replacement work. Keep source empty/stub cases (BaseIds 35/53 and 8/23/73/74) separate; map affected monster classes before narrowing the ticket. |
| [Zombie](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L75) — non-Drowned-Carcass cases | [#100](https://github.com/Project-Resurrected/resurrected-09/issues/100) | Research says the remaining tree matches: range/chance checks, wander and attack modes. The singled-out code difference is source class 8's forced run approach. | Moderate as a function-body subset. Drowned Carcass is a real movement exception; parameter slots/difficulty values can still change every Zombie's current behavior. | Focus any code replacement on the special case if deeper checks find no other differences. Do not call current Zombies equivalent until the #93 parameter inputs are verified. |
| [Ancient](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L205) — Talic and Korlic core decisions | [#102](https://github.com/Project-Resurrected/resurrected-09/issues/102) | Research explicitly matches their Whirlwind/Leap choices, 50/50 melee modes, approach and idle logic. The documented Shout target-aura mismatch is Madawc's. | Moderate to high for the listed decision branches. Additional D2R skill-level/state gates still need reachability checks. Matching AI does not imply matching Whirlwind/Leap skill mechanics. | Treat Talic/Korlic as reuse candidates; isolate Madawc and any reachable extra gates instead of replacing all three Ancients blindly. |
| [FoulCrowNest](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L115) — ordinary successful spawning | [#104](https://github.com/Project-Resurrected/resurrected-09/issues/104) | Init, spawned class, count limit and spawn interval match in the existing read. Differences are far-distance polling (20 vs 25 frames) and failed-spawn retry (20 vs 20+rand(10)). | Best low-impact retention candidate; moderate confidence. Successful spawning is the same described behavior. Differences can appear when moving into range or when spawns are blocked; player imperceptibility is a judgment, not observed evidence. | Recommend considering a kept deviation after checking installed parameters and a brief approach/blocked-nest comparison. Preserve as open until that tolerance is accepted; do not label exact parity. |

### How small are the nest differences?

At 25 game frames per second, far polling changes from **0.80 to 1.00 seconds**. Failed-spawn retry changes from **0.80 seconds to 0.80–1.16 seconds**, assuming rand(10) yields 0–9, with **0.18 seconds extra on average**. This supports a low-priority tolerance candidate for blocked-spawn/inactive polling behavior; it does not prove that entry-into-range timing or sustained blocked spawning is invisible. Confirm the actual merged spawn interval/count inputs before accepting the whole entry.

## Similar in a limited path, but not ready to call equivalent

| AI | Issue | What already looks alike | What still prevents acceptance | Assessment |
| --- | --- | --- | --- | --- |
| [SandMaggot](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L87) | [#100](https://github.com/Project-Resurrected/resurrected-09/issues/100) | Successful-cast decision tree and source parameter slots 1–5 are described as matching. | Failed cast rethinks after 10 frames in D2R versus 20/25/30 in the source; target-finder equivalence is assumed. | Keep open: timing is 2–3x faster in that branch. Test obstructed/failed casts; ordinary successful casts alone cannot validate the AI. |
| [Mummy](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L93) | [#100](https://github.com/Project-Resurrected/resurrected-09/issues/100) | Attack choice could match if D2R's added attack gate is always true. | Requires actual aip3 = 100, correct attack-split slot mapping and idle value. No evidence here establishes those conditions for the merged rows. | Data-check candidate, not an already-equivalent AI. If the gate is not neutral, idling replaces attacks. |
| [Sarcophagus](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L117) | [#104](https://github.com/Project-Resurrected/resurrected-09/issues/104) | Init/spawned class match. For integer distance, source dist>25 and target dist>=26 are the same condition. | Spawn cap/interval are hard-coded in source but data-driven in D2R; far poll is 20 vs 25 frames. The integer-distance premise and merged data need confirmation. | Potential low-impact follow-up after data checks, not ready for acceptance. |
| [Hireable](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L133) | [#106](https://github.com/Project-Resurrected/resurrected-09/issues/106) | Broad combat/follow structure and next-function behavior match. | Default follow thresholds change from 20/10 to 24/16; an extra pre-idle helper is not proven equivalent. | Keep open. Combat may look familiar, but following distance is directly player-visible. |
| [AssassinSentry](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L173) / [DeathSentry](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L176) | [#106](https://github.com/Project-Resurrected/resurrected-09/issues/106) | Sentry attacks use corresponding source-style data; Death Sentry's corpse-first/enemy structure and aip2–4 match in the read. | Owner-gone/dead removal differs; AssassinSentry also always clears a state that source clears for only one class. Skill identities, initialization and shot exhaustion need validation. | Living-owner combat is a reuse candidate. Do not accept whole-family parity from that case alone; explicitly test death/owner loss and shot exhaustion. |
| [DruidBear](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L184) | [#106](https://github.com/Project-Resurrected/resurrected-09/issues/106) | Most described attack/helper cases and thresholds match when engaged. | No-target idle/leash cutoff changes from <=10 to <=16; target skill is data-driven. | Keep open for exact parity. A fighting bear can look alike while travel/leash behavior visibly differs. |
| [Catapult](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L195) | [#107](https://github.com/Project-Resurrected/resurrected-09/issues/107) | Attack roll uses the same P1/aip1 input. | Failed-roll idle changes from 10 to 15 frames. Extra waiting accumulates across failures. | Not automatically imperceptible; quantify the firing cadence before accepting. |
| [BaalThrone](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md#L206) | [#102](https://github.com/Project-Resurrected/resurrected-09/issues/102) | Wave counter, 250/100-frame timers and radius-64 search match. | The source sends notification 0x22f at counter 4 where D2R does not; target cast is data-driven. Notification consumers are not traced. | Reuse the matching wave loop, but keep open until the missing event's gameplay/quest effects are known. |

### Why five frames on a Catapult may matter

The individual difference is 0.20 seconds, but a failed-roll delay repeats. If the same fixed attack probability p is used on each eligible attempt, the expected failures before a success are (1-p)/p. The added waiting per successful attack is therefore:

**5 × (1-p)/p frames = 0.20 × (1-p)/p seconds.**

For illustration, p=50% gives 0.20 seconds extra; p=20% gives 0.80 seconds extra. These are conditional calculations, not measured game rates or the Catapult's asserted parameter values. Other delays affect the total cadence. The result is enough to reject “only five frames, therefore imperceptible” without checking the actual parameter and firing pattern.

## Important: matching code can still behave differently in this mod

The existing research calls **47 of 141 AI rows “same” at the decision-tree level**, with **86 different and 8 unresolved**. The seven open groups contain the 86 different + 8 unresolved, plus the shared cast helper. Thus the 47 matches are useful background, not 47 newly discovered resolutions of open issues.

Current [column_map.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/column_map.py#L216) and the [committed map](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/109d-to-113c-column-map.tsv#L1479) still copy source AIParamN into the same-numbered D2R aip slots on each difficulty. The corresponding meanings do not always line up. [#93](https://github.com/Project-Resurrected/resurrected-09/issues/93) documents a Skeleton's source 75% attack chance becoming 15% under the wrong slot assignment. The issue's owner comment puts that fix on hold; this review makes no implementation change.

There is also a documented BaseId conversion concern in [to_113c.py](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/to_113c.py#L181). The pairing/dispatch semantics and extra D2R gates need to be accounted for when claiming that the current mod, rather than just two function bodies, matches.

The earlier “D2R data equals the source constants” notes refer to values checked by that research. They are not a substitute for checking the **merged** table: the merge overwrites mapped columns. A different branch can also be neutralized by current data while the rest of the AI is broken; neutralizing one mismatch is not equivalence.

### Existing function-level matches worth reusing

| Group / examples | What the evidence supports | What is still needed |
| --- | --- | --- |
| Griswold; The Smith / Feature Creep | Griswold's approach/attack chances and idle steps match; Smith's HP-dependent approach and contact attack match. These are strong examples of combat loops already matched in the research. | An installed-data/dispatch sanity check and representative play if a current-mod acceptance claim is needed. Neither is in the open 95-entry backlog. |
| Quill Rat family; Skeleton Archer family; Flying Scimitar | The recorded decision trees and cited parameter positions match, without a noted slot remap in these matrix rows. | Confirm actual parameters/helper dispatch, rather than assuming the research label is a game test. |
| Vendor; stationary/town NPC helpers; Dark Wanderer; POW; 7TIllusion; other simple helpers | Several action/idle/state sequences are already marked same. | Do not extend that to unresolved generic Npc/NpcOutOfTown/Towner/Kaelan hostility and target helpers. |
| Skeleton, Wraith, Goatman, Swarm, Vile Dog, Doom Knight and other parameterized matches | Substantial existing reuse: no need to port a decision tree just because structures or parameter names changed. | Per-AI parameter/constant mapping and merged-value checks. The 47 “same” rows include explicit data and helper caveats. |
| Andariel, Hydra, Scarab, Blood Raven and other cast/summon matches | Decision-tree matches are recorded. | Confirm monstats skill/mode inputs and helper behavior. Scarab/Blood Raven still share the cast-failure helper difference; Andariel's mapping has assumptions. |

These examples are not a replacement catalogue of all 47 rows; the [full matrix](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.tsv) is the canonical list. Of those 47, 22 have params recorded as “none” and 25 have slot/constant notes; “none” is absence of a noted remap, not a claim that the function reads no parameters or that every helper was proved.

## What should not be waved away as “close enough”

| Kind of difference | Examples | Why keep the work open |
| --- | --- | --- |
| Attack/cast decisions and movement change | Brute, Fallen Shaman, Greater Mummy, Claw Viper, Panther Woman, Vampire, Corrupt Archer/Lancer, Reanimated Horde, Frozen Horror, Imp and others | Extra rolls, changed order/range or a new state machine can alter aggression and danger over repeated encounters. Broadly familiar appearance is not evidence of imperceptibility. |
| Trap/spawner lifecycle or sustained cadence changes | Arrow traps, Poison/Nova traps, Arcane Tower, Desert Turret, InvisoSpawner, MosquitoNest, BoneWall, MinionSpawner | Differences include lost special cooldowns, repeated versus one-shot attacks, disappearance versus survival and immediate versus delayed first spawn. These are player-facing mechanics. |
| Boss choice/target/event behavior | Duriel, Diablo, Baal/clone, Nihlathak, Baal-to-Stairs, Putrid Defiler | Extra casts, weighted choices, target radius/gates and untraced events cannot be dismissed as bookkeeping. Diablo's weak-review caveat says its weighted tables were not fully diffed even though an older issue summary sounds stronger. |
| Pet targeting/skill selection/following | Shadow Warrior/Master, Raven, DruidWolf, Blade Creeper and untraced NecroPet wrapper dispatch | Owner-target selection, cooldowns, spawning and following are visible. DruidWolf's special branch was not compared; reorganized wrappers alone neither prove a difference nor prove equivalence. |
| Unresolved comparisons | NpcOutOfTown, Npc, Towner, Kaelan/JarJar, Mephisto, FetishShaman, OblivionKnight, CycleOfLife | Eight entries lack a settled comparison because helper semantics, lost arguments or state bodies are unresolved. “Not proved different” is not a close-enough verdict. |

## Compact accounting of the open backlog

| Open issue / family | Entries screened | Disposition |
| --- | --- | --- |
| [#100](https://github.com/Project-Resurrected/resurrected-09/issues/100) — basic monsters/helper | 24 | 2 matching subsets; 2 limited-similarity entries; 20 retain-open entries. |
| [#101](https://github.com/Project-Resurrected/resurrected-09/issues/101) — casters/NPCs | 24 | 6 unresolved; 18 retain-open entries. No whole-family close-enough recommendation. |
| [#102](https://github.com/Project-Resurrected/resurrected-09/issues/102) — bosses | 11 | 1 matching subset; 1 limited-similarity entry; 1 unresolved; 8 retain-open entries. |
| [#104](https://github.com/Project-Resurrected/resurrected-09/issues/104) — nests/spawners | 7 | 1 low-impact candidate; 1 limited-similarity entry; 5 retain-open entries. |
| [#105](https://github.com/Project-Resurrected/resurrected-09/issues/105) — traps/towers | 6 | All 6 retain open: cooldown, lifecycle or burst/shot differences are material. |
| [#106](https://github.com/Project-Resurrected/resurrected-09/issues/106) — pets/hirelings | 12 | 4 limited-similarity entries; 1 unresolved; 7 retain-open entries. |
| [#107](https://github.com/Project-Resurrected/resurrected-09/issues/107) — Act V AI | 11 | 1 limited-similarity entry (Catapult); 10 retain-open entries. |

Total: **95**. “Retain open” does not mean all those behaviors have been independently proved materially different; it means this review found no sufficient basis to remove their porting/research work. No issue states, labels, implementation files or deviation decisions were changed.

## Suggested next decision

1. **Accept reuse of matching portions:** default Idle stub, ordinary Zombie tree and Talic/Korlic core logic, preserving the bounded exceptions and parameter requirements.
2. **Consider tolerating Crow-nest polling/retry differences:** this is the strongest likely low-impact candidate, after checking merged values and entry/blocked-spawn behavior.
3. **Use a short validation pass to settle candidates:** inspect exact installed AI/aip/skill/mode values; compare ordinary and exception branches. Prioritize nests, Sarcophagus and Catapult cadence, then living-owner versus owner-loss sentry behavior. A fix to parameter conversion remains subject to the owner's existing hold on #93.
4. **Keep the remaining tickets open:** separate data corrections, genuine logic changes and missing evidence rather than replacing every function or assuming every “different” row matters equally.

## Sources

- [Current comparison and its methodological/review caveats](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.md).
- [Complete 141-row matrix](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/docs/research/monster-ai-functions.tsv).
- [Earlier AI pairing/parameter research](../monster-ai.md), superseded by the current comparison where verdicts differ.
- [#93](https://github.com/Project-Resurrected/resurrected-09/issues/93) and its [owner hold comment](https://github.com/Project-Resurrected/resurrected-09/issues/93#issuecomment-6815752858).
- Open family issues [#100](https://github.com/Project-Resurrected/resurrected-09/issues/100), [#101](https://github.com/Project-Resurrected/resurrected-09/issues/101), [#102](https://github.com/Project-Resurrected/resurrected-09/issues/102), [#104](https://github.com/Project-Resurrected/resurrected-09/issues/104), [#105](https://github.com/Project-Resurrected/resurrected-09/issues/105), [#106](https://github.com/Project-Resurrected/resurrected-09/issues/106), [#107](https://github.com/Project-Resurrected/resurrected-09/issues/107); [#106 comments](https://github.com/Project-Resurrected/resurrected-09/issues/106#issuecomment-6823899330) include the shadow cooldown interaction.
- [Current conversion map](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/109d-to-113c-column-map.tsv), [converter](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/to_113c.py) and [merge](https://github.com/Project-Resurrected/resurrected-09/blob/26a0dca2d4b3ca81d8291c0d3e45e21d717202ce/merge/merge_109d.py).


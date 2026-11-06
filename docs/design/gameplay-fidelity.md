# Gameplay fidelity and acceptance

Acceptance policy for [issue #4](https://github.com/synpoox/project-09-clean/issues/4), developed through the grill-with-docs interview. The project owner accepted the individual decisions and confirmed the consolidated policy on November 6, 2026. No implementation or runtime validation has occurred.

## Settled scope

- The initial reference is Lord of Destruction 1.09d single-player. Classic and historical Realm/server rules require separate scope decisions.
- Item coverage includes newly generated items plus an explicitly curated list of legacy, imported, or bugged items. The list is still to be defined.
- The intended result is an approximation as close as practical within the D2R engine, rather than one-to-one parity. Exact presentation parity is not the goal.
- D2R graphics, audio, and interface are the default presentation. The port pursues 1.09d combat rules, progression, itemization, and gameplay timing. Presentation differences that materially change gameplay information or behavior require review.
- Issue #4 starts with reproducible 1.09d bugs and quirks included by default, with explicit exceptions for deviations.
- Gameplay behaviors receive one of three explicit dispositions: exact, approximation, or cut. Evidence from investigation is required to claim a D2R limitation; an accepted restoration cost can also justify a deliberate trade-off.
- Exact means matching observable 1.09d gameplay behavior under defined conditions, including relevant outcomes, interactions, and edge cases. Identical internal code or data structures are not required. Matching a tooltip alone does not establish exactness.
- Cut means a behavior or item is deliberately unsupported. Supporting a D2R substitute instead counts as an approximation. Omitting a selected historical item is a cut; supporting it with altered quirks is an approximation.
- The project owner approves approximations and cuts. Each proposal records reference behavior, intended port behavior, reason, evidence, and gameplay consequences. Routine implementation may proceed within settled criteria; accepting fidelity trade-offs remains the owner's decision.
- Selecting a curated historical item means supporting its explicitly specified properties and quirks. Acquisition is decided separately; selection does not automatically require recreating the exploit that produced an item.
- Provisional implementations are permitted when authentic reference behavior is uncertain. Evidence, confidence, and unresolved questions are recorded; these implementations remain unverified and do not count as demonstrated fidelity.
- The policy applies across combat, skills, monsters, progression, quests, maps, item generation, vendors, persistence, and their interactions, including reproducible bugs. This policy does not require every system to be complete for a particular release; release scope is a separate decision in issue #8.

## Exactness criteria

- Gameplay timing includes action durations, breakpoints, cooldowns, and event ordering. D2R may render animations differently. Comparisons use gameplay event timing; measurement tolerances must be stated and justified and cannot conceal a changed breakpoint or outcome.
- Random behavior must preserve outcome rules and distributions, including relevant dependencies between rolls. Matching an average alone is insufficient. Identical seeded sequences are unnecessary unless the sequence itself creates an observable gameplay property that needs preservation.
- Every exactness claim requires a reproducible comparison recording reference conditions, expected and observed behavior, relevant edge cases, and evidence provenance.
- Deterministic behavior requires matching outcomes. Random behavior requires justified sampling and statistical criteria. Insufficient evidence leaves a claim unverified.
- Acceptance applies to the tested conditions; it does not establish blanket fidelity for an entire system.

## Acceptance of approximations and cuts

- Each approximation states the allowed difference and its limits. Each cut states what is absent and any affected dependencies.
- Both require reproducible acceptance checks against the approved port behavior. Approval of a trade-off does not establish that its implementation works.
- An approximated historical item must exhibit its approved altered properties. Where a cut affects progression, acceptance must demonstrate that progression remains workable without it.

## Acceptance records and revalidation

- Records identify the tested LoD reference, D2R build, loader, enabled patches and extensions, configuration, and comparison procedure.
- Revalidate affected claims when relevant changes could affect their results. The need for revalidation is based on the affected behavior, rather than automatically invalidating every claim.
- A changed fidelity trade-off returns to the project owner for approval. Unchanged approved behavior does not require repeated approval.

## Evidence status

Issue #3 provides a proposed evidence protocol, but its research did not authenticate a reference installation or certify particular mechanics. D2R feasibility and historical reference behavior must be distinguished when judging a difference.

## Separate work

- Define the specific curated historical-item list and each entry's properties, quirks, and acquisition method.
- Establish authenticated reference observations and behavior-specific comparison cases, timing measurements, and statistical criteria. This interview establishes policy, not evidence that any mechanic already passes it.
- Technical approach, individual D2R convenience exceptions, multiplayer, release scope, and exact D2R/loader versions are tracked separately in issues #5 through #9.

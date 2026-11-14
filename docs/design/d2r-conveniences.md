# D2R convenience review

Design interview for GitHub issue #6. This is an incomplete decision record,
not approval to implement any candidate.

## Agreed scope

Review these candidates individually against the gameplay fidelity policy
agreed in issue #4:

- Automatic gold pickup.
- Personal and shared stash capacity.
- Item transfers between characters.
- Quick cast.
- Controller targeting.
- Additional item and stat information.

Verify candidate behavior on the target runtime before deciding. Inclusion in
this list does not establish availability or approve a fidelity exception.

## Interview answers

The owner accepted the initial inventory above and rejected making preservation
of 1.09d storage pressure and item-transfer friction take priority over convenience.
Specific retained conveniences, limits, and accepted gameplay effects remain open.

## Approved exception decisions

### Shared storage and character transfers

Retain shared storage and easier transfers between the player's own characters.
The owner accepts that convenient pooling of equipment and supplies can accelerate
progression. It can also increase retained wealth and reduce transfer friction.
Exact capacity, transfer restrictions, runtime behavior, and acceptance checks
remain to be resolved. This approves the intended behavior, not its implementation
or verification.
The Reign of the Warlock shared stash is for Reign of the Warlock characters only; see [docs/differences.md](../differences.md) (#81).

### Personal stash capacity

Retain the target runtime's expanded personal stash as a fidelity exception.
The owner accepts keeping more equipment and supplies, reducing storage pressure
and increasing retained wealth and equipment available for future progression.
Verify the actual target capacity before specifying acceptance checks. Capacity
and historical comparisons are not yet verified.

## Outstanding work

For each candidate, establish reference and target behavior, decide the intended
behavior, and record progression/economy effects, evidence, and acceptance checks
under the existing fidelity policy. Resolve individual decisions or scope follow-up
issues before completing issue #6.

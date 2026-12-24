# Resurrected 09

The domain language of Resurrected 09.

## Language

**Resurrected 09**:
A Lord of Destruction 1.09d recreation in Diablo II: Resurrected. It is a D2R mod reproducing 1.09d single-player gameplay as close to 1:1 as the engine allows, with D2R's graphics, audio and UI. Classic, Expansion and Reign of the Warlock characters can all be created; supporting Expansion characters only is planned (#389).
_Avoid_: Project 09, project-09

**Reference install**:
The frozen, hash-recorded Lord of Destruction 1.09d game files that every comparison is made against, for every game mode (Classic, Expansion, Reign of the Warlock).
_Avoid_: Diablo 09 (a separate third-party mod)

**Difference**:
Any listed place where Resurrected 09 differs, or might differ, from 1.09d gameplay, with the game it plays like (`D2R`, `1.09d`, `same`) and checked by the table-diff gate. Listed in `docs/differences.md`.
_Avoid_: deviation (except the `Deviation` column header, which the table-diff gate reads), exception, approximation, disposition

**Classic import**:
Turning classic `.txt` tables into D2R's schemas, shared through d2rAI-toolkit (found by the toolkit finder, pinned in `toolkit.version`).

**Table set**:
One of D2R's two copies of the tables: `excel/base/` (read by Expansion (Lord of Destruction) characters) and `excel/` (read by Reign of the Warlock characters). The two sets are clones of each other: Resurrected 09 writes the same 1.09d tables into both and keeps them in sync, so every game mode gets the same tables and it does not matter which set a Classic character reads.
_Avoid_: bank

**Column map**:
The mapping from each 1.09d table column to its 1.13c column or columns, with the transform each needs. Generated from scripts, never hand-edited.
_Avoid_: using it for the rename map

**Rename map**:
The short list of columns D2R renamed from 1.13c, used when merging 1.13c-shaped tables onto D2R's.
_Avoid_: column map

**Placeholder row**:
A D2R row with no 1.09d counterpart, kept disabled at its row number so the rows after it keep theirs: the Warlock rows, and the content added after 1.09d. Rows a kept convenience needs stay enabled and are listed as differences instead.

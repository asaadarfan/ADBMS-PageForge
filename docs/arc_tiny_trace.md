# ARC on tiny.trace with 3 frames: the four lists, step by step

The brief asks the team to draw T1, T2, B1 and B2 for `tiny.trace` before coding ARC.
This table is that drawing. It was printed from `ArcPolicy`'s list accessors after each access, and was checked by hand against the four cases of the paper.

- c = 3, p starts at 0. Every list is shown **LRU first**: the leftmost page is the next to leave that list.
- T1 and T2 hold resident pages. B1 and B2 hold ghosts, which are page IDs only.
- "B1 ghost" or "B2 ghost" marks a miss on a page that is still remembered in that ghost list. Those are cases II and III, and they move p.

| t | Access | Result | p | T1 | T2 | B1 | B2 | Evictions | Write-backs |
|---|---|---|---|---|---|---|---|---|---|
| 0 | 1R | miss | 0 | [1] | [] | [] | [] | 0 | 0 |
| 1 | 2R | miss | 0 | [1 2] | [] | [] | [] | 0 | 0 |
| 2 | 3W | miss | 0 | [1 2 3] | [] | [] | [] | 0 | 0 |
| 3 | 1R | hit | 0 | [2 3] | [1] | [] | [] | 0 | 0 |
| 4 | 4R | miss | 0 | [3 4] | [1] | [2] | [] | 1 | 0 |
| 5 | 2R | miss (B1 ghost) | 1 | [4] | [1 2] | [3] | [] | 2 | 1 |
| 6 | 5W | miss | 1 | [4 5] | [2] | [3] | [1] | 3 | 1 |
| 7 | 1R | miss (B2 ghost) | 0 | [5] | [2 1] | [3 4] | [] | 4 | 1 |
| 8 | 2R | hit | 0 | [5] | [1 2] | [3 4] | [] | 4 | 1 |
| 9 | 3R | miss (B1 ghost) | 1 | [5] | [2 3] | [4] | [1] | 5 | 1 |
| 10 | 4W | miss (B1 ghost) | 2 | [5] | [3 4] | [] | [1 2] | 6 | 1 |
| 11 | 5R | hit | 2 | [] | [3 4 5] | [] | [1 2] | 6 | 1 |
| 12 | 1R | miss (B2 ghost) | 1 | [] | [4 5 1] | [] | [2 3] | 7 | 1 |
| 13 | 6R | miss | 1 | [6] | [5 1] | [] | [2 3 4] | 8 | 2 |
| 14 | 2R | miss (B2 ghost) | 0 | [] | [5 1 2] | [6] | [3 4] | 9 | 2 |
| 15 | 1W | hit | 0 | [] | [5 2 1] | [6] | [3 4] | 9 | 2 |
| 16 | 3R | miss (B2 ghost) | 0 | [] | [2 1 3] | [6] | [4 5] | 10 | 3 |
| 17 | 7R | miss | 0 | [7] | [1 3] | [6] | [5 2] | 11 | 3 |
| 18 | 1R | hit | 0 | [7] | [3 1] | [6] | [5 2] | 11 | 3 |
| 19 | 2R | miss (B2 ghost) | 0 | [] | [3 1 2] | [6 7] | [5] | 12 | 3 |
| 20 | 3R | hit | 0 | [] | [1 2 3] | [6 7] | [5] | 12 | 3 |
| 21 | 4R | miss | 0 | [4] | [2 3] | [6 7] | [1] | 13 | 4 |
| 22 | 5R | miss | 0 | [5] | [2 3] | [7 4] | [1] | 14 | 4 |
| 23 | 1R | miss (B2 ghost) | 0 | [] | [2 3 1] | [7 4 5] | [] | 15 | 4 |

Final line: `arc,3,6,18,15,4,0.2500`, which matches Table 5 (6 hits, 18 misses, 15 evictions, 4 write-backs).

## Steps worth explaining in the viva

- **t=3, hit in T1.** Page 1 moves to the MRU end of T2. A page seen twice is now "frequent".
- **t=4, case IV-B.** Page 4 is new and the cache is full. |T1| = 2 > p = 0, so REPLACE takes T1's LRU page (2) into B1.
- **t=5, case II (B1 ghost).** Page 2 was evicted from T1 too early. ARC sets p = min(0 + max(|B2|/|B1|, 1), 3) = 1. Then REPLACE: |T1| = 2 > 1, so page 3 goes to B1. Page 3 was written at t=2, so this is a write-back. Page 2 comes back into T2.
- **t=7, case III (B2 ghost).** Page 1 was evicted from T2 too early. ARC sets p = max(1 - max(|B1|/|B2|, 1), 0) = 0. Then REPLACE: |T1| = 2 > p = 0, so T1's LRU page (4) goes to B1.
- **t=10, a dirty page in B1.** Page 4 is written while it is loaded back from B1. Its write-back happens at t=13, when it leaves T2 for B2.
- **t=21, case IV-B with total = 2c.** Page 4 is new and |T1|+|T2|+|B1|+|B2| = 6. ARC first drops the LRU ghost of B2 (5). Then REPLACE: |T1| = 0, so T2's LRU page (1) goes to B2.
- **t=22, case IV-A.** |T1|+|B1| = 3 = c and |T1| < c, so ARC drops B1's LRU ghost (6). Then REPLACE: |T1| = 1 > p = 0, so page 4 goes to B1.

Case IV-A with |T1| = c, where T1's LRU page is dropped from the cache instead of becoming a ghost, never happens in this trace. A unit test covers it (`ArcPolicy.DropsT1LruWhenT1FullAndB1Empty`).

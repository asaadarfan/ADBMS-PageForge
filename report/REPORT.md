# PageForge Lite: Buffer Pool and Index Simulator — Experiment Report

> The submitted report is the IEEE-format PDF, [PageForge_Report.pdf](PageForge_Report.pdf). This file holds the same results in Markdown.

**Course:** Advanced DBMS · **Instructor:** Ahsan Shah · **Team:** Asaad Arfan Miana (2024115), Deepak Kumar (2024149), Yousaf Rehman (2024490), Asfar Javed (2024356)

## 1. What we measured

We ran all four replacement policies (LRU, Clock, LRU-2, ARC) at 32 and 128 frames on:
- the three buffer traces (`zipf_reads`, `scan_pollution`, `mixed`);
- `idx_point` with both indexes;
- `idx_range` with the B+tree.

That is 48 runs. Every run was produced by `scripts/run_experiments.sh`, and the figures by `scripts/make_figures.py`. Our build reproduces every published check: Table 5 for all four policies, and both tiny index dumps and structure lines (`hash,3,4,2,2,1,30`, `btree,3,9,5,1,1,8,56`).

Hit ratio over a whole index run mixes the insert phase with the lookups. So for the index workloads we also report the **lookup phase on its own**. We got it by running only the 2,000 inserts and subtracting that from the full run. This is exact, because the inserts-only run is the first part of the full run, with the same policy state. We also counted lookup misses at each B+tree level (`level_misses` tool).

## 2. Results: all 48 runs

Hits, misses, hit ratio and write-backs (WB) per run. The left block is 32 frames and the right block is 128 frames. **Bold** marks the best hit ratio for that workload and size.

<div align="center"><b>32 frames</b> (left four columns) · <b>128 frames</b> (right four columns)</div>

| Workload | Policy | Hits | Misses | Hit ratio | WB | Hits | Misses | Hit ratio | WB |
|---|---|--:|--:|--:|--:|--:|--:|--:|--:|
| zipf_reads | LRU | 2,350 | 2,650 | 0.4700 | 0 | 3,616 | 1,384 | 0.7232 | 0 |
|  | Clock | 2,249 | 2,751 | 0.4498 | 0 | 3,565 | 1,435 | 0.7130 | 0 |
|  | LRU-2 | 2,859 | 2,141 | **0.5718** | 0 | 3,803 | 1,197 | **0.7606** | 0 |
|  | ARC | 2,771 | 2,229 | 0.5542 | 0 | 3,705 | 1,295 | 0.7410 | 0 |
| scan_pollution | LRU | 850 | 1,650 | 0.3400 | 0 | 850 | 1,650 | 0.3400 | 0 |
|  | Clock | 850 | 1,650 | 0.3400 | 0 | 850 | 1,650 | 0.3400 | 0 |
|  | LRU-2 | 970 | 1,530 | **0.3880** | 0 | 970 | 1,530 | **0.3880** | 0 |
|  | ARC | 970 | 1,530 | **0.3880** | 0 | 970 | 1,530 | **0.3880** | 0 |
| mixed | LRU | 1,711 | 3,789 | 0.3111 | 326 | 2,475 | 3,025 | 0.4500 | 205 |
|  | Clock | 1,663 | 3,837 | 0.3024 | 331 | 2,394 | 3,106 | 0.4353 | 251 |
|  | LRU-2 | 2,277 | 3,223 | **0.4140** | 162 | 2,872 | 2,628 | **0.5222** | 88 |
|  | ARC | 2,175 | 3,325 | 0.3955 | 208 | 2,772 | 2,728 | 0.5040 | 173 |
| idx_point (hash) | LRU | 9,780 | 5,052 | 0.6594 | 2347 | 11,299 | 3,533 | 0.7618 | 1753 |
|  | Clock | 9,717 | 5,115 | 0.6551 | 2347 | 11,265 | 3,567 | 0.7595 | 1753 |
|  | LRU-2 | 9,398 | 5,434 | 0.6336 | 2653 | 10,445 | 4,387 | 0.7042 | 1883 |
|  | ARC | 10,082 | 4,750 | **0.6797** | 2342 | 11,452 | 3,380 | **0.7721** | 1734 |
| idx_point (B+tree) | LRU | 18,057 | 18,602 | 0.4926 | 3541 | 27,202 | 9,457 | 0.7420 | 2769 |
|  | Clock | 17,351 | 19,308 | 0.4733 | 3550 | 26,831 | 9,828 | 0.7319 | 2797 |
|  | LRU-2 | 15,240 | 21,419 | 0.4157 | 3316 | 19,650 | 17,009 | 0.5360 | 2437 |
|  | ARC | 21,002 | 15,657 | **0.5729** | 3487 | 28,441 | 8,218 | **0.7758** | 2700 |
| idx_range (B+tree) | LRU | 12,196 | 14,009 | 0.4654 | 3542 | 17,933 | 8,272 | 0.6843 | 2771 |
|  | Clock | 11,766 | 14,439 | 0.4490 | 3551 | 17,626 | 8,579 | 0.6726 | 2801 |
|  | LRU-2 | 10,503 | 15,702 | 0.4008 | 3316 | 13,819 | 12,386 | 0.5273 | 2435 |
|  | ARC | 14,109 | 12,096 | **0.5384** | 3487 | 19,106 | 7,099 | **0.7291** | 2702 |

Structure lines for the large index files (the same under every policy):
- `hash,12,710,708,11,3620,14832` for `idx_point`;
- `btree,6,936,681,249,3620,0,36659` for `idx_point`;
- `btree,6,936,681,249,2000,4112,26205` for `idx_range`.

![Figure 1](../results/figures/fig1_trace_hit_ratio.png)
*Figure 1. Hit ratio on the buffer traces. LRU-2 and ARC lead everywhere. On `scan_pollution` each policy scores the same at 32 and 128 frames.*

![Figure 2](../results/figures/fig2_index_hit_ratio.png)
*Figure 2. Hit ratio over the whole index runs. ARC leads every index workload, and LRU-2 is last on all of them.*

## 3. Why each policy wins or loses

**LRU.** LRU only knows recency, so a page used once looks as valuable as a hot page.
- **`zipf_reads` and `mixed`:** every miss on a cold, once-read page goes to the most-recent end and pushes hot pages toward eviction. At 32 frames LRU is about 10 points behind LRU-2 on both traces.
- **`scan_pollution`:** this shows *scan pollution* in its purest form. Each round's 300-page scan is larger than the pool, so it flushes all 30 hot pages. Each round re-misses all 30, giving 5 × 170 = 850 hits at both 32 and 128 frames, which is why adding memory does not help. The scan itself never hits, because a 300-page loop is longer than 128 frames.
- **Write-backs:** the scans in `mixed` also push out hot dirty pages, so LRU writes back 205 pages at 128 frames against LRU-2's 88.
- **Indexes:** LRU does well. Every lookup touches the B+tree root and level 2, so at 128 frames those never miss (Figure 4). The hash directory, touched by every operation, also never misses under any policy.

**Clock.** Clock approximates LRU with one reference bit per frame. After a sweep clears the bits, Clock cannot tell which of the recently referenced pages came first.
- It finishes 0.2 to 2 points below LRU on every other workload, and has the most write-backs on `mixed` (251 at 128 frames).
- It is identical to LRU on `scan_pollution`: the scan sets every bit, so the hot pages lose their second chance.
- In return it is the cheapest policy: a hit only sets a bit.

**LRU-2.** LRU-2 is the best policy on the raw traces:
- `zipf_reads`: 0.5718 and 0.7606;
- `mixed`: 0.4140 and 0.5222, with the fewest write-backs;
- `scan_pollution`: tied with ARC at 970 hits.

The reason is that a page with one access is evicted first. Scan pages and the cold Zipf tail are thrown out, and hot pages, which quickly get a second access, stay. On `scan_pollution` every hot read in rounds 2 to 5 is a hit (170 + 4 × 200 = 970).

The same rule makes LRU-2 the **worst** policy on every index workload. On the B+tree at 128 frames it reaches 0.5360 against ARC's 0.7758. The cause is *a page that is read once and then forgotten*:
- History is deleted on eviction, and almost every frame is held by pages that already have two accesses.
- So a newly loaded page waits in effectively one free frame, and the next miss evicts it.
- During a B+tree lookup, that next miss is often the next level down in the same lookup.
- In the `idx_point` lookup phase at 128 frames, 11,824 of 11,827 evictions removed a page that had only one access.
- Lookups missed at level 2, directly below the root, 982 times at both 32 and 128 frames. LRU and ARC never miss there at 128 frames.

**ARC.** ARC is the best policy on every index workload, at both sizes, and second on the raw traces, within 2 points of LRU-2.
- **Scans:** scan pages enter T1 and leave through the ghost list B1, while pages used twice sit in T2. So scans never reach the hot set, and ARC ties LRU-2 on `scan_pollution`.
- **Indexes:** the upper B+tree levels settle in T2, and leaves pass through T1. Unlike LRU-2, a leaf that was evicted too early comes back as a B1 ghost hit. That makes ARC grow T1, so new pages are not starved.
- Figure 4 shows the result. At 128 frames ARC misses level 3 only 6 times in 4,000 lookups (LRU: 92). At 32 frames it misses level 2 only 17 times (LRU: 463, LRU-2: 982).

![Figure 4](../results/figures/fig4_btree_level_misses.png)
*Figure 4. Lookup-phase misses per B+tree level on `idx_point`. The root and upper levels stay hot under LRU, Clock and ARC. LRU-2 misses even level 2, because new pages are evicted before their second access.*

## 4. Extendible hash vs B+tree

| `idx_point` | Extendible hash | B+tree |
|---|--:|--:|
| Pages created | 711 (710 buckets + directory) | 936 (682 leaves + 254 internal) |
| Shape | global depth 12, 4,096 directory entries | height 6, leaves 73% full (2.93 of 4 keys) |
| Page accesses per lookup | 2 | 6 |
| Page accesses per insert (average) | 3.4 | 6.3 |
| Total accesses, whole file | 14,832 | 36,659 |
| Misses per lookup, ARC, 32 / 128 frames | **0.60 / 0.41** | 2.50 / 1.25 |

![Figure 3](../results/figures/fig3_hash_vs_btree_misses.png)
*Figure 3. Pages read from disk per lookup in the `idx_point` lookup phase. Under every policy the hash needs about a third or less of the B+tree's reads.*

**Lookups.** A hash lookup costs exactly two page accesses: the directory, which is always resident, and one bucket.

A B+tree lookup costs one access per level, which is six here. The tree is tall for only 2,000 keys because a node holds at most 4 keys, and a split leaves the leaves only about 73% full.

The B+tree's whole-run hit ratio (0.7758 with ARC at 128 frames) looks better than the hash's (0.7721). But that is misleading, because many of its hits are cheap repeat reads of the root and upper levels. What matters is pages read from disk per lookup, and there the hash needs 0.41 against the B+tree's 1.25.

**Pages created.** The B+tree creates more pages (936 against 711). The hash's directory, though, grew to 4,096 entries for only 710 buckets. With hash(k) = k, at least one bucket's keys shared so many low bits that it had to split down to local depth 12, and the whole directory doubled to match.

**Range scans.** Only the B+tree can answer a range scan. Its leaves are sorted and linked, so a scan descends once and then walks about 70 neighbouring leaves (around 206 keys per scan in `idx_range`).

A hash puts neighbouring keys in unrelated buckets on purpose. A range query would have to probe every possible key value in the range, or read all 710 buckets.

## 5. Recommendations

The brief expects the three clients to need different policies. In our measurements the conflict shows up in the **index** and in the **cost**, not in the policy:
- ARC is best, or within 2 points of best, on every workload.
- Every other policy is clearly worst somewhere: LRU and Clock on scans, LRU-2 on indexes.
- Summed over each client's main workloads, ARC has the fewest misses for all three clients.

| Client (frames) | Recommendation | Total misses on its main workloads: LRU / Clock / LRU-2 / **ARC** |
|---|---|---|
| Edge device (32) | **ARC + extendible hash** | 7,702 / 7,866 / 7,575 / **6,979** |
| Fast-lookup (128) | **ARC + extendible hash** | 17,399 / 17,936 / 25,221 / **15,621** |
| Analytics (128) | **ARC + B+tree** | 9,922 / 10,229 / 13,916 / **8,629** |

**Edge device.**
- **Why ARC:** it keeps a sensible hit ratio with very little memory. It scores 0.5542 on `zipf_reads`, close to LRU-2's 0.5718, and is best on `idx_point` with the hash (0.6797). LRU-2 drops to 0.6336 there.
- **Why the hash:** at 32 frames a six-level B+tree cannot stay resident, and it reads 2.50 pages per lookup against the hash's 0.60.
- **Cost:** ARC tracks up to 2c = 64 page IDs (32 resident and up to 32 ghosts). At roughly 70 bytes per entry in our linked-list and hash-map implementation (an estimate), that is about 4.5 KB, against 128 KB of 4 KB frames. Every access is O(1): a hash lookup and a list move, plus on a miss at most one ghost trim and one move into a ghost list.
- **Alternative:** Clock needs only one bit per frame, but would cost about 10 points of hit ratio on `zipf_reads` (2,751 misses against 2,229).
- **The hash's own cost:** its 4,096-entry directory is about 32 KB of pointers. That is the index's main memory cost on this device.

**Fast-lookup application.**
- **Why ARC:** LRU-2 wins `zipf_reads` and `mixed` by about 2 points, but loses 6.8 points on `idx_point` with the hash and 24 points with the B+tree. That is 61% more total misses than ARC. ARC is the safe choice for skewed point lookups through an index.
- **Why the hash:** it needs two page accesses per lookup and 0.41 disk reads per lookup at 128 frames, against the B+tree's six accesses and 1.25 reads.
- **Cost:** ARC tracks up to 256 page IDs (about 18 KB), with O(1) work per access. LRU-2 would cost more per access, because it keeps two timestamps per page in an ordered set, so every access is O(log c).

**Analytics user.**
- **Why the B+tree:** it is required, because only it can answer range scans.
- **Why ARC:** it keeps hot pages through long scans. On `scan_pollution`, every hot read after the first round is a hit (970 hits against 850 for LRU and Clock). On `idx_range` it reaches 0.7291 against LRU's 0.6843 and LRU-2's 0.5273, and in the lookup-and-scan phase it misses 18% less than LRU (3,868 against 4,738).
- **Cost:** the same ARC cost as above. The B+tree costs 936 pages for 2,000 keys and six accesses per lookup.

**What would change our choice.** On a device where the per-access CPU work matters more than misses, Clock is the fallback. For a client with no index, reading only raw page traces, LRU-2 gains about 2 points over ARC.

## 6. Limitation

The simulation treats every miss as equally expensive. It ignores time and disk speed: no latency, no queueing, and no difference between sequential and random reads. Write-backs also cost nothing extra.

On a real disk, the 300 sequential scan reads in `scan_pollution` would be much cheaper than the same number of random leaf reads. Write-backs would also delay the miss that caused them.

In the same spirit, the hash directory always counts as one page, even when its 4,096 entries would need several real pages. A real hash index would therefore read slightly more than two pages per lookup.

---
*Reproduce:* `cmake -S . -B build && cmake --build build`, then `bash scripts/run_experiments.sh` and `python scripts/make_figures.py`.

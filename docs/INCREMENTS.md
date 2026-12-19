# PageForge Lite: work split into 4 increments

Each increment is one person's module, built on top of the previous one.
Each one is roughly a quarter of the work and is checked against the brief's tests before the next one starts.

| # | Owner | Module | Brief parts covered | Done when |
|---|-------|--------|---------------------|-----------|
| 1 | Asaad Arfan Miana | **Core simulator, LRU and Clock**: CMake build, policy interface, trace reader, buffer pool loop (hit/miss/eviction/write-back counting), `sim` program, LRU, Clock, GoogleTest setup | Part 1 (15), first third of Part 2 | `sim tiny.trace 3 lru` and `... clock` match Table 5 |
| 2 | Deepak Kumar | **LRU-2 and ARC**: two more policy classes plugged into the factory, no change to the buffer pool loop; the ARC T1/T2/B1/B2 hand trace for `tiny.trace` | Rest of Part 2 | All four rows of Table 5 match |
| 3 | Yousaf Rehman | **Extendible hash and `index_sim`**: the page-access layer (buffer pool + `--dump`), the `index_sim` program, extendible hash (directory, split, doubling), plus the script that runs all 48 experiments into a CSV | Part 3 (15), Part 5 data | `--dump` matches `expected/idx_tiny_hash_page_accesses.txt`; structure line `hash,3,4,2,2,1,30` |
| 4 | Asfar Javed | **B+tree, graphs and report**: B+tree (insert, leaf and internal splits, get, range scan through linked leaves, lazy delete) in `index_sim`, graphs from the CSV, the 4-5 page report | Part 4 (20), Part 5 (25) | `--dump` matches `expected/idx_tiny_btree_page_accesses.txt`; structure line `btree,3,9,5,1,1,8,56`; report done |

Everyone must be able to explain every policy and both indexes in the viva.

## Layout

```
CMakeLists.txt
include/pageforge/   headers (types, policy interface, policies, buffer pool, trace reader)
src/                 library sources (pageforge_core)
apps/                sim_main.cpp (and index_sim_main.cpp from increment 3)
tests/               GoogleTest tests
traces/, expected/   supplied data
```

## Build

```
cmake -S . -B build && cmake --build build
./build/sim traces/tiny.trace 3 lru
./build/index_sim traces/idx_tiny_hash.ops hash 3 lru --dump
ctest --test-dir build
bash scripts/run_experiments.sh        # all 48 runs + lookup-phase and per-level extras -> results/*.csv
python scripts/make_figures.py         # graphs -> results/figures/*.png (needs matplotlib)
```

The report is [report/REPORT.md](../report/REPORT.md); its figures are read from `results/figures/`.

AddressSanitizer: `cmake -S . -B build-asan -DPAGEFORGE_ASAN=ON` (GCC/Clang on Linux or macOS).

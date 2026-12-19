# PageForge Lite

A buffer pool and index simulator in C++17, built for the Advanced DBMS course project (instructor: Ahsan Shah, FCSE, GIK Institute).

The simulator runs four page-replacement policies (LRU, Clock, LRU-2 and ARC) on page-access traces. It also has two indexes, an extendible hash and a B+tree, whose buckets and nodes are stored in pages, so every index operation becomes a stream of page accesses for the buffer pool.

## Team

| Member | Reg. no. | Part |
|---|---|---|
| Asaad Arfan Miana | 2024115 | Part 1: simulator core, trace reader, buffer pool, LRU and Clock, CMake and GoogleTest setup |
| Deepak Kumar | 2024149 | Part 2: LRU-2 and ARC, ARC hand trace |
| Yousaf Rehman | 2024490 | Part 3: extendible hash, page-access layer, `index_sim`, experiment script |
| Asfar Javed | 2024356 | Part 4: B+tree, figures, report |

## Build

Requirements: a C++17 compiler and CMake 3.16 or newer. GoogleTest is used if it is installed; otherwise CMake downloads it.

```
cmake -S . -B build
cmake --build build
```

Run the tests:

```
ctest --test-dir build
```

Build with AddressSanitizer (GCC or Clang):

```
cmake -S . -B build-asan -DPAGEFORGE_ASAN=ON
cmake --build build-asan
ctest --test-dir build-asan
```

## Run

Buffer pool on a trace:

```
./build/sim <trace_file> <frames> <policy>        # policy = lru | clock | lru2 | arc
./build/sim traces/tiny.trace 3 lru
```

It prints one line: `<policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>`.

Index through the buffer pool:

```
./build/index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]
./build/index_sim traces/idx_tiny_btree.ops btree 3 lru --dump
```

It prints the index structure line, then the buffer pool line. With `--dump` it first prints every page access as `<page_id> <R|W>`.

### On Windows (VS Code, MinGW or Visual Studio)

The same CMake commands work. In VS Code, open the folder, pick a compiler kit in the CMake Tools status bar, then build. Run the programs with Windows paths:

```
build\sim.exe traces\tiny.trace 3 lru
build\index_sim.exe traces\idx_tiny_btree.ops btree 3 lru --dump
```

With Visual Studio the programs are in `build\Release\` and the tests run with `ctest --test-dir build -C Release`. The experiment script is a bash script: run it from Git Bash (or choose "Git Bash" as the VS Code terminal).

## Experiments

```
bash scripts/run_experiments.sh     # all 48 runs -> results/results.csv (+ extra CSVs)
python scripts/make_figures.py      # graphs -> results/figures/ (needs matplotlib)
```

## Validation

| Check | Result |
|---|---|
| `tiny.trace`, 3 frames (H/M/E/WB) | LRU 4/20/17/4, Clock 3/21/18/4, LRU-2 9/15/12/3, ARC 6/18/15/4 |
| `idx_tiny_hash.ops` | `hash,3,4,2,2,1,30`, dump matches `expected/` |
| `idx_tiny_btree.ops` | `btree,3,9,5,1,1,8,56`, dump matches `expected/` |

## Layout

```
include/pageforge/   headers: policy interface, policies, buffer pool, readers, indexes
src/                 library sources
apps/                sim, index_sim, level_misses (analysis tool for the report)
tests/               GoogleTest tests
traces/, expected/   supplied input data and expected page-access sequences
scripts/             experiment and figure scripts
results/             CSV results and figures
report/              the report (PageForge_Report.pdf) and a Markdown version
docs/                work split and the ARC hand trace for tiny.trace
```

## Report

The report is [report/PageForge_Report.pdf](report/PageForge_Report.pdf).

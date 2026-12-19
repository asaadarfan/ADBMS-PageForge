#!/usr/bin/env bash
# Runs the 48 experiments of the brief (Section 6) and writes them as CSV.
#
#   24 = 3 buffer traces (zipf_reads, scan_pollution, mixed) x 2 sizes x 4 policies
#   16 = idx_point x {hash, btree}                            x 2 sizes x 4 policies
#    8 = idx_range x btree                                    x 2 sizes x 4 policies
#
# Usage: scripts/run_experiments.sh [out_dir]      (default: results)
# Build first: cmake -S . -B build && cmake --build build
# BIN_DIR=path overrides where sim and index_sim are looked for.
#
# Output:
#   <out_dir>/results.csv     one row per run:
#       workload,index,frames,policy,hits,misses,evictions,writebacks,hit_ratio,accesses,status
#       index is "none" for plain traces; accesses = page accesses the run made.
#       status is "ok", or "error" if the run failed (the numbers are then empty).
#   <out_dir>/structure.csv   the index structure line of each index run.

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TRACES="$ROOT/traces"
OUT="${1:-$ROOT/results}"
FRAMES=(32 128)
POLICIES=(lru clock lru2 arc)

find_bin() {
  local name="$1" dir
  for dir in ${BIN_DIR:+"$BIN_DIR"} "$ROOT/build" "$ROOT/build/Release" \
             "$ROOT/build/RelWithDebInfo" "$ROOT/build/Debug"; do
    if [[ -x "$dir/$name" ]]; then echo "$dir/$name"; return 0; fi
    if [[ -x "$dir/$name.exe" ]]; then echo "$dir/$name.exe"; return 0; fi
  done
  echo "error: cannot find '$name'; build the project first or set BIN_DIR" >&2
  exit 1
}

SIM="$(find_bin sim)"
INDEX_SIM="$(find_bin index_sim)"

mkdir -p "$OUT"
RESULTS="$OUT/results.csv"
STRUCTURE="$OUT/structure.csv"
echo "workload,index,frames,policy,hits,misses,evictions,writebacks,hit_ratio,accesses,status" > "$RESULTS"
echo "workload,index,frames,policy,structure_line" > "$STRUCTURE"

runs=0
failed=0

# A pool line is: policy,frames,hits,misses,evictions,writebacks,hit_ratio
pool_fields() { echo "$1" | cut -d, -f3-7; }

record_failure() {  # workload index frames policy message
  echo "$1,$2,$3,$4,,,,,,,error" >> "$RESULTS"
  echo "  FAILED: $1 $2 $3 $4: $5" >&2
  failed=$((failed + 1))
}

# ---- Buffer pool traces ----
for trace in zipf_reads scan_pollution mixed; do
  for frames in "${FRAMES[@]}"; do
    for policy in "${POLICIES[@]}"; do
      runs=$((runs + 1))
      if line="$("$SIM" "$TRACES/$trace.trace" "$frames" "$policy" 2>&1 | tr -d '\r')" \
         && [[ "$line" == "$policy,$frames,"* ]]; then
        hits="$(echo "$line" | cut -d, -f3)"
        misses="$(echo "$line" | cut -d, -f4)"
        echo "$trace,none,$frames,$policy,$(pool_fields "$line"),$((hits + misses)),ok" >> "$RESULTS"
      else
        record_failure "$trace" none "$frames" "$policy" "$line"
      fi
    done
  done
done

# ---- Index workloads ----
run_index() {  # ops_name index
  local ops="$1" index="$2" frames policy out structure pool accesses
  for frames in "${FRAMES[@]}"; do
    for policy in "${POLICIES[@]}"; do
      runs=$((runs + 1))
      if out="$("$INDEX_SIM" "$TRACES/$ops.ops" "$index" "$frames" "$policy" 2>&1 | tr -d '\r')" \
         && [[ "$(echo "$out" | wc -l)" -eq 2 ]]; then
        structure="$(echo "$out" | sed -n 1p)"
        pool="$(echo "$out" | sed -n 2p)"
        accesses="${structure##*,}"  # last field of the structure line
        echo "$ops,$index,$frames,$policy,$(pool_fields "$pool"),$accesses,ok" >> "$RESULTS"
        echo "$ops,$index,$frames,$policy,\"$structure\"" >> "$STRUCTURE"
      else
        record_failure "$ops" "$index" "$frames" "$policy" "$(echo "$out" | head -1)"
      fi
    done
  done
}

run_index idx_point hash
run_index idx_point btree
run_index idx_range btree

echo "$runs runs, $failed failed. Results in $RESULTS and $STRUCTURE"
[[ "$failed" -eq 0 ]]

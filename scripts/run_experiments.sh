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
#   <out_dir>/lookup_phase.csv  extra: hits and misses of the lookup phase alone.
#   <out_dir>/level_misses.csv  extra: idx_point lookup misses per B+tree level
#                               (root first) or per hash step (directory, bucket).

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
LEVEL_MISSES="$(find_bin level_misses)"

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

# ---- Extra (not one of the 48): the lookup phase on its own ----
# Both index files start with 2000 inserts. Running only those inserts gives
# exactly the first part of the full run (same policy state), so
# full - inserts-only = the lookup phase (idx_point: 4000 gets;
# idx_range: 2000 gets + 20 range scans).
PHASE="$OUT/lookup_phase.csv"
echo "workload,index,frames,policy,phase_accesses,phase_hits,phase_misses,phase_hit_ratio" > "$PHASE"
tmpdir="$(mktemp -d)"
trap 'rm -rf "$tmpdir"' EXIT

lookup_phase() {  # ops_name index
  local ops="$1" index="$2" prefix="$tmpdir/$1_inserts.ops" frames policy full pre
  grep -v '^#' "$TRACES/$ops.ops" | head -n 2000 > "$prefix"
  if grep -qv '^I ' "$prefix"; then
    echo "  warning: first 2000 operations of $ops are not all inserts" >&2
  fi
  for frames in "${FRAMES[@]}"; do
    for policy in "${POLICIES[@]}"; do
      full="$("$INDEX_SIM" "$TRACES/$ops.ops" "$index" "$frames" "$policy" | tr -d '\r' | sed -n 2p)"
      pre="$("$INDEX_SIM" "$prefix" "$index" "$frames" "$policy" | tr -d '\r' | sed -n 2p)"
      if [[ -z "$full" || -z "$pre" ]]; then
        echo "  FAILED lookup phase: $ops $index $frames $policy" >&2
        failed=$((failed + 1))
        continue
      fi
      awk -F, -v a="$full" -v b="$pre" -v w="$ops,$index,$frames,$policy" 'BEGIN {
        split(a, f, ","); split(b, p, ",");
        h = f[3] - p[3]; m = f[4] - p[4];
        printf "%s,%d,%d,%d,%.4f\n", w, h + m, h, m, (h + m) ? h / (h + m) : 0 }' >> "$PHASE"
    done
  done
}

lookup_phase idx_point hash
lookup_phase idx_point btree
lookup_phase idx_range btree

# ---- Extra: which pages stay hot during idx_point lookups ----
LEVELS="$OUT/level_misses.csv"
echo "index,frames,policy,gets,step1,step2,step3,step4,step5,step6" > "$LEVELS"
for index in btree hash; do
  for frames in "${FRAMES[@]}"; do
    for policy in "${POLICIES[@]}"; do
      if ! "$LEVEL_MISSES" "$TRACES/idx_point.ops" "$index" "$frames" "$policy" \
           | tr -d '\r' >> "$LEVELS"; then
        echo "  FAILED level misses: $index $frames $policy" >&2
        failed=$((failed + 1))
      fi
    done
  done
done

echo "$runs runs, $failed failed. Results in $OUT/"
[[ "$failed" -eq 0 ]]

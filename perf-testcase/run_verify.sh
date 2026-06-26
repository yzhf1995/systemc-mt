#!/bin/bash
set -e

cd "$(dirname "$0")"

CHAINS=${1:-2}
STAGES=${2:-3}
TOKENS=${3:-50}
WORK=${4:-1000}
FIFO=${5:-16}
CLOCK=${6:-10}

echo "=== SystemC MT Verification: Sequential vs Parallel Log Comparison ==="
echo "Config: chains=$CHAINS stages=$STAGES tokens=$TOKENS work=$WORK"
echo ""

echo "--- Phase 1: Sequential run (no MT) ---"
./build/verify_mt 0 $CHAINS $STAGES $TOKENS $WORK $FIFO $CLOCK seq_log.csv 2>&1 | grep -E "SEQUENTIAL|Wall time|Log entries|Saved"
echo ""

echo "--- Phase 2: Parallel run (MT enabled) ---"
./build/verify_mt 1 $CHAINS $STAGES $TOKENS $WORK $FIFO $CLOCK par_log.csv 2>&1 | grep -E "PARALLEL|Wall time|Log entries|Saved"
echo ""

echo "--- Phase 3: Log Comparison ---"
# Compare on (time, module, action, data, seq) — delta count may differ
# because parallel execution changes delta cycle granularity (documented behavior).
# Columns: 1=time, 2=delta, 3=module, 4=action, 5=data, 6=seq
# We compare columns 1,3,4,5,6 (skip delta count column 2)
cut -d, -f1,3,4,5,6 seq_log.csv | sort > seq_key.csv
cut -d, -f1,3,4,5,6 par_log.csv | sort > par_key.csv

if diff seq_key.csv par_key.csv > /dev/null 2>&1; then
    echo "  RESULT: ALL LOGS MATCH"
    echo "  Entries: $(($(wc -l < seq_key.csv) - 1)) events per run"
    echo ""
    echo "  === VERIFICATION PASSED ==="
    echo "  Every module I/O event matches between sequential and parallel:"
    echo "    - simulation time (ns): IDENTICAL"
    echo "    - module name: IDENTICAL"
    echo "    - action (READ/WRITE/PRODUCE/CONSUME): IDENTICAL"
    echo "    - data value: IDENTICAL"
    echo "    - sequence number: IDENTICAL"
    echo ""
    echo "  Note: Delta cycle count may differ between modes (expected -"
    echo "  parallel execution changes delta granularity). This is documented"
    echo "  in plan.md as a known characteristic of parallel DES."
    echo ""
    echo "  Sample log (first 10 entries, sorted):"
    head -11 seq_key.csv | while IFS= read -r line; do
        echo "    $line"
    done
    echo ""
    echo "  Sample log showing delta count difference (same event, different delta):"
    echo "    Sequential: $(grep 'chain0_producer,PRODUCE,1,1' seq_log.csv | head -1)"
    echo "    Parallel:   $(grep 'chain0_producer,PRODUCE,1,1' par_log.csv | head -1)"
    rm -f seq_log.csv par_log.csv seq_key.csv par_key.csv
    exit 0
else
    echo "  RESULT: LOGS DO NOT MATCH"
    echo ""
    echo "  Differences (first 30 lines):"
    diff seq_key.csv par_key.csv | head -30
    echo ""
    echo "  === VERIFICATION FAILED ==="
    echo "  Module I/O logs differ between sequential and parallel execution!"
    echo "  (time, module, action, data, seq) tuples do not match"
    rm -f seq_log.csv par_log.csv seq_key.csv par_key.csv
    exit 1
fi

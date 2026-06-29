#!/bin/bash
set -e

cd "$(dirname "$0")"

RESULTS_DIR="test-results"
mkdir -p "$RESULTS_DIR/sequential" "$RESULTS_DIR/parallel" "$RESULTS_DIR/verify"

SEQ_DIR="$RESULTS_DIR/sequential"
PAR_DIR="$RESULTS_DIR/parallel"
VER_DIR="$RESULTS_DIR/verify"

echo "============================================"
echo "  SystemC Test Suite with Output Logging"
echo "  Outputs saved to: $RESULTS_DIR/"
echo "============================================"
echo ""

# --- Tests 1-6: Backward compat (sequential only, no colors) ---
echo "--- Running sequential baseline tests (Tests 1-6) ---"
{
echo "============================================"
echo "  Sequential Baseline Tests (no MT)"
echo "  Date: $(date)"
echo "============================================"
echo ""

echo "--- Test 1: Single Pipeline (4 stages) ---"
./build/pipeline_perf 4 1000 10000 16 10
echo ""

echo "--- Test 2: Single Pipeline (8 stages) ---"
./build/pipeline_perf 8 1000 10000 16 10
echo ""

echo "--- Test 3: Multi-Chain (2 chains, 4 stages) ---"
./build/multi_chain_perf 2 4 1000 10000 16 10
echo ""

echo "--- Test 4: Multi-Chain (4 chains, 4 stages) ---"
./build/multi_chain_perf 4 4 1000 10000 16 10
echo ""

echo "--- Test 5: Multi-Chain (4 chains, 8 stages) ---"
./build/multi_chain_perf 4 8 1000 10000 16 10
echo ""

echo "--- Test 6: Heavy Computation (2 chains, 50k iters) ---"
./build/multi_chain_perf 2 4 500 50000 16 10
echo ""
} > "$SEQ_DIR/baseline_tests.txt" 2>&1
echo "  Saved: $SEQ_DIR/baseline_tests.txt"

# --- Parallel tests ---
echo "--- Running parallel tests (Tests 7-9) ---"
{
echo "============================================"
echo "  Parallel Tests (MT enabled)"
echo "  Date: $(date)"
echo "============================================"
echo ""

echo "--- Test 7: Nested Color Propagation (2 pipelines) ---"
./build/nested_perf 0 2 200 10000 10
echo ""

echo "--- Test 8: Nested Color Override (2 pipelines) ---"
./build/nested_perf 1 2 200 10000 10
echo ""

echo "--- Test 9: Nested Color Propagation (4 pipelines) ---"
./build/nested_perf 0 4 200 10000 10
echo ""
} > "$PAR_DIR/nested_tests.txt" 2>&1
echo "  Saved: $PAR_DIR/nested_tests.txt"

# --- Parallel performance tests ---
echo "--- Running parallel performance tests ---"
{
echo "============================================"
echo "  Parallel Performance Tests (MT enabled)"
echo "  Date: $(date)"
echo "============================================"
echo ""

echo "--- Test 10: Parallel (4 chains, 4 stages, 1000 tokens) ---"
./build/parallel_perf 4 4 1000 10000 16 10
echo ""

echo "--- Test 11: Parallel (4 chains, 8 stages, 1000 tokens) ---"
./build/parallel_perf 4 8 1000 10000 16 10
echo ""

echo "--- Test 12: Parallel (2 chains, 4 stages, 500 tokens) ---"
./build/parallel_perf 2 4 500 10000 16 10
echo ""
} > "$PAR_DIR/perf_tests.txt" 2>&1
echo "  Saved: $PAR_DIR/perf_tests.txt"

# --- Verification tests (seq vs par log comparison) ---
echo "--- Running verification tests (seq vs par) ---"

VERIFY_CONFIGS=(
    "2 3 50 1000 16 10"
    "4 4 50 1000 16 10"
    "2 5 30 1000 16 10"
)

for i in "${!VERIFY_CONFIGS[@]}"; do
    cfg="${VERIFY_CONFIGS[$i]}"
    idx=$((i+1))
    echo "  Verify config $idx: $cfg"
    
    # Sequential
    ./build/verify_mt 0 $cfg "$VER_DIR/seq_config${idx}.csv" > "$VER_DIR/seq_config${idx}.txt" 2>&1
    # Parallel
    ./build/verify_mt 1 $cfg "$VER_DIR/par_config${idx}.csv" > "$VER_DIR/par_config${idx}.txt" 2>&1
    
    # Compare
    cut -d, -f1,3,4,5,6 "$VER_DIR/seq_config${idx}.csv" | sort > "$VER_DIR/seq_config${idx}_sorted.csv"
    cut -d, -f1,3,4,5,6 "$VER_DIR/par_config${idx}.csv" | sort > "$VER_DIR/par_config${idx}_sorted.csv"
    
    if diff "$VER_DIR/seq_config${idx}_sorted.csv" "$VER_DIR/par_config${idx}_sorted.csv" > /dev/null 2>&1; then
        echo "    RESULT: PASS (all events match)"
    else
        echo "    RESULT: FAIL (events differ)"
        diff "$VER_DIR/seq_config${idx}_sorted.csv" "$VER_DIR/par_config${idx}_sorted.csv" | head -10 > "$VER_DIR/diff_config${idx}.txt"
    fi
done

# Summary
echo ""
echo "============================================"
echo "  Test Results Summary"
echo "============================================"
echo ""
echo "Sequential baseline:"
grep -c "PASS" "$SEQ_DIR/baseline_tests.txt" 2>/dev/null && echo "  -> All sequential tests passed" || echo "  -> Check output for failures"
echo ""
echo "Parallel tests:"
grep -c "PASS" "$PAR_DIR/nested_tests.txt" 2>/dev/null && echo "  -> Nested tests passed" || echo "  -> Check nested output"
grep -c "PASS" "$PAR_DIR/perf_tests.txt" 2>/dev/null && echo "  -> Performance tests passed" || echo "  -> Check perf output"
echo ""
echo "Verification (seq vs par log comparison):"
for i in 1 2 3; do
    if diff "$VER_DIR/seq_config${i}_sorted.csv" "$VER_DIR/par_config${i}_sorted.csv" > /dev/null 2>&1; then
        echo "  Config $i: MATCH"
    else
        echo "  Config $i: DIFFER"
    fi
done
echo ""
echo "All outputs saved to: $RESULTS_DIR/"
echo "  sequential/  - baseline test outputs"
echo "  parallel/    - parallel test outputs"
echo "  verify/      - seq vs par log comparison files"
echo "============================================"

#!/bin/bash
set -e

cd "$(dirname "$0")"

echo "============================================"
echo "  SystemC Performance Benchmark Suite"
echo "============================================"
echo ""

echo "--- Test 1: Single Pipeline (4 stages) ---"
./build/pipeline_perf 4 1000 10000 16 10
echo ""

echo "--- Test 2: Single Pipeline (8 stages) ---"
./build/pipeline_perf 8 1000 10000 16 10
echo ""

echo "--- Test 3: Multi-Chain (2 chains, 4 stages each) ---"
./build/multi_chain_perf 2 4 1000 10000 16 10
echo ""

echo "--- Test 4: Multi-Chain (4 chains, 4 stages each) ---"
./build/multi_chain_perf 4 4 1000 10000 16 10
echo ""

echo "--- Test 5: Multi-Chain (4 chains, 8 stages each) ---"
./build/multi_chain_perf 4 8 1000 10000 16 10
echo ""

echo "--- Test 6: Heavy Computation (2 chains, 4 stages, 50k iters) ---"
./build/multi_chain_perf 2 4 500 50000 16 10
echo ""

echo "--- Test 7: Nested Module Color Propagation (2 pipelines) ---"
./build/nested_perf 0 2 200 10000 10
echo ""

echo "--- Test 8: Nested Module Color Override (2 pipelines) ---"
./build/nested_perf 1 2 200 10000 10
echo ""

echo "--- Test 9: Nested Module Color Propagation (4 pipelines) ---"
./build/nested_perf 0 4 200 10000 10
echo ""

echo "--- Test 10: Heavy Parallel (4 chains, 4 stages, 5k tokens, 4M iters) ---"
echo "  [Sequential est: ~12min, parallel est: ~3min]"
./build/heavy_parallel_perf 4 4 5000 4000000 16 10
echo ""

echo "--- Test 11: Heavy Parallel (4 chains, 8 stages, 3k tokens, 3M iters) ---"
echo "  [Sequential est: ~11min, parallel est: ~3min]"
./build/heavy_parallel_perf 4 8 3000 3000000 16 10
echo ""

echo "============================================"
echo "  All tests completed."
echo "============================================"

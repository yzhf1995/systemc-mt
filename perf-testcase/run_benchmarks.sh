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

echo "============================================"
echo "  All tests completed."
echo "============================================"

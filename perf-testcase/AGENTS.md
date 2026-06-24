# perf-testcase/ — Performance Benchmark Suite

**Parent:** [../AGENTS.md](../AGENTS.md)

## OVERVIEW

Custom performance benchmarks for SystemC multithreading. No external test framework. Token-counting correctness verification.

## STRUCTURE

```
perf-testcase/
├── heavy_work.hpp                # Deterministic computational load (volatile sink)
├── pipeline_modules.hpp          # Producer/PipelineStage/Consumer modules
├── parallel_pipeline_modules.hpp # ChainProducer/PipelineChain/ChainConsumer
├── main.cpp                      # Single pipeline benchmark (sc_main)
├── multi_chain_main.cpp          # Multi-chain benchmark (sc_main)
├── parallel_main.cpp             # Parallel benchmark (not in CMakeLists — orphan)
├── CMakeLists.txt                # Builds: pipeline_perf, multi_chain_perf
├── run_benchmarks.sh             # Runs 6 predefined test configs
├── systemc-build/                # SystemC CMake build dir (gitignored)
├── systemc-install/              # Local SystemC install (gitignored)
└── build/                        # Test binary output (gitignored)
```

## WHERE TO LOOK

| Task | File | Notes |
|------|------|-------|
| Add new benchmark | `CMakeLists.txt` | Copy `add_executable` + `target_link_libraries` pattern |
| Understand module design | `pipeline_modules.hpp` | Producer/PipelineStage/Consumer with backpressure |
| Multi-chain pattern | `parallel_pipeline_modules.hpp` | ChainProducer/PipelineChain/ChainConsumer |
| Computational load | `heavy_work.hpp` | `heavy_work(iterations)` — volatile sink prevents optimization |
| Test runner | `run_benchmarks.sh` | 6 configs: single pipeline, multi-chain, heavy computation |
| Run single test | `build/pipeline_perf` | Args: stages tokens work_iters fifo_size clock_ns |
| Run multi-chain | `build/multi_chain_perf` | Args: chains stages tokens work_iters fifo_size clock_ns |

## CONVENTIONS

- All modules: `SC_METHOD` + `sensitive << clk.pos()` + `dont_initialize()`
- Non-blocking I/O only: `nb_read()` / `nb_write()` with backpressure (pending data held if write fails)
- Correctness = token count match: producer generates N tokens, consumer must receive N tokens
- Consumer calls `sc_stop()` when all expected tokens received
- Performance metrics: wall time (`std::chrono`), delta count (`sc_delta_count()`), throughput (tokens/sec)
- Each module prints processed count in `end_of_simulation()` callback
- C++17 required; Release build with `-O2`
- `find_package(SystemCLanguage CONFIG REQUIRED)` links against local install

## ANTI-PATTERNS

- **`parallel_main.cpp` is not in CMakeLists.txt** — file exists but is not built. Add it or remove it.
- **Multiple consumers call `sc_stop()`** — causes "sc_stop has already been called" warning in multi-chain tests. Harmless but noisy.
- **`heavy_work()` uses a global `volatile uint64_t g_sink`** — shared across threads, but write is atomic-ish (XOR). Safe for parallel execution but not formally thread-safe.

## NOTES

- Baseline results (single-threaded, 12-core host):
  - 4-stage 1000-token pipeline: ~0.08s, 3013 delta cycles
  - 4-chain 4-stage 1000-token: ~0.31s, 3013 delta cycles
  - 4-chain 8-stage 1000-token: ~0.51s, 3025 delta cycles
- Throughput is ~13k tokens/sec regardless of chain count (sequential execution)
- After MT implementation: assign different colors to different chains, expect ~Nx speedup with N chains on N cores

# PROJECT KNOWLEDGE BASE

**Generated:** 2026-06-24
**Commit:** e61170f
**Branch:** master

## OVERVIEW

SystemC 2.3.2 multithreading modification project. Goal: add parallel sc_module execution via user-assigned "colors" with minimal API impact. C++17 for tests, C++98 base for library.

## STRUCTURE

```
systemc-mt/
├── goals.md              # Project objectives and initial构想
├── plan.md               # Detailed MT implementation plan (5 phases)
├── .gitignore            # Excludes build/install dirs
├── systemc-2.3.2/        # Vanilla SystemC 2.3.2 source (unmodified)
│   └── src/sysc/
│       ├── kernel/       # Simulation kernel — MT modification target
│       ├── communication/ # Channels (sc_fifo, sc_signal) — thread safety target
│       ├── datatypes/    # SystemC datatypes (not modified)
│       ├── utils/        # Utilities (not modified)
│       ├── tracing/      # VCD/WIF tracing
│       └── packages/     # QuickThreads, bundled boost
├── perf-testcase/        # Performance benchmarks — distinct domain
│   ├── *.hpp             # Test module definitions
│   ├── *.cpp             # Benchmark entry points (sc_main)
│   ├── CMakeLists.txt    # Benchmark build config
│   └── run_benchmarks.sh # Test runner script
```

## WHERE TO LOOK

| Task | Location | Notes |
|------|----------|-------|
| Understand MT plan | `plan.md` | 5-phase implementation, file modification list, architecture |
| Modify scheduler | `systemc-2.3.2/src/sysc/kernel/sc_simcontext.cpp` | `crunch()` method is the main loop |
| Add color to processes | `systemc-2.3.2/src/sysc/kernel/sc_process.h` | Add `m_color` to `sc_process_b` |
| Add set_parallel_color API | `systemc-2.3.2/src/sysc/kernel/sc_module.h` | Propagate to child processes |
| Make sc_fifo thread-safe | `systemc-2.3.2/src/sysc/communication/sc_fifo.h` | Add mutex, protect nb_read/nb_write |
| Understand runnable queue | `systemc-2.3.2/src/sysc/kernel/sc_runnable_int.h` | Linked-list push/pop queues |
| Build SystemC | `perf-testcase/systemc-build/` | CMake out-of-tree build |
| Build/run benchmarks | `perf-testcase/` | `./run_benchmarks.sh` |
| Thread-safety warning | `sc_simcontext.h:410` | "Not MT safe" on `sc_curr_simcontext` |

## CONVENTIONS

- SystemC installed locally to `perf-testcase/systemc-install/` (never system dir)
- Build dirs (`systemc-build/`, `build/`) gitignored
- Perf tests use C++17; SystemC library defaults to C++98
- Test correctness via token counting (producer→stages→consumer, compare counts)
- `heavy_work()` simulates computational load with volatile sink to prevent optimization
- All test modules are clock-driven (SC_METHOD, sensitive to clk.pos())
- Modules use non-blocking fifo I/O (nb_read/nb_write) with backpressure handling
- Each `git commit` required after modifications (per goals.md)
- Before every git commit, export the current OpenCode session transcript to `oc-session/` directory, using the session title as the filename (e.g. `oc-session/检查plan并完成systemc多线程改造.md`)
- `AGENTS.md` and `oc-session/` contents are tracked by git and may be committed

## ANTI-PATTERNS (THIS PROJECT)

- **"Not MT safe"** — `sc_curr_simcontext` global is explicitly not thread-safe (`sc_simcontext.h:410`). Must convert to thread-local for MT support.
- **No `SC_USE_PTHREADS` guards exist** — despite `sc_cor_pthread.cpp` being present. Pthread coroutine support is via CMake `ENABLE_PTHREADS` option only.
- **Immediate notifications across colors** — Plan.md Phase 1 prohibits cross-color `event.notify()` (immediate). Only delta/timed notifications allowed.
- **SC_THREAD parallelization** — Not supported in first phase. Only SC_METHOD processes are parallelized.
- **`sc_fifo::read()`/`write()` blocking calls** — Use `wait()` internally, illegal in SC_METHOD. Only `nb_read()`/`nb_write()` valid for clock-driven methods.

## COMMANDS

```bash
# Build SystemC (one-time)
cd perf-testcase/systemc-build
cmake ../../systemc-2.3.2 -DCMAKE_INSTALL_PREFIX=../systemc-install -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=17
make -j$(nproc) && make install

# Build perf tests
cd perf-testcase/build
cmake .. -DCMAKE_PREFIX_PATH=../systemc-install
make -j$(nproc)

# Run all benchmarks
cd perf-testcase && ./run_benchmarks.sh

# Run single test
./build/pipeline_perf 4 1000 10000 16 10
./build/multi_chain_perf 4 4 1000 10000 16 10
```

## NOTES

- SystemC 2.3.2 kernel is strictly single-threaded. No existing parallel support in any version (2.3.2–3.0.2).
- Third-party parallel kernels exist (SCale 34x on 64-core, SCope 4x on 4-core) but none merged upstream.
- `sc_host_mutex` and `sc_host_semaphore` already exist in `communication/` — reusable for MT implementation.
- `async_request_update()` on `sc_prim_channel` is already thread-safe.
- QuickThreads (qt) used for coroutine context switching by default; pthreads optional via `ENABLE_PTHREADS`.
- `sc_fifo` update mechanism: data written during eval phase, events notified in update phase (delta cycle semantics). This helps parallelism — reader sees stale `m_num_readable` within same delta.

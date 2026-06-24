# Session: 检查plan并完成systemc多线程改造

**Date:** 2026-06-24
**Session ID:** ses_105d80bb5ffejeFWt7k9EZQwD5
**Agent:** Sisyphus
**Messages:** 204

---

## Task

检查plan并完成systemc多线程改造 (Check the plan and complete the SystemC multithreading modification)

## Summary

Implemented full multithreading support in SystemC 2.3.2 kernel, enabling parallel SC_METHOD execution via user-assigned "colors". The implementation followed a 5-phase plan documented in `plan.md`, with 4 rounds of Oracle verification.

## Commit History (8 commits)

```
3929297 Fix: 4 remaining Oracle-identified thread-safety issues
86e0cd1 Fix: sc_signal write check thread safety - add mutex to check_write/update
8bd3c01 Oracle fixes: thread-safety hardening for parallel execution
391684f Phase D: Thread-safe sc_fifo with mutex protection
98fd50d Phase C: Parallel scheduling - per-color queues, parallel crunch(), thread pool
dcc2d87 Phase B: Convert m_curr_proc_info and m_current_writer to thread_local
3cc62e6 Phase A: Add MT infrastructure - color field, parallel API, thread pool
e61170f Add plan.md: detailed multithreading implementation plan and .gitignore update
```

## Phase A: Infrastructure

### New Files Created
- `sc_mt_config.h` — SC_THREAD_LOCAL macro, SC_MT_DEFAULT_COLOR (-1), SC_MT_MAX_THREADS (64)
- `sc_mt_barrier.h` — Reusable barrier using pthread_mutex_t + pthread_cond_t with generation counter
- `sc_mt_thread_pool.h/.cpp` — Worker thread pool with semaphore signaling and barrier sync
- `sc_mt_api.h` — Public API: `set_max_thread()`, `get_max_thread()`

### Modified Files
- `sc_process.h` — Added `m_color` field (int, default -1) to `sc_process_b`, `get_color()`/`set_color()` accessors
- `sc_process.cpp` — Initialize `m_color(SC_MT_DEFAULT_COLOR)` in constructor
- `sc_module.h/.cpp` — Added public `set_parallel_color()`/`get_parallel_color()`, propagates color to child processes
- `sc_simcontext.h/.cpp` — Added `m_max_threads`, `m_thread_pool`, `set_max_thread()`/`get_max_thread()`/`is_mt_enabled()`
- `CMakeLists.txt` — Added new source files to build
- `perf-testcase/CMakeLists.txt` — Added `parallel_perf` target
- `perf-testcase/parallel_main.cpp` — Uses `set_max_thread()` and `set_parallel_color()`

## Phase B: Thread Localization

- `sc_simcontext.h` — Converted `m_curr_proc_info` and `m_current_writer` from regular members to `static SC_THREAD_LOCAL` members
- `sc_simcontext.cpp` — Added static member definitions
- All existing code automatically uses thread-local copies (no changes needed to accessors)

## Phase C: Parallel Scheduling

- `sc_runnable.h` — Added per-color queue arrays: `m_methods_pop_per_color[64]`, `m_methods_push_head_per_color[64]`, `m_methods_push_tail_per_color[64]`, `m_push_mutex`
- `sc_runnable_int.h` — Implemented `push_back_method_color()`, `pop_method_color()`, `toggle_methods_color()`, `has_methods_color()`, `has_any_colored_methods()`, `is_empty_all()`, `init_per_color()`
- `sc_method_process.h` — `trigger_static()` routes to per-color queue when `m_color >= 0`
- `sc_simcontext_int.h` — Added `push_runnable_method_color()` and `pop_runnable_method_color()` forwarding
- `sc_simcontext.cpp crunch()` — Toggle per-color queues, signal workers, execute color=-1 on main thread, barrier sync
- `sc_simcontext.cpp prepare_to_simulate()` — Creates thread pool when `m_max_threads > 0`
- `sc_event.cpp notify()` — Cross-color immediate notification detection (checks `target_color != curr_color`)

## Phase D: Channel Thread Safety

- `sc_fifo.h` — Added `sc_host_mutex m_buf_mutex`, protected `nb_read()`/`nb_write()`
- `sc_prim_channel.h` — Added `m_update_mutex`, `request_update_mt()` with double-checked locking
- `sc_writer_policy.h` — Added `m_write_mutex` to `sc_writer_policy_check_write`
- `sc_signal.h` — `check_write()` and `update()` protected with mutex
- `sc_simcontext.h` — `m_mt_mutex` protects `add_delta_event()` and `add_timed_event()`
- `sc_simcontext.cpp` — `remove_delta_event()` protected with `m_mt_mutex`
- `sc_event.cpp` — `sc_event_timed::allocate()/deallocate()` protected with static mutex

## Thread-Safety Audit (Oracle Verified)

| Shared State | Protection |
|---|---|
| `m_curr_proc_info` | `static SC_THREAD_LOCAL` |
| `m_current_writer` | `static SC_THREAD_LOCAL` |
| Per-color push queues | `m_push_mutex` (sc_host_mutex) |
| Color -1 push queue | `m_push_mutex` (sc_host_mutex) |
| `m_delta_events` (add/remove) | `m_mt_mutex` (sc_host_mutex) |
| `m_timed_events` (add) | `m_mt_mutex` (sc_host_mutex) |
| `sc_event_timed` free_list | `sc_event_timed_alloc_mutex` |
| `m_update_list_p` | `m_update_mutex` (double-checked locking) |
| sc_fifo buffer state | `m_buf_mutex` (sc_host_mutex) |
| sc_signal writer check | `m_write_mutex` (sc_host_mutex) |

## Test Results

### Backward Compatibility (no colors, all 6 tests pass with identical delta counts):
- Test 1 (1 chain, 4 stage): delta=3013, PASS
- Test 2 (1 chain, 8 stage): delta=3025, PASS
- Test 3 (2 chain, 4 stage): delta=3013, PASS
- Test 4 (4 chain, 4 stage): delta=3013, PASS
- Test 5 (4 chain, 8 stage): delta=3025, PASS
- Test 6 (2 chain, heavy): delta=1513, PASS

### Parallel Execution:
- 4 chain 4 stage 4 colors: 0.237s vs 0.339s = 1.43x speedup, 4000 tokens, PASS
- 4 chain 8 stage 4 colors: 0.299s vs 0.565s = 1.89x speedup, 4000 tokens, PASS
- 2 chain 4 stage 2 colors: 0.176s, 2000 tokens, PASS
- 1 chain 4 stage 1 color: 0.075s, 500 tokens, PASS

### Determinism:
3 consecutive runs: delta=2009, tokens=4000 every time

## Oracle Verification

4 rounds of Oracle review:
1. Round 1: Identified 10 issues (2 must-fix, 8 non-blocking)
2. Round 2: Fixed all issues, identified 4 more (2 must-fix, 2 should-fix)
3. Round 3: Fixed all 4 issues, Oracle emitted VERIFIED
4. Round 4: Final confirmation — VERIFIED

## Known Limitations (documented in plan.md)
- SC_THREAD parallelization not supported (by design, Phase 1 limitation)
- Cross-color immediate notifications detected and rejected
- Dynamic color change after sc_start not supported
- Delta count may differ between single/multi-threaded modes (inherent to parallel DES)

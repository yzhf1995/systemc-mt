# kernel/ — SystemC Simulation Kernel

**Parent:** [../../AGENTS.md](../../AGENTS.md)

## OVERVIEW

Core SystemC simulation kernel. 69 files. Primary target for multithreading modifications per `plan.md`.

## STRUCTURE

```
kernel/
├── sc_simcontext.h/.cpp        # Simulation context — holds all kernel state
├── sc_simcontext_int.h         # Inline accessors (set_curr_proc, pop_runnable_method)
├── sc_runnable.h               # Runnable queue class declaration
├── sc_runnable_int.h           # Runnable queue inline impl (push/pop/toggle)
├── sc_method_process.h/.cpp    # SC_METHOD process (non-blocking, runs to completion)
├── sc_thread_process.h/.cpp    # SC_THREAD process (uses coroutines, can wait())
├── sc_cthread_process.h/.cpp   # SC_CTHREAD process
├── sc_event.h/.cpp             # Event class (immediate/delta/timed notification)
├── sc_process.h                # sc_process_b base class
├── sc_module.h/.cpp            # sc_module base (user extends this)
├── sc_module_registry.h/.cpp   # Module registration
├── sc_cor*.h/.cpp              # Coroutine implementations (qt, pthread, fiber)
├── sc_clock.h/.cpp             # (in communication/ but closely related)
├── sc_time.h/.cpp              # Simulation time
├── sc_wait.h/.cpp              # wait() implementation for threads
└── sc_spawn.h/.cpp             # Dynamic process spawning
```

## WHERE TO LOOK

| Task | File | Key symbol |
|------|------|------------|
| Understand scheduling loop | `sc_simcontext.cpp` | `crunch()` at ~line 461 |
| Modify for parallel execution | `sc_simcontext.cpp` | `crunch()` — partition by color, barrier sync |
| Add color field to processes | `sc_process.h` | `sc_process_b` class |
| Add set_parallel_color API | `sc_module.h` | `sc_module` class |
| Understand runnable queue | `sc_runnable_int.h` | `toggle_methods()`, `pop_method()`, `push_back_method()` |
| Thread-local kernel state | `sc_simcontext_int.h` | `set_curr_proc()`, `m_curr_proc_info` |
| Event notification mechanism | `sc_event.cpp` | `notify()`, `trigger()`, `trigger_static()` |
| Method execution | `sc_method_process.h` | `run_process()` → calls `semantics()` |
| Coroutine context switch | `sc_cor_pthread.cpp` | `yield()` — cooperative, not parallel |
| "Not MT safe" warning | `sc_simcontext.h:410` | `sc_curr_simcontext` global pointer |

## CONVENTIONS

- `crunch(bool once)` is the main delta-cycle loop: EVALUATE → UPDATE → NOTIFY
- Methods execute first (all runnable methods in inner loop), then one thread via coroutine yield
- `toggle_methods()` moves push queue → pop queue; `pop_method()` returns next method
- `set_curr_proc()` sets global `m_curr_proc_info` AND `m_current_writer` — both must become thread-local
- Immediate `notify()` pushes to runnable queue within same eval phase
- Delta `notify(SC_ZERO_TIME)` adds to `m_delta_events` vector (processed in notify phase)
- `sc_method_process::run_process()` is a direct function call (no coroutine) — safe to parallelize
- `sc_thread_process` uses `m_cor_p` coroutine — cannot parallelize without deep coroutine refactor

## ANTI-PATTERNS

- **`sc_curr_simcontext` is "Not MT safe"** — explicit comment at line 410. Global pointer, no protection.
- **`m_curr_proc_info` / `m_current_writer` are single values** — set on every `pop_runnable_method()`. Data race if multiple threads pop simultaneously.
- **`m_delta_events` vector** — modified during eval phase via `add_delta_event()`. Needs per-thread lists + merge after barrier.
- **`m_runnable` push queue** — `push_back_method()` modifies linked list tail. Not thread-safe for concurrent pushes.
- **`request_update()` on prim_channel** — lock-free linked list push, NOT thread-safe. Use `async_request_update()` or per-thread update lists.

## NOTES

- Plan.md Phase A: add `m_color` to `sc_process_b`, `set_parallel_color()` to `sc_module`
- Plan.md Phase B: make `m_curr_proc_info` / `m_current_writer` thread_local
- Plan.md Phase C: partition runnable queue by color, parallel execute, barrier sync in `crunch()`
- Existing `sc_cor_pthread` maps each SC_THREAD to a pthread but only one runs at a time (cooperative via condition variables)
- `sc_invoke_method` struct is a friend of `sc_simcontext` — used for method invocation

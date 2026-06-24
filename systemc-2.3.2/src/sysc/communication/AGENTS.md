# communication/ — SystemC Communication Primitives

**Parent:** [../../AGENTS.md](../../AGENTS.md)

## OVERVIEW

Channels, ports, and interfaces. 41 files. Thread safety modifications needed for cross-color communication per `plan.md`.

## STRUCTURE

```
communication/
├── sc_fifo.h                   # Template fifo channel — NOT thread-safe
├── sc_fifo_ifs.h               # Fifo interfaces (blocking/non-blocking)
├── sc_fifo_ports.h             # Fifo ports
├── sc_prim_channel.h/.cpp      # Base primitive channel — request_update mechanism
├── sc_signal.h/.cpp            # Template signal channel
├── sc_signal_ports.h/.cpp      # Signal ports (sc_in, sc_out, sc_inout)
├── sc_signal_resolved.h        # Resolved signal for multiple drivers
├── sc_port.h/.cpp              # Port base class
├── sc_export.h/.cpp            # Export base class
├── sc_interface.h/.cpp         # Interface base class
├── sc_mutex.h/.cpp             # SystemC-level mutex (for processes, not OS threads)
├── sc_semaphore.h/.cpp         # SystemC-level semaphore
├── sc_host_mutex.h             # OS mutex wrapper (pthread/Windows) — thread-safe
├── sc_host_semaphore.h         # OS semaphore wrapper — thread-safe
├── sc_clock.h/.cpp             # Clock channel
├── sc_buffer.h                 # Signal with immediate notification
├── sc_event_finder.h/.cpp      # Event finder for ports
└── sc_event_queue.h/.cpp       # Event queue
```

## WHERE TO LOOK

| Task | File | Key symbol |
|------|------|------------|
| Make fifo thread-safe | `sc_fifo.h` | `nb_read()`, `nb_write()`, `buf_read()`, `buf_write()` |
| Fix request_update for MT | `sc_prim_channel.h` | `request_update()` → per-thread update lists |
| async_request_update (already safe) | `sc_prim_channel.h` | `async_request_update()` — uses mutex |
| Signal write check | `sc_signal.h` | `m_writer` — uses `m_current_writer` from kernel |
| OS-level mutex (reusable) | `sc_host_mutex.h` | Wraps `pthread_mutex_t` / `CRITICAL_SECTION` |
| Fifo update mechanism | `sc_fifo.h` | `update()` — fires delta events in update phase |

## CONVENTIONS

- `sc_fifo::nb_read()` / `nb_write()` modify buffer state then call `request_update()`
- `request_update()` adds channel to global linked-list update queue (NOT thread-safe)
- `async_request_update()` is thread-safe — uses separate async_update_list with mutex
- `sc_fifo::update()` fires `m_data_written_event.notify(SC_ZERO_TIME)` — delta notification, safe for MT
- `m_num_readable` only updated in `update()` phase → stale within same delta cycle → reader can't see new data mid-eval
- `sc_host_mutex` and `sc_host_semaphore` wrap OS primitives — directly usable for MT implementation
- `sc_mutex` / `sc_semaphore` are SystemC-level (use events/wait, for process sync, NOT OS thread sync)

## ANTI-PATTERNS

- **`sc_fifo` buffer state is unprotected** — `m_buf`, `m_ri`, `m_wi`, `m_free`, `m_num_read`, `m_num_written` all data races if accessed from multiple threads.
- **`request_update()` is NOT thread-safe** — lock-free linked list push on `m_update_list_p`. Two threads calling simultaneously = data race.
- **`sc_fifo::read()` / `write()` call `wait()`** — blocking, only legal in SC_THREAD. Illegal in SC_METHOD.
- **`sc_signal::write()` checks `m_current_writer`** — global kernel state, must become thread-local.

## NOTES

- Plan.md Phase D: add `std::mutex` to `sc_fifo`, protect `nb_read()`/`nb_write()`, per-thread update lists
- Delta-cycle semantics help: writer modifies buffer during eval, reader sees stale `m_num_readable` → no logical race, but physical buffer access still needs mutex
- `sc_host_mutex` already available — can be used directly instead of `std::mutex` for consistency
- `async_request_update()` path: `m_registry->async_request_update()` → goes through `async_update_list` with its own synchronization

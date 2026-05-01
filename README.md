# 🧵 pthread Multithreading Demo

A POSIX-threads (pthread) demonstration in C that performs **parallel summation** and **parallel sorting** on a 1,000,000-element integer array, driven by an interactive CLI menu.

---

## 📋 Table of Contents

- [Overview](#overview)
- [Features](#features)
- [Project Structure](#project-structure)
- [Prerequisites](#prerequisites)
- [Building the Project](#building-the-project)
- [Usage](#usage)
- [Architecture & Design](#architecture--design)
  - [Data Sharing Model](#data-sharing-model)
  - [Task 1 — Parallel Sum](#task-1--parallel-sum)
  - [Task 2 — Parallel Sort](#task-2--parallel-sort)
  - [Thread Lifecycle](#thread-lifecycle)
- [Concurrency Concepts Demonstrated](#concurrency-concepts-demonstrated)
- [Performance Notes](#performance-notes)
- [Known Limitations](#known-limitations)
- [Contributing](#contributing)
- [License](#license)

---

## Overview

This project was built as a hands-on reference for POSIX thread programming in C. It intentionally covers the most common multithreading patterns you'll encounter in systems programming:

- Splitting work across **N worker threads** with equal-sized data partitions
- Protecting a shared variable with a **mutex** (without over-locking the hot loop)
- Achieving **zero-contention parallelism** through partitioned memory ownership
- Timing operations with a monotonic clock for reliable benchmarking
- Cleanly managing thread lifetime with `pthread_create` / `pthread_join`

The CLI menu lets you experiment interactively — regenerate fresh data, run the sum with different thread counts, sort, and inspect the array at any time.

---

## Features

| # | Feature | Details |
|---|---------|---------|
| 1 | **Global array** | 1,000,000 random integers, re-seeded with `srand(time(NULL))` |
| 2 | **Parallel Sum** | Configurable 1–64 threads; mutex-protected global accumulator |
| 3 | **Parallel Sort** | 2 threads sort independent halves; main thread merges |
| 4 | **Timing** | `CLOCK_MONOTONIC` wall-clock timer for each operation |
| 5 | **Thread ID display** | Each worker prints its `pthread_self()` TID |
| 6 | **Array inspection** | Peek at first/last 10 elements to verify correctness |
| 7 | **Correctness check** | Post-sort validation confirms the array is fully sorted |

---

## Project Structure

```
.
├── multithread_demo.c   # All source code (single-file, modular layout)
└── README.md            # This file
```

The source file is intentionally kept as a single translation unit to make it easy to read top-to-bottom. Internally it is divided into clearly labelled sections:

```
multithread_demo.c
├── Constants & global data
├── Argument structs (SumArgs, SortArgs)
├── Utility functions  (now_sec, fill_array, is_sorted)
├── Task 1 — sum_worker, run_parallel_sum
├── Task 2 — quicksort, merge_halves, sort_worker, run_parallel_sort
└── CLI menu + main
```

---

## Prerequisites

| Requirement | Version | Notes |
|-------------|---------|-------|
| C compiler  | GCC ≥ 7 **or** Clang ≥ 6 | Must support C11 or later |
| POSIX threads | glibc ≥ 2.17 | Ships with all major Linux distros |
| GNU Make *(optional)* | any | For the one-liner build target |

> **macOS:** pthreads are provided by the system SDK. Replace `-pthread` with `-lpthread` if your toolchain requires it. Everything else is identical.
>
> **Windows:** Use WSL2, Cygwin, or MinGW-w64 (which bundles winpthreads).

---

## Building the Project

### Quick build (GCC)

```bash
gcc -O2 -Wall -Wextra -pthread -o multithread_demo multithread_demo.c
```

### Optional: with debug symbols (for use with gdb / valgrind)

```bash
gcc -g -O0 -Wall -Wextra -pthread -o multithread_demo_dbg multithread_demo.c
```

### Compiler flags explained

| Flag | Purpose |
|------|---------|
| `-O2` | Level-2 optimisations — good balance of speed vs. compile time |
| `-Wall -Wextra` | Enable all common and extra warnings |
| `-pthread` | Links the pthread library **and** defines `_REENTRANT` macros |
| `-g` | Embed debug symbols (debug build only) |
| `-O0` | Disable optimisations so debugger output matches source (debug build only) |

---

## Usage

### Starting the program

```bash
./multithread_demo
```

You will be greeted with:

```
Initialising – filling array with 1000000 random integers...
Done.

╔══════════════════════════════════════════════╗
║        pthread Multithreading Demo           ║
╠══════════════════════════════════════════════╣
║  1. Re-generate array (1,000,000 integers)   ║
║  2. Task 1 – Parallel Sum  (N threads)       ║
║  3. Task 2 – Parallel Sort (2 threads)       ║
║  4. Peek at first / last 10 elements         ║
║  0. Exit                                     ║
╚══════════════════════════════════════════════╝
Choice:
```

### Menu options

#### `1` — Re-generate array
Fills all 1,000,000 elements with fresh random integers in the range `[0, 100000)`. Useful for re-running the sort after a previous run has already sorted the array.

#### `2` — Parallel Sum
Prompts you for a thread count (1–64), divides the array into equal slices, and sums them in parallel. Example output:

```
Enter number of threads for parallel sum (1-64): 4

Spawning 4 thread(s)...
  [SUM  ] Thread #0 (tid=139965405822976) working on indices [0, 250000)
  [SUM  ] Thread #1 (tid=139965397430272) working on indices [250000, 500000)
  [SUM  ] Thread #2 (tid=139965389037568) working on indices [500000, 750000)
  [SUM  ] Thread #3 (tid=139965380644864) working on indices [750000, 1000000)

  ✓ Parallel sum with 4 thread(s)
  Total sum   : 49994467312
  Time taken  : 0.0021 seconds
```

#### `3` — Parallel Sort
Spawns exactly 2 threads to sort the two halves of the array simultaneously (Quicksort), then the main thread merges the results. Example output:

```
Spawning 2 sort threads (one per half)...
  [SORT ] Thread #0 (tid=139965380644864) sorting 500000 elements
  [SORT ] Thread #1 (tid=139965389037568) sorting 500000 elements
  [SORT ] Thread #0 done.
  [SORT ] Thread #1 done.
  Both halves sorted – merging...

  ✓ Parallel sort complete
  Array sorted  : YES
  Time taken    : 0.0996 seconds
```

#### `4` — Peek at array
Prints the first and last 10 elements. After sorting, you should see the smallest values at the start and the largest at the end:

```
First 10 elements: 0 0 0 0 0 0 0 0 0 1
Last  10 elements: 99998 99998 99999 99999 99999 99999 99999 99999 99999 99999
```

#### `0` — Exit
Destroys the mutex and exits cleanly.

---

## Architecture & Design

### Data Sharing Model

All threads share the same virtual address space, so any global variable is directly visible to every thread. The programme uses **three distinct sharing strategies**, each matched to its access pattern:

```
┌─────────────────────────────────────────────────────────────────┐
│                        g_data[1,000,000]                        │
│                                                                 │
│   Task 1 (Sum)                    Task 2 (Sort)                 │
│   ┌──────────┬──────────┬──┐      ┌──────────────┬──────────────┐│
│   │ Thread 0 │ Thread 1 │…n│      │   Thread 0   │   Thread 1   ││
│   │ [READ]   │ [READ]   │  │      │  [READ+WRITE]│  [READ+WRITE]││
│   └──────────┴──────────┴──┘      └──────────────┴──────────────┘│
│          │ one lock                     no lock needed            │
│          ▼                                                        │
│   g_total_sum  ←  mutex-protected write                          │
└─────────────────────────────────────────────────────────────────┘
```

| Strategy | Applied to | Rationale |
|----------|-----------|-----------|
| **Read-only access** | `g_data[]` during summation | Concurrent reads from multiple threads are always safe — no lock needed |
| **Mutex-protected write** | `g_total_sum` accumulation | Only one thread at a time may update the shared total |
| **Partitioned ownership** | `g_data[]` during sort | Each thread owns a non-overlapping memory region exclusively, so no synchronisation is needed at all |

### Task 1 — Parallel Sum

The critical design choice is the **two-phase accumulation pattern**:

```
Thread N
  │
  ├─ Phase 1: private local accumulation (NO LOCK)
  │   for i in [start, end):
  │       local += g_data[i]        ← hot loop, no contention
  │
  └─ Phase 2: commit to global total (ONE LOCK ACQUISITION)
      mutex_lock()
      g_total_sum += local           ← O(1) critical section
      mutex_unlock()
```

By keeping the lock **outside** the loop rather than inside it, the critical section stays O(1) regardless of how many elements each thread processes. Each thread acquires the mutex exactly **once**, keeping contention near zero even at high thread counts.

### Task 2 — Parallel Sort

The array is split into two halves. Each thread runs an independent, in-place **median-of-three Quicksort** with no interaction:

```
g_data:  [  half 0 (500k)  |  half 1 (500k)  ]
              ▲                   ▲
          Thread 0            Thread 1
          quicksort()         quicksort()
              │                   │
              └──────┬────────────┘
                   join()
                     │
               merge_halves()   ← main thread, O(n)
                     │
         [ fully sorted array ]
```

The **median-of-three pivot** selection avoids Quicksort's classic O(n²) worst case on already-sorted or reverse-sorted input — important because option 3 can be run multiple times on the same data.

After both threads are joined, `merge_halves()` allocates a single temporary buffer, performs a standard two-pointer merge, and copies the result back in-place.

### Thread Lifecycle

```
main thread
  │
  ├── pthread_create(&tid[0], NULL, worker, &args[0])
  ├── pthread_create(&tid[1], NULL, worker, &args[1])
  ├── ...
  ├── pthread_join(tid[0], NULL)   ← blocks until thread 0 exits
  ├── pthread_join(tid[1], NULL)   ← blocks until thread 1 exits
  └── ...
```

Thread arguments are passed as pointers to structs (`SumArgs` / `SortArgs`) stack-allocated in the calling function. This is safe because `pthread_join` ensures the main thread does not return (and free those stack frames) before all workers have exited.

---

## Concurrency Concepts Demonstrated

| Concept | Where in code | Description |
|---------|--------------|-------------|
| `pthread_create` | `run_parallel_sum`, `run_parallel_sort` | Spawn POSIX threads with a typed argument struct |
| `pthread_join` | Same | Block until a thread finishes; also harvests the return value |
| `pthread_mutex_lock/unlock` | `sum_worker` | Mutual exclusion on `g_total_sum` |
| `PTHREAD_MUTEX_INITIALIZER` | Global | Static initialisation of a mutex (no `pthread_mutex_init` call needed) |
| `pthread_self` | `sum_worker`, `sort_worker` | Retrieve the calling thread's own ID |
| `pthread_mutex_destroy` | `main` (on exit) | Release mutex resources |
| Partitioned ownership | `sort_worker` | Lock-free parallelism through disjoint memory regions |
| Two-phase accumulation | `sum_worker` | Minimising mutex contention in a reduction pattern |

---

## Performance Notes

- **Parallel Sum** is typically **memory-bandwidth bound**, not CPU-bound. Adding more threads beyond the number of physical cores (or NUMA nodes) rarely improves throughput and may degrade it due to cache-line contention on `g_total_sum` (mitigated here by the two-phase pattern).

- **Parallel Sort** shows a clear speedup on the sort phase because Quicksort is CPU-intensive. The serial merge step is O(n) and typically takes < 5 ms on modern hardware, so it does not meaningfully reduce the parallel speedup.

- To benchmark fairly, always **re-generate the array** (`option 1`) before re-running the sort, because sorting an already-sorted array still completes quickly regardless of parallelism.

- Use `time ./multithread_demo` with scripted input for repeatable measurements:
  ```bash
  printf "2\n8\n0\n" | time ./multithread_demo   # 8-thread sum, then exit
  ```

---

## Known Limitations

- The sort is limited to **exactly 2 threads**. Extending to an arbitrary N would require a parallel merge sort (e.g. a recursive divide-and-conquer approach with a thread pool), which is beyond the scope of this demo.
- The array size (`ARRAY_SIZE`) and thread cap (`MAX_THREADS`) are **compile-time constants**. Making them runtime parameters would be a straightforward extension.
- There is no thread pool — threads are created and destroyed on every menu selection. For high-frequency workloads, a persistent pool with condition variables would be more efficient.
- The random number generator uses `rand()`, which is not thread-safe on all platforms. Since only the main thread calls `fill_array()`, this is not an issue here, but be aware of it in extensions.

---

## Contributing

Contributions, bug reports, and feature suggestions are welcome.

1. Fork the repository
2. Create a feature branch: `git checkout -b feature/my-improvement`
3. Commit your changes: `git commit -m "Add: brief description"`
4. Push the branch: `git push origin feature/my-improvement`
5. Open a Pull Request with a clear description of what was changed and why

Please follow the existing code style — comments in English, functions documented with a brief header block, and no lines longer than 100 characters.

---

## License

This project is released under the **MIT License**.

```
MIT License

Copyright (c) 2026

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

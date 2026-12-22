# Real-Time Statistical Arbitrage Simulator (StatArbSim)

A deterministic, multi-threaded C++ statistical arbitrage simulator designed for Linux (`SCHED_FIFO`) on a Raspberry Pi 4. The system ingests a high-frequency market data stream for correlated assets, computes rolling Z-scores in real time, and executes simulated pair-trading orders under strict millisecond hard deadlines without priority inversion or heap-allocation jitter.

## System Architecture

The application runs four concurrent POSIX threads (`pthread`) scheduled under Linux's real-time `SCHED_FIFO` policy, separated into hard real-time critical paths and soft real-time background tasks:

| Task | Thread Role | Scheduling / Period | Priority | Deadline | Description |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Task 3** | Trade Execution | Sporadic (Event-driven) | 80 (Highest) | 5 ms (Hard) | Places simulated arbitrage orders immediately when Z-score thresholds (±2.5) are crossed. |
| **Task 2** | Math Engine | Periodic (10 ms) | 60 (High) | 10 ms (Hard) | Reads shared market telemetry, computes rolling moving averages and spread Z-scores, and signals Task 3. |
| **Task 1** | Market Data Generator | Periodic (50 ms) | 40 (Medium) | Soft | Generates correlated asset price ticks using a bounded, mean-reverting price model and writes to shared buffers. |
| **Task 4** | UI Dashboard | Periodic (200 ms) | 20 (Lowest) | Soft | Renders live asset prices, spread Z-scores, open positions, profit metrics, and deadline telemetry to the terminal. |

## Key Engineering & Concurrency Highlights

* **Bounded Blocking via Priority Inheritance (`PTHREAD_PRIO_INHERIT`):** Shared telemetry buffers are protected by POSIX mutexes initialized with `PTHREAD_PRIO_INHERIT`. If the low-priority UI Dashboard (P20) holds a lock when the high-priority Math Engine (P60) requests access, the UI thread temporarily inherits P60 to prevent preemption by the medium-priority Market Data thread (P40) and eliminate unbounded priority inversion.
* **Zero-Heap-Allocation Latency:** Replaces dynamic containers (`std::vector`) on critical execution paths with fixed-size, stack-allocated `std::array` ring buffers to prevent non-deterministic allocator locks or page faults.
* **Deterministic Thread Startup Synchronization:** Uses explicit `pthread` attributes and atomic startup barriers so all worker threads are bound to their exact `SCHED_FIFO` priorities before market simulation begins.
* **Bounded Mean-Reverting Price Model:** Simulates correlated equity pairs using an oscillating, mean-reverting spread model to prevent unbounded random-walk drift during extended test runs.

## Tech Stack

* **Language:** C++ (C++17 / C++20)
* **Concurrency & OS:** POSIX Threads (`pthread`), Linux `SCHED_FIFO` Real-Time Scheduler, `<atomic>`, `<chrono>`
* **Target Hardware:** Raspberry Pi 4 Model B (ARM64 / Linux)

## Build & Run

### Prerequisites

* Linux OS with POSIX threads support (tested on Raspberry Pi OS / Ubuntu)
* `g++` or `clang++` compiler (C++17 or newer)
* `root` / `sudo` privileges (required by the Linux kernel to assign `SCHED_FIFO` real-time thread priorities)

### Compile

```bash
g++ -std=c++17 -O2 -Wall -Wextra main.cpp -o StatArbSim -pthread
```

*(Note: If using CMake from CLion, build via `mkdir -p build && cd build && cmake .. && make`.)*

### Execute

Run with `sudo` to enable `SCHED_FIFO` real-time scheduling:

```bash
sudo ./StatArbSim
```

*(Running without `sudo` will fall back to standard Linux `SCHED_OTHER` time-sharing and print a scheduling permission warning.)*

## Future Improvements

* **CPU Core Pinning (`pthread_setaffinity_np`):** Isolate the Math Engine and Trade Execution threads onto dedicated Raspberry Pi 4 cores to eliminate cross-core cache invalidation.
* **Tick Sequence Counters:** Add atomic sequence counters to shared price frames so the 10 ms Math Engine skips duplicate evaluations on unchanged 50 ms market ticks.
* **Live Market Feed Integration:** Replace the synthetic generator with a lock-free WebSocket/UDP market data adapter.

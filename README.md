# Multi-Process Espionage Simulation Engine

A concurrent, multi-process real-time simulation modeling an espionage and counter-espionage network within a virtual city. Built in C using **POSIX shared memory**, **synchronization primitives**, and a decoupled **3-tier architecture**.

## Architecture Overview

The system is designed around three distinct layers to enforce separation of concerns and ensure thread-safe state observation:

1. **Simulation Backend**: Five independent processes (*Simulation Manager, Citizens, Spy Network, Counter-Espionage, and Timer*) executing concurrent logic and mutating the global state.
2. **Facade & Adapter API (`spy_monitor_api_t`)**: A read-only abstraction layer that translates raw, low-level shared memory structures into human-readable formats (e.g., converting simulation ticks into days, hours, and minutes) while completely isolating the UI from internal memory layouts.
3. **Monitor UI**: A real-time visualization interface querying system state strictly through the API layer.

## Shared Memory & Data Structures

All processes interact through a single centralized POSIX shared memory segment (`shm_model_t`). To guarantee predictable latency and avoid runtime fragmentation, the memory layout enforces **zero dynamic allocation**:

* **City Grid**: Fixed $7 \times 7$ matrix enabling **$O(1)$ constant-time** spatial lookups.
* **Entities**: Statically allocated fixed-size arrays for deterministic iteration and fast index/ID access.
* **Event Log**: Bounded **circular ring buffer** preventing memory overflow by overwriting oldest entries.
* **IPC Mailbox**: Dedicated shared memory structure for inter-process messaging.
* **Integrity & Lifecycle**: Protected by a `magic_number` validation check upon process attachment and an atomic `shutdown_requested` flag for coordinated, graceful termination.

## Synchronization Strategy

To prevent race conditions across concurrent read/write operations while eliminating deadlock risks, the synchronization layer evolved from complex multi-semaphore logic to a strict, deterministic locking model:

* **Global POSIX Mutex**: Serializes critical sections across tightly coupled shared structures, guaranteeing data consistency and preventing deadlocks by construction.
* **Atomic Variables**: Lock-free state management for lightweight global flags (such as simulation termination signals).

## Build & Run

### Prerequisites
* GCC / Clang with C11 support
* POSIX-compliant OS (Linux / WSL)
* `make`

### Compilation
From the root directory, run:

```bash
make        # Compiles all binaries into the bin/ directory
make clean  # Removes object files and compiled binaries
```

### Execution
Launch the simulation orchestrator from the `bin/` directory:

```bash
./bin/simulation
```

## Authors

Developed as a 4-engineer systems programming project at **ENSICAEN** (2025–2026):
* **Nisrine Khnifass**
* **Florestan Trillot**
* **Jean Boudinski**
* **Houda Rharouch**

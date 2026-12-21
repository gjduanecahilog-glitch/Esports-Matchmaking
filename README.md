# ITE 14: Esports Matchmaking & Live Lobby Engine

A modular C application that simulates core backend operations of a competitive esports matchmaking server—player catalog management, adaptive MMR searching, leaderboard sorting, live-queue hashing, and fair 2-team balancing—instrumented to verify theoretical Big-O, Θ, and Ω complexity against empirical benchmarks.

## Team Roles & Module Ownership

| Member | Primary Role | Owned Files | Core Responsibilities |
| :--- | :--- | :--- | :--- |
| **All Members (Shared)** | Architecture & API Contract | `engine.h`, `catalog_internal.h` | Jointly designed the public API boundary, opaque handles (`LobbyCatalog`, `LiveQueue`), shared `PlayerSession` model, instrumentation structs (`CmpCtx`, `SearchMetrics`, `HashMetrics`, `BalanceResult`), and cross-module integration. |
| **Tirenz O. Corminal** | Catalog & Search Lead | `catalog.c`, `search.c` | Opaque `LobbyCatalog` lifecycle, synthetic player generator, Linear & Binary Search, `search_auto()` break-even decision logic. |
| **Niev Vincent C. Lumandog** | Sorting & Benchmark Lead | `sort.c`, `bench.c`, `main.c` | `CmpCtx`-instrumented Insertion, Merge, Heap, and Quick Sort; multi-distribution benchmark harness and console driver. |
| **GJ Duane Z. Cahilog** | Live Queue & Balancer Lead | `hash.c`, `balancer.c` | Separate Chaining hash table (`LiveQueue`) with head/middle/tail deletion and load-factor metrics; Greedy vs. Divide-and-Conquer team balancer. |

## Repository Structure & Data Structures

All `.h` and `.c` files reside in a single flat project directory for clean compilation in Code::Blocks and GCC:

* **`engine.h`**: Public API boundary. Exposes `PlayerSession`, instrumentation structs (`CmpCtx`, `SearchMetrics`, `HashMetrics`, `BalanceResult`), and **opaque handles** (`LobbyCatalog`, `LiveQueue`) so `main.c` and `bench.c` cannot access internal arrays or linked lists directly.
* **`catalog_internal.h`**: Private internal definition of `struct LobbyCatalog` shared strictly among `catalog.c`, `search.c`, `sort.c`, and `balancer.c`.
* **`PlayerSession`**: Fixed-record entity containing `player_id` (unique hash key), `mmr_rating` (500–5000 sort/search/balance key), `ping_ms`, `queue_wait_sec`, and `region_id`.
* **`LiveQueue` (`hash.c`)**: Separate Chaining hash table with prime capacity $M = 4099$ buckets (`HashNode` linked lists), chosen to handle high join/cancel/disconnect churn without tombstone degradation.
* **`balancer.c`**: Compares a Greedy heuristic ($`O(m \log m)`$) against a Divide-and-Conquer Meet-in-the-Middle solver ($`O(m \cdot 2^{m/2})`$) for minimizing team MMR gaps.

## How to Compile & Run

### Option A: Code::Blocks 25.03 (Windows)
1. Open the `.cbp` project file in Code::Blocks (ensure all 9 files are added to both **Debug** and **Release** build targets).
2. Press **F9** (**Build and Run**).
3. *(Windows 11 Note)* If Windows Smart App Control blocks the unsigned local executable, turn Smart App Control **Off** under **Windows Security → App & browser control → Smart App Control settings**, or add a folder exclusion in Windows Defender.

### Option B: Command Line (GCC / MinGW)
Open a terminal inside the project directory and run:

```bash
gcc -O2 -Wall main.c catalog.c search.c sort.c hash.c balancer.c bench.c -o matchmaking.exe
```

Then launch the executable:
* **Command Prompt (`cmd`):** `matchmaking.exe`
* **PowerShell / Git Bash / Linux:** `./matchmaking.exe`

## Execution Modes
When launched, the console driver offers two modes:
* **`[1]` Fast Live Demo Suite:** Runs all 8 automated correctness checks plus reduced-trial benchmarks designed to complete in seconds during the oral defense.
* **`[2]` Full Report Benchmark Suite:** Runs full-scale sweeps (up to $N = 10{,}000$ for search/sort, $\alpha \in [0.25, 1.50]$ for hashing, and $m \in [10, 30]$ across 30 trials for team balancing).

# Dependency-Aware Incremental Build Cache

A C++17 implementation of a simplified incremental build system that demonstrates two classic data structures — a directed graph (with BFS/DFS traversal) and a hand-rolled doubly-linked-list LRU cache — working together to solve one coherent, real problem.

---

## What It Does

1. **Models source files as a directed dependency graph.** If file A includes file B, there is an edge A → B.
2. **Finds every downstream-affected file** when one file changes, via BFS on the reverse adjacency list. This determines the minimal rebuild set.
3. **Caches build artifacts** in a bounded LRU cache. On a cache hit the artifact is reused; on a miss the file is simulated as rebuilt and the artifact is stored.
4. **Invalidates stale cache entries** when a file changes — not just from the LRU tail, but from *anywhere* in the list in O(1), because the dependency graph can flag any file as stale regardless of recency.
5. **Reports measured numbers**: cache hit rate, simulated build time saved versus a naive "rebuild everything" baseline, and BFS analysis time as graph size grows.

---

## Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                         BuildCache                              │
│   onChange(file):                                               │
│     1. BFS on reverse graph  →  affected file set   O(V+E)     │
│     2. invalidate(f) for each affected f            O(1) each  │
│     3. get(f) for non-affected files  →  hit or miss O(1) each │
│     4. rebuild misses; report time saved                        │
│                                                                 │
│  ┌──────────────────────────────┐  ┌──────────────────────────┐│
│  │       DependencyGraph        │  │        LRUCache           ││
│  │  (include/graph.h/.cpp)      │  │  (include/lru_cache.h)   ││
│  │                              │  │                           ││
│  │  adj_[A]   = {B, C}          │  │  map_: key → Node*        ││
│  │  (A depends on B, C)         │  │  (O(1) random access)     ││
│  │                              │  │                           ││
│  │  rev_adj_[B] = {A}           │  │  head ↔ [MRU…LRU] ↔ tail ││
│  │  (B is needed by A)          │  │  (doubly-linked list)     ││
│  │                              │  │                           ││
│  │  getAffected(): BFS O(V+E)   │  │  get():        O(1)       ││
│  │  hasCycle():   DFS O(V+E)    │  │  put():        O(1)       ││
│  │  loadFromFile(): text format │  │  invalidate(): O(1)       ││
│  └──────────────────────────────┘  └──────────────────────────┘│
└─────────────────────────────────────────────────────────────────┘
```

---

## Build and Run

### Prerequisites

- A C++17 compiler (`clang++` or `g++`)
- `make`

### Build

```bash
make            # Release build (default, -O2)
make debug      # Debug build (-g -O0)
make clean      # Remove build artifacts
```

### Run

```bash
./build_cache           # Run all five parts end to end
./build_cache part1     # Part 1: dependency graph + BFS impact analysis
./build_cache part2     # Part 2: LRU cache standalone demo
./build_cache part3     # Part 3: integrated build cache (20-file graph)
./build_cache part4     # Part 4: large synthetic graphs + benchmarks
./build_cache part5     # Part 5: edge cases
```

The sample dependency file (`data/sample_deps.txt`) is loaded automatically in Part 1. You can edit it to try different dependency structures.

---

## Results (measured on Apple M-series, clang++ -O2)

### Part 3 — 15-file project graph, cache capacity = 10

| Scenario | Changed file | Affected | Cache hits | Time saved |
|---|---|---|---|---|
| A | `types.h` (leaf header) | 11 | 2 / 13 | 11% |
| B | `platform.h` (subsystem) | 7 | 4 / 7 | 23% |
| C | `api.h` (high-level) | 1 | 9 / 13 | 55% |
| D | `main.cpp` (top-level) | 0 | 10 / 14 | 59% |

**Key pattern**: changing a low-level header invalidates nearly the whole graph; changing a high-level file invalidates very little. The cache rewards this asymmetry — high-level changes leave most artifacts reusable.

### Part 4 — Scaling table (20 changes per run, cache = 60% of graph)

| Nodes | Edges | Avg BFS (µs) | Hit rate (%) | Time saved (ms) |
|---|---|---|---|---|
| 100 | 331 | 5.0 | 47.4 | 95,873 |
| 500 | 1,563 | 14.2 | 51.6 | 508,410 |
| 1,000 | 3,028 | 22.1 | 53.8 | 1,077,595 |
| 2,000 | 6,008 | 57.2 | 53.1 | 2,122,963 |

BFS time scales roughly linearly with `V + E` as expected. At 2,000 nodes it is still under 60 µs — well within the threshold where it would ever be a bottleneck.

### Part 4 deep dive — 500 nodes, cache = 30% (150 slots), 50 sequential changes

```
Avg files affected per change:  63  (12.6% of graph)
BFS time:     avg=16 µs   min=0.3 µs   max=121 µs
Cache hit rate:  25.6%
Total rebuild:   1,840,966 ms   (vs 2,471,645 ms baseline)
Time saved:        630,679 ms   (25.5% reduction)
Cache hits:        6,397
Cache misses:     18,603
Evictions:        17,500
```

The 25.6% hit rate closely matches the 30% cache capacity, which is the expected steady-state when changes are uniformly distributed across the graph and the cache has no preferred access pattern.

---

## Key Design Decisions (interview explanation)

### Why a directed graph with reverse adjacency?

A forward edge A → B means "A depends on B". When B changes, we need to find everyone who depends on B — that is, traversal in the *reverse* direction. Storing both `adj_` (forward) and `rev_adj_` (reverse) at insert time means the impact-analysis query is a plain BFS on `rev_adj_` with no extra work. The alternative — rebuilding the reverse graph on every query — would be wasteful.

**BFS vs DFS for impact analysis**: either works for reachability; both are O(V + E). BFS was chosen because it naturally produces the affected set level by level (direct dependents first, then transitive), which matches the mental model of "what broke first." DFS would find the same set in a different order. For this use case the ordering doesn't affect correctness.

**Adjacency list vs adjacency matrix**: adjacency lists (`unordered_map<NodeId, vector<NodeId>>`) are the right choice here. Real dependency graphs are sparse — a file typically depends on a handful of headers, not on every other file. An adjacency matrix would use O(V²) memory and O(V) time per edge insertion for a structure where most entries are zero.

### Why a doubly-linked list for the LRU cache?

The standard LRU (doubly-linked list + hashmap) gives O(1) for all three operations:

- **`get(key)`**: hashmap finds the node in O(1); `removeNode` + `insertAfterHead` is O(1) pointer surgery.
- **`put(key, value)`**: same as get, plus evict from `tail_->prev` in O(1).
- **`invalidate(key)`**: hashmap finds the node pointer in O(1); `removeNode` splices it out in O(1).

The `invalidate` operation is the part that *requires* a doubly-linked list. The splice is:
```
node->prev->next = node->next;
node->next->prev = node->prev;
```
Two pointer writes, regardless of where in the list the node sits. With a singly-linked list you only have `next`, so you cannot update the predecessor without scanning from the head — O(n) in the worst case.

Most LRU tutorial implementations only ever remove from the tail. This project needs arbitrary removal because the *dependency graph* determines what is stale, not recency.

### Sentinel nodes

The list uses two dummy sentinel nodes (`head_` and `tail_`) that are never data nodes. This eliminates all null checks in `removeNode` and `insertAfterHead` — every real node always has valid `prev` and `next` neighbors. It is a small but interview-worthy detail.

### Phase-separated cache accounting in `onChange`

`onChange` runs in three phases:

1. **Phase 1a — all `get()` calls**: check every non-affected file against cache. No writes happen here. This guarantees that no file is evicted before we check it.
2. **Phase 1b — `put()` misses from 1a**: files that were evicted by earlier build events get rebuilt and re-inserted.
3. **Phase 2 — rebuild stale files**: the affected set is always a miss (we just invalidated it); insert fresh artifacts.

If phases 1a and 1b were combined — checking and inserting in one loop — each miss's insert could evict a not-yet-checked cached entry, turning would-be hits into misses. The separation gives accurate hit-rate measurements.

---

## Simplifications vs a Real Build System (Bazel/Make)

| This project | A real system like Bazel |
|---|---|
| Build time is a simulated constant (hash-varied) | Actual compilation, linking, test execution |
| Artifacts are strings | Compiled object files, executables, test results |
| Cache lives in memory (process lifetime) | Persistent on-disk cache; distributed remote cache |
| Graph loaded from a text file | Derived by parsing source files, BUILD files, or Makefiles |
| No topological rebuild order | Rebuilds in topological order so dependencies are ready before dependents |
| No incremental file content hashing | Bazel uses content hashing (action keys) not just graph structure |
| Single-threaded BFS | Real systems parallelize the build across all affected nodes |
| LRU eviction policy | Real caches use content-addressed eviction (least-needed, size-bounded) |

The graph structure (BFS for impact analysis, DFS for cycle detection) and the LRU cache mechanics (O(1) arbitrary removal via doubly-linked list) are real and translate directly. The simulation layer is what is simplified.

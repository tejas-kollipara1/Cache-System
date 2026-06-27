#include "graph.h"
#include "lru_cache.h"
#include "build_cache.h"

#include <iostream>
#include <iomanip>
#include <sstream>
#include <vector>
#include <string>
#include <chrono>
#include <random>
#include <algorithm>
#include <cassert>
#include <functional>

// ─────────────────────────────────────────────────────────────
// Printing helpers
// ─────────────────────────────────────────────────────────────

static void banner(const std::string& title) {
    std::cout << "\n" << std::string(64, '=') << "\n"
              << "  " << title << "\n"
              << std::string(64, '=') << "\n";
}

static void section(const std::string& title) {
    std::cout << "\n--- " << title << " ---\n";
}

// ─────────────────────────────────────────────────────────────
// Part 1: Dependency Graph
// ─────────────────────────────────────────────────────────────

void demoPart1() {
    banner("PART 1: Dependency Graph – BFS Impact Analysis + Cycle Detection");

    // Simulate a small C++ project dependency tree.
    // Edge A→B means "A includes / depends on B".
    DependencyGraph g;
    g.addEdge("main.cpp",  "app.h");
    g.addEdge("main.cpp",  "logger.h");
    g.addEdge("app.h",     "config.h");
    g.addEdge("app.h",     "utils.h");
    g.addEdge("logger.h",  "utils.h");
    g.addEdge("logger.h",  "io.h");
    g.addEdge("config.h",  "types.h");
    g.addEdge("utils.h",   "types.h");
    g.addEdge("io.h",      "platform.h");
    g.addNode("platform.h");

    std::cout << "Graph: " << g.nodeCount() << " nodes, "
              << g.edgeCount() << " edges\n\n";

    std::cout << "Forward edges (A depends on B):\n";
    for (const auto& [from, tos] : g.forwardAdj())
        for (const auto& to : tos)
            std::cout << "  " << from << " → " << to << "\n";

    // ── Impact analysis examples ──
    section("types.h changes – what must rebuild?");
    {
        auto aff = g.getAffected("types.h");
        std::cout << "Affected (" << aff.size() << "):\n";
        for (const auto& f : aff) std::cout << "  " << f << "\n";
    }

    section("platform.h changes – what must rebuild?");
    {
        auto aff = g.getAffected("platform.h");
        std::cout << "Affected (" << aff.size() << "):\n";
        for (const auto& f : aff) std::cout << "  " << f << "\n";
    }

    section("main.cpp changes – what must rebuild?");
    {
        auto aff = g.getAffected("main.cpp");
        std::cout << "Affected (" << aff.size() << " – nothing depends on main.cpp):\n";
        if (aff.empty()) std::cout << "  (none)\n";
    }

    // ── Cycle detection – acyclic graph ──
    section("Cycle detection on acyclic graph");
    {
        std::vector<std::string> cyc;
        std::cout << "Has cycle: " << (g.hasCycle(cyc) ? "YES" : "NO (correct)") << "\n";
    }

    // ── Cycle detection – cyclic graph ──
    section("Cycle detection on A→B→C→A");
    {
        DependencyGraph cyc_g;
        cyc_g.addEdge("module_a.h", "module_b.h");
        cyc_g.addEdge("module_b.h", "module_c.h");
        cyc_g.addEdge("module_c.h", "module_a.h");

        std::vector<std::string> cyc;
        bool found = cyc_g.hasCycle(cyc);
        std::cout << "Has cycle: " << (found ? "YES (correct)" : "NO (BUG)") << "\n";
        if (found) {
            std::cout << "Cycle path: ";
            for (const auto& n : cyc) std::cout << n << " ";
            std::cout << "\n";
        }
    }

    // ── Load from file ──
    section("Load graph from data/sample_deps.txt");
    {
        try {
            DependencyGraph fg;
            fg.loadFromFile("data/sample_deps.txt");
            std::cout << "Loaded: " << fg.nodeCount() << " nodes, "
                      << fg.edgeCount() << " edges\n";
            auto aff = fg.getAffected("types.h");
            std::cout << "Affected when types.h changes: " << aff.size() << " files\n";
        } catch (const std::exception& e) {
            std::cout << "(skipped: " << e.what() << ")\n";
        }
    }
}

// ─────────────────────────────────────────────────────────────
// Part 2: LRU Cache standalone demo
// ─────────────────────────────────────────────────────────────

void demoPart2() {
    banner("PART 2: LRU Cache – get / put / eviction / O(1) mid-list invalidation");

    LRUCache cache(4);

    auto show = [&](const std::string& label) {
        auto order = cache.getOrder();
        std::cout << "  " << std::left << std::setw(40) << label << " │ [";
        for (std::size_t i = 0; i < order.size(); ++i) {
            if (i) std::cout << ", ";
            std::cout << order[i];
        }
        std::cout << "]  size=" << cache.size() << "/" << cache.capacity() << "\n";
    };

    std::cout << "(list shown MRU → LRU)\n\n";

    // ── Build up to capacity ──
    section("put(A..D) – fill to capacity");
    cache.put("A", "val_A"); show("put(A)");
    cache.put("B", "val_B"); show("put(B)");
    cache.put("C", "val_C"); show("put(C)");
    cache.put("D", "val_D"); show("put(D)");

    // ── get promotes to MRU ──
    section("get(B) – promotes B to MRU");
    auto v = cache.get("B");
    std::cout << "  get(B) = " << v.value_or("MISS") << "\n";
    show("after get(B)");

    // ── eviction on put when full ──
    section("put(E) – cache full, evicts LRU");
    cache.put("E", "val_E");
    show("after put(E)");
    std::cout << "  A evicted? "
              << (cache.contains("A") ? "NO – BUG" : "YES – correct") << "\n";

    // ── O(1) arbitrary invalidation ──
    section("invalidate(C) – O(1) removal from middle of list");
    std::cout << "Before:\n";
    show("state");
    bool removed = cache.invalidate("C");
    std::cout << "After invalidate(C) (returned " << (removed ? "true" : "false") << "):\n";
    show("state");

    // ── invalidate non-existent key ──
    section("invalidate(GHOST) – key not in cache");
    bool r2 = cache.invalidate("GHOST");
    std::cout << "  returned: " << (r2 ? "true (BUG)" : "false (correct)") << "\n";

    // ── update existing key ──
    section("put(D, new_value) – update in-place, move to MRU");
    cache.put("D", "new_D");
    show("after put(D, new_D)");

    // ── miss path ──
    section("get(MISS) – cache miss");
    auto mv = cache.get("MISS");
    std::cout << "  get(MISS) = " << mv.value_or("(nullopt)") << "\n";

    // ── stats ──
    section("Session stats");
    std::cout << "  hits=" << cache.hits()
              << "  misses=" << cache.misses()
              << "  evictions=" << cache.evictions() << "\n";

    // ── correctness assertions ──
    section("Assertions (silent if OK)");
    {
        LRUCache c(3);
        c.put("x", "1"); c.put("y", "2"); c.put("z", "3");
        assert(c.get("x").value() == "1");    // hit
        c.put("w", "4");                       // evicts y (LRU after x promoted)
        assert(!c.contains("y"));
        assert(c.contains("x"));
        c.invalidate("z");
        assert(!c.contains("z"));
        assert(c.size() == 2);
        // verify list integrity: MRU→LRU should be w, x
        auto ord = c.getOrder();
        assert(ord.size() == 2);
        assert(ord[0] == "w");
        assert(ord[1] == "x");
        std::cout << "  All assertions passed.\n";
    }
}

// ─────────────────────────────────────────────────────────────
// Part 3: Integrated build cache (20-file graph)
// ─────────────────────────────────────────────────────────────

void demoPart3() {
    banner("PART 3: Integrated Build Cache – 20-file project graph");

    DependencyGraph g;
    // Leaf headers (no deps)
    g.addNode("types.h");
    g.addNode("platform.h");
    g.addNode("stdcompat.h");
    // Layer 1 – base utilities
    g.addEdge("utils.h",    "types.h");
    g.addEdge("utils.h",    "stdcompat.h");
    g.addEdge("strings.h",  "types.h");
    g.addEdge("memory.h",   "types.h");
    g.addEdge("io.h",       "platform.h");
    // Layer 2 – mid-level components
    g.addEdge("config.h",   "utils.h");
    g.addEdge("config.h",   "strings.h");
    g.addEdge("logger.h",   "utils.h");
    g.addEdge("logger.h",   "io.h");
    g.addEdge("parser.h",   "strings.h");
    g.addEdge("parser.h",   "memory.h");
    g.addEdge("network.h",  "io.h");
    g.addEdge("network.h",  "memory.h");
    // Layer 3 – high-level modules
    g.addEdge("server.h",   "network.h");
    g.addEdge("server.h",   "config.h");
    g.addEdge("server.h",   "logger.h");
    g.addEdge("database.h", "parser.h");
    g.addEdge("database.h", "memory.h");
    g.addEdge("database.h", "logger.h");
    g.addEdge("api.h",      "server.h");
    g.addEdge("api.h",      "database.h");
    // Layer 4 – application entry point
    g.addEdge("main.cpp",   "api.h");
    g.addEdge("main.cpp",   "config.h");
    g.addEdge("main.cpp",   "logger.h");

    std::cout << "Graph: " << g.nodeCount() << " nodes, "
              << g.edgeCount() << " edges\n";

    // Cache intentionally smaller than graph to exercise eviction
    BuildCache bc(10, 200.0);
    bc.loadGraph(g);
    bc.warmUp();

    std::cout << "Cache capacity: " << bc.cache().capacity()
              << " / " << g.nodeCount() << " (smaller → eviction pressure)\n";

    auto printResult = [](const ChangeResult& r) {
        std::cout << "\nChanged: " << r.changed_file << "\n";
        std::cout << "Affected (" << r.affected.size() << " files):\n";
        for (const auto& f : r.affected) std::cout << "  " << f << "\n";
        if (r.affected.empty()) std::cout << "  (none)\n";
        std::cout << std::fixed << std::setprecision(1);
        std::cout << "Rebuilt:             " << r.rebuilt.size() << " files\n";
        std::cout << "Served from cache:   " << r.served_from_cache << " files\n";
        std::cout << "Rebuild cost:        " << r.total_simulated_build_ms << " ms\n";
        std::cout << "Baseline (all):      " << r.baseline_build_ms << " ms\n";
        std::cout << "Time saved:          "
                  << (r.baseline_build_ms - r.total_simulated_build_ms) << " ms  ("
                  << std::setprecision(0)
                  << (r.baseline_build_ms > 0
                          ? (r.baseline_build_ms - r.total_simulated_build_ms) /
                                r.baseline_build_ms * 100.0
                          : 0.0)
                  << "% reduction)\n";
        std::cout << "BFS analysis time:   " << std::setprecision(2)
                  << r.impact_analysis_us << " µs\n";
    };

    section("Scenario A: types.h changes (low-level header – wide blast radius)");
    bc.warmUp();
    printResult(bc.onChange("types.h"));

    section("Scenario B: platform.h changes (separate subsystem)");
    bc.warmUp();
    printResult(bc.onChange("platform.h"));

    section("Scenario C: api.h changes (high-level – small blast radius)");
    bc.warmUp();
    printResult(bc.onChange("api.h"));

    section("Scenario D: main.cpp changes (nothing depends on it)");
    bc.warmUp();
    printResult(bc.onChange("main.cpp"));
}

// ─────────────────────────────────────────────────────────────
// Synthetic graph generator (used in Parts 4 & 5)
// All edges go from higher-index to lower-index, guaranteeing a DAG.
// ─────────────────────────────────────────────────────────────

static DependencyGraph makeSyntheticGraph(int n, int avg_deps, unsigned seed = 42) {
    DependencyGraph g;
    std::mt19937 rng(seed);

    std::vector<std::string> names;
    names.reserve(n);
    for (int i = 0; i < n; ++i) {
        names.push_back("file_" + std::to_string(i) + ".h");
        g.addNode(names.back());
    }

    for (int i = 1; i < n; ++i) {
        int max_deps = std::min(avg_deps * 2, i);
        int n_deps = std::uniform_int_distribution<int>(0, max_deps)(rng);

        // Sample `n_deps` unique predecessors from [0, i)
        std::vector<int> cands;
        cands.reserve(i);
        for (int j = 0; j < i; ++j) cands.push_back(j);
        std::shuffle(cands.begin(), cands.end(), rng);

        for (int k = 0; k < n_deps; ++k)
            g.addEdge(names[i], names[cands[k]]);
    }
    return g;
}

// ─────────────────────────────────────────────────────────────
// Part 4: Large-graph benchmarks
// ─────────────────────────────────────────────────────────────

void demoPart4() {
    banner("PART 4: Performance Benchmarks on Synthetic Graphs");

    std::cout << "\nScaling table (20 file-change events per graph size):\n\n";
    std::cout << std::left
              << std::setw(8)  << "Nodes"
              << std::setw(10) << "Edges"
              << std::setw(16) << "Avg BFS (µs)"
              << std::setw(16) << "Hit rate (%)"
              << std::setw(18) << "Time saved (ms)"
              << "\n"
              << std::string(68, '-') << "\n";

    for (int n : {100, 500, 1000, 2000}) {
        DependencyGraph g = makeSyntheticGraph(n, 3);
        std::size_t cap = static_cast<std::size_t>(n * 0.6);
        BuildCache bc(cap, 100.0);
        bc.loadGraph(g);
        bc.warmUp();

        std::mt19937 rng(99);
        std::vector<std::string> all(g.nodes().begin(), g.nodes().end());

        double total_bfs = 0, total_saved = 0;
        const int K = 20;
        for (int i = 0; i < K; ++i) {
            int idx = std::uniform_int_distribution<int>(0, (int)all.size()-1)(rng);
            auto res = bc.onChange(all[idx]);
            total_bfs   += res.impact_analysis_us;
            total_saved += (res.baseline_build_ms - res.total_simulated_build_ms);
        }

        std::cout << std::left
                  << std::setw(8)  << n
                  << std::setw(10) << g.edgeCount()
                  << std::setw(16) << std::fixed << std::setprecision(2) << (total_bfs / K)
                  << std::setw(16) << std::setprecision(1) << (bc.hitRate() * 100.0)
                  << std::setw(18) << std::setprecision(1) << total_saved
                  << "\n";
    }

    // ── Deep dive: 500-node graph, 50 changes, small cache ──
    section("Deep dive: 500 nodes, cache=150, 50 sequential changes");

    DependencyGraph g = makeSyntheticGraph(500, 3, 77);
    BuildCache bc(150, 100.0);
    bc.loadGraph(g);
    bc.warmUp();

    std::mt19937 rng(55);
    std::vector<std::string> all(g.nodes().begin(), g.nodes().end());

    std::size_t total_aff = 0;
    double total_bfs = 0, total_rebuild = 0, total_baseline = 0;
    double min_bfs = 1e9, max_bfs = 0;

    for (int i = 0; i < 50; ++i) {
        int idx = std::uniform_int_distribution<int>(0, (int)all.size()-1)(rng);
        auto res = bc.onChange(all[idx]);
        total_aff     += res.affected.size();
        total_bfs     += res.impact_analysis_us;
        total_rebuild += res.total_simulated_build_ms;
        total_baseline+= res.baseline_build_ms;
        min_bfs = std::min(min_bfs, res.impact_analysis_us);
        max_bfs = std::max(max_bfs, res.impact_analysis_us);
    }

    double saved = total_baseline - total_rebuild;
    std::cout << std::fixed;
    std::cout << "  Graph:         " << g.nodeCount() << " nodes, " << g.edgeCount() << " edges\n";
    std::cout << "  Cache:         150 / 500 slots (30% capacity)\n";
    std::cout << "  Changes:       50\n";
    std::cout << "  Avg affected:  " << (total_aff / 50) << " files per change\n";
    std::cout << "  BFS time:      avg=" << std::setprecision(2) << (total_bfs / 50)
              << " µs  min=" << min_bfs << " µs  max=" << max_bfs << " µs\n";
    std::cout << "  Cache hit rate:" << std::setprecision(1) << (bc.hitRate() * 100.0) << "%\n";
    std::cout << "  Total rebuild: " << std::setprecision(1) << total_rebuild << " ms\n";
    std::cout << "  Total baseline:" << total_baseline << " ms  (rebuild everything each time)\n";
    std::cout << "  Time saved:    " << saved << " ms  ("
              << std::setprecision(1) << (saved / total_baseline * 100.0) << "% reduction)\n";
    std::cout << "  Cache hits:    " << bc.totalCacheHits() << "\n";
    std::cout << "  Cache misses:  " << bc.totalCacheMisses() << "\n";
    std::cout << "  Evictions:     " << bc.cache().evictions() << "\n";
}

// ─────────────────────────────────────────────────────────────
// Part 5: Edge cases
// ─────────────────────────────────────────────────────────────

void demoPart5() {
    banner("PART 5: Edge Cases");

    // ── Case 1: isolated node ──
    section("Case 1: isolated file with no deps and no dependents");
    {
        DependencyGraph g;
        g.addNode("standalone.h");
        g.addEdge("main.cpp", "utils.h");   // unrelated edge

        auto aff = g.getAffected("standalone.h");
        std::cout << "Affected when standalone.h changes: "
                  << aff.size() << "  (expected: 0)\n";

        BuildCache bc(5, 100.0);
        bc.loadGraph(g);
        bc.warmUp();
        auto res = bc.onChange("standalone.h");
        std::cout << "Rebuilt:          " << res.rebuilt.size()
                  << "  (only standalone.h)\n";
        std::cout << "Served from cache:" << res.served_from_cache
                  << "  (all other unrelated files hit cache)\n";
    }

    // ── Case 2: high fan-in ──
    section("Case 2: high fan-in – 15 files all depend on base.h");
    {
        DependencyGraph g;
        g.addNode("base.h");
        for (int i = 0; i < 15; ++i)
            g.addEdge("file_" + std::to_string(i) + ".cpp", "base.h");

        auto aff = g.getAffected("base.h");
        std::cout << "Affected when base.h changes: " << aff.size()
                  << "  (expected: 15)\n";

        BuildCache bc(8, 100.0);
        bc.loadGraph(g);
        bc.warmUp();
        auto res = bc.onChange("base.h");
        std::cout << "Rebuild cost: " << std::fixed << std::setprecision(1)
                  << res.total_simulated_build_ms << " ms\n";
        std::cout << "Time saved vs baseline: "
                  << (res.baseline_build_ms - res.total_simulated_build_ms) << " ms\n";
    }

    // ── Case 3: circular dependency ──
    section("Case 3: circular dependency (A→B→C→A)");
    {
        DependencyGraph g;
        g.addEdge("alpha.h", "beta.h");
        g.addEdge("beta.h",  "gamma.h");
        g.addEdge("gamma.h", "alpha.h");

        std::vector<std::string> cyc;
        bool found = g.hasCycle(cyc);
        std::cout << "Cycle detected: " << (found ? "YES (correct)" : "NO – BUG") << "\n";
        if (found) {
            std::cout << "Cycle: ";
            for (const auto& n : cyc) std::cout << n << " ";
            std::cout << "\n";
        }

        // Confirm that even with a cycle the BFS on reverse adj still terminates
        // (visited-set prevents infinite loops)
        auto aff = g.getAffected("alpha.h");
        std::cout << "getAffected(alpha.h) with cycle: returned "
                  << aff.size() << " nodes (no infinite loop – correct)\n";
    }

    // ── Case 4: cache much smaller than graph ──
    section("Case 4: cache pressure – cache=5, graph=40 nodes, 40 changes");
    {
        DependencyGraph g = makeSyntheticGraph(40, 2, 123);
        BuildCache bc(5, 100.0);  // tiny cache
        bc.loadGraph(g);
        bc.warmUp();

        std::mt19937 rng(55);
        std::vector<std::string> all(g.nodes().begin(), g.nodes().end());

        for (int i = 0; i < 40; ++i) {
            int idx = std::uniform_int_distribution<int>(0, (int)all.size()-1)(rng);
            bc.onChange(all[idx]);
        }

        std::cout << "Cache hits:    " << bc.totalCacheHits() << "\n";
        std::cout << "Cache misses:  " << bc.totalCacheMisses() << "\n";
        std::cout << "Evictions:     " << bc.cache().evictions() << "\n";
        std::cout << "Hit rate:      " << std::fixed << std::setprecision(1)
                  << (bc.hitRate() * 100.0) << "%\n";
        std::cout << "\nKey observation: small cache → lower hit rate → more rebuilds,\n"
                  << "but correctness is NEVER compromised. A cache miss just means\n"
                  << "we rebuild when we could have reused – we never skip a required\n"
                  << "rebuild, because invalidation always removes stale entries before\n"
                  << "we even check the cache for the affected file.\n";
    }

    // ── Case 5: diamond dependency ──
    section("Case 5: diamond dependency (A→B,C; B→D; C→D)");
    {
        DependencyGraph g;
        g.addEdge("A", "B");
        g.addEdge("A", "C");
        g.addEdge("B", "D");
        g.addEdge("C", "D");

        auto aff = g.getAffected("D");
        std::cout << "Affected when D changes: " << aff.size()
                  << "  (expected: 3 – A, B, C; each counted once)\n";
        for (const auto& f : aff) std::cout << "  " << f << "\n";
    }
}

// ─────────────────────────────────────────────────────────────
// main
// ─────────────────────────────────────────────────────────────

int main(int argc, char* argv[]) {
    std::string mode = (argc > 1) ? argv[1] : "all";

    std::cout << "╔══════════════════════════════════════════════════════════════╗\n"
              << "║       Dependency-Aware Incremental Build Cache               ║\n"
              << "║       Graph (BFS/DFS) + Hand-rolled LRU (doubly-linked list) ║\n"
              << "╚══════════════════════════════════════════════════════════════╝\n";

    if (mode == "all" || mode == "part1") demoPart1();
    if (mode == "all" || mode == "part2") demoPart2();
    if (mode == "all" || mode == "part3") demoPart3();
    if (mode == "all" || mode == "part4") demoPart4();
    if (mode == "all" || mode == "part5") demoPart5();

    std::cout << "\n" << std::string(64, '=') << "\n"
              << "  Done.\n"
              << std::string(64, '=') << "\n";
    return 0;
}

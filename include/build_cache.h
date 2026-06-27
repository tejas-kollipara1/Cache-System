#pragma once
#include "graph.h"
#include "lru_cache.h"
#include <string>
#include <vector>
#include <cstddef>

struct BuildResult {
    std::string file;
    bool from_cache;            // true → served from cache (zero rebuild cost)
    double simulated_build_ms;  // 0 if from_cache; otherwise the simulated cost
};

struct ChangeResult {
    std::string changed_file;
    std::vector<std::string> affected;        // all downstream files that must rebuild
    std::vector<BuildResult> rebuilt;         // only the files that were actually rebuilt
    std::size_t served_from_cache{0};         // files whose cached artifact was reused
    double impact_analysis_us{0.0};           // time for the reverse-BFS (microseconds)
    double total_simulated_build_ms{0.0};     // actual rebuild cost this event
    double baseline_build_ms{0.0};            // cost of naive rebuild-everything
};

class BuildCache {
public:
    // cache_capacity: max artifacts held in LRU cache
    // avg_build_ms:   average simulated compilation time per file
    BuildCache(std::size_t cache_capacity, double avg_build_ms = 100.0);

    void loadGraph(const std::string& dep_file);
    void loadGraph(const DependencyGraph& g);

    // Pre-populate cache with all current artifacts; resets stats.
    void warmUp();

    // Handle a file-changed event:
    //   1. BFS to find all downstream-affected files
    //   2. Invalidate their cache entries (O(1) per file via doubly-linked list)
    //   3. Rebuild only the affected set; everything else stays cached
    ChangeResult onChange(const std::string& changed_file);

    const DependencyGraph& graph() const { return graph_; }
    const LRUCache& cache() const { return cache_; }
    LRUCache& cache() { return cache_; }

    double hitRate() const;
    std::size_t totalCacheHits() const { return cache_.hits(); }
    std::size_t totalCacheMisses() const { return cache_.misses(); }

private:
    DependencyGraph graph_;
    LRUCache cache_;
    double avg_build_ms_;

    // Deterministic but varied build time per file (hash-based, range 0.5x–1.5x avg)
    double buildTimeFor(const std::string& file) const;

    // Try cache first; on miss, simulate a build and re-insert the artifact.
    BuildResult buildFile(const std::string& file);
};

#include "build_cache.h"
#include <chrono>
#include <functional>

BuildCache::BuildCache(std::size_t cap, double avg_ms)
    : cache_(cap), avg_build_ms_(avg_ms) {}

void BuildCache::loadGraph(const std::string& path) {
    graph_.loadFromFile(path);
}

void BuildCache::loadGraph(const DependencyGraph& g) {
    graph_ = g;
}

// Varies build time deterministically per file so results look realistic.
// Range: [0.5 × avg, 1.5 × avg]. Using hash avoids a per-call RNG.
double BuildCache::buildTimeFor(const std::string& file) const {
    std::size_t h = std::hash<std::string>{}(file);
    return avg_build_ms_ * (0.5 + static_cast<double>(h % 1000) / 1000.0);
}

void BuildCache::warmUp() {
    // Seed the cache with a fresh artifact for every node in the graph.
    // If graph > capacity, the LRU eviction logic kicks in naturally and
    // the cache ends up holding the most-recently-inserted subset.
    for (const auto& node : graph_.nodes())
        cache_.put(node, "artifact_v0_" + node);

    // Clear stats so warmup insertions don't inflate the session numbers.
    cache_.resetStats();
}

BuildResult BuildCache::buildFile(const std::string& file) {
    auto cached = cache_.get(file);
    if (cached) {
        // Cache hit: skip rebuild, promote to MRU (done inside get()).
        return {file, true, 0.0};
    }
    // Cache miss: simulate compilation and store the new artifact.
    double ms = buildTimeFor(file);
    cache_.put(file, "artifact_rebuilt_" + file);
    return {file, false, ms};
}

ChangeResult BuildCache::onChange(const std::string& changed_file) {
    ChangeResult res;
    res.changed_file = changed_file;

    // Step 1: Impact analysis via reverse-BFS on the dependency graph.
    // This is O(V + E) and is the part that scales with graph size.
    auto t0 = std::chrono::high_resolution_clock::now();
    res.affected = graph_.getAffected(changed_file);
    auto t1 = std::chrono::high_resolution_clock::now();
    res.impact_analysis_us =
        std::chrono::duration<double, std::micro>(t1 - t0).count();

    // Step 2: Invalidate stale cache entries.
    // Each invalidate() call is O(1) thanks to the doubly-linked list.
    cache_.invalidate(changed_file);
    for (const auto& f : res.affected) cache_.invalidate(f);

    // O(1) membership test for the stale set.
    std::unordered_set<std::string> stale(res.affected.begin(), res.affected.end());
    stale.insert(changed_file);

    // Baseline: cost of rebuilding everything (the naive approach we avoid).
    for (const auto& n : graph_.nodes())
        res.baseline_build_ms += buildTimeFor(n);

    // Three-phase design — separating reads from writes is key:
    //
    // Phase 1a — GET all non-affected files (no cache writes yet).
    //   Every cache lookup happens before any insert, so no entry can be evicted
    //   from under a not-yet-executed get().  This gives accurate hit accounting.
    //
    // Phase 1b — PUT the misses from 1a back into cache.
    //   Files we already got() in 1a were moved to MRU, so they survive eviction
    //   longest.  Files that missed are freshly populated for future events.
    //
    // Phase 2 — Rebuild stale files (always misses; we just invalidated them).
    //   These inserts may evict some non-affected entries, but phase 1 has
    //   already counted all reachable hits by this point.

    std::vector<std::string> non_affected_misses;

    for (const auto& n : graph_.nodes()) {
        if (stale.count(n)) continue;
        auto cached = cache_.get(n);          // only reads; no evicting writes here
        if (cached) {
            ++res.served_from_cache;
        } else {
            non_affected_misses.push_back(n);
        }
    }

    for (const auto& n : non_affected_misses) {
        double ms = buildTimeFor(n);
        cache_.put(n, "artifact_rebuilt_" + n);
        res.rebuilt.push_back({n, false, ms});
        res.total_simulated_build_ms += ms;
    }

    for (const auto& f : stale) {
        auto br = buildFile(f);               // get() → miss → put()
        res.rebuilt.push_back(br);
        res.total_simulated_build_ms += br.simulated_build_ms;
    }

    return res;
}

double BuildCache::hitRate() const {
    std::size_t total = cache_.hits() + cache_.misses();
    return total == 0 ? 0.0 : static_cast<double>(cache_.hits()) / total;
}

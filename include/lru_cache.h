#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <optional>
#include <cstddef>

// Each entry in the cache is a node in a doubly-linked list.
// The explicit prev/next pointers are the whole point: they let
// removeNode() splice any node out in O(1) without scanning.
struct CacheNode {
    std::string key;
    std::string value;
    CacheNode* prev{nullptr};
    CacheNode* next{nullptr};

    CacheNode() = default;
    CacheNode(std::string k, std::string v)
        : key(std::move(k)), value(std::move(v)) {}
};

class LRUCache {
public:
    explicit LRUCache(std::size_t capacity);
    ~LRUCache();

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // O(1): return value for key; moves node to MRU end on hit.
    std::optional<std::string> get(const std::string& key);

    // O(1): insert or update key. Evicts LRU entry if already at capacity.
    void put(const std::string& key, const std::string& value);

    // O(1): remove a specific key from *anywhere* in the list.
    //
    // This is the key operation that dependency invalidation requires.
    // Implementation: map_ gives us the node pointer in O(1), then
    // node->prev->next = node->next; node->next->prev = node->prev
    // splices it out in O(1).
    //
    // With a singly-linked list this would be O(n): you'd need to scan
    // from head to find the predecessor before you could unlink the node.
    bool invalidate(const std::string& key);

    bool contains(const std::string& key) const;
    std::size_t size() const { return map_.size(); }
    std::size_t capacity() const { return capacity_; }

    // Returns keys ordered MRU → LRU (for debugging/display)
    std::vector<std::string> getOrder() const;

    std::size_t hits() const { return hits_; }
    std::size_t misses() const { return misses_; }
    std::size_t evictions() const { return evictions_; }
    void resetStats() { hits_ = misses_ = evictions_ = 0; }

private:
    std::size_t capacity_;
    // O(1) lookup: key → raw pointer to its list node
    std::unordered_map<std::string, CacheNode*> map_;

    // Sentinel nodes bracket the real list so insert/remove never
    // need null-checks at the boundaries.
    //   head_ ↔ [MRU ... LRU] ↔ tail_
    CacheNode* head_;  // sentinel: MRU side
    CacheNode* tail_;  // sentinel: LRU side

    std::size_t hits_{0};
    std::size_t misses_{0};
    std::size_t evictions_{0};

    // Splice node out of the list (does NOT free it).
    void removeNode(CacheNode* node);
    // Insert node immediately after head_ (making it the new MRU).
    void insertAfterHead(CacheNode* node);
};

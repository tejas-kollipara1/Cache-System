#include "lru_cache.h"
#include <stdexcept>

LRUCache::LRUCache(std::size_t capacity) : capacity_(capacity) {
    if (capacity_ == 0) throw std::invalid_argument("LRU capacity must be >= 1");

    // Allocate sentinel nodes. All real data nodes live between them.
    head_ = new CacheNode{};
    tail_ = new CacheNode{};
    head_->next = tail_;
    tail_->prev = head_;
}

LRUCache::~LRUCache() {
    for (CacheNode* cur = head_; cur; ) {
        CacheNode* nxt = cur->next;
        delete cur;
        cur = nxt;
    }
}

// The core primitive: splice `node` out of the doubly-linked list in O(1).
//
// This works because we have direct pointers to both neighbors:
//   ... ← prev ↔ node ↔ next → ...
// becomes:
//   ... ← prev ↔ next → ...
//
// A singly-linked list could not do this in O(1): it has no prev pointer,
// so you would need an O(n) scan from head_ to find the predecessor first.
void LRUCache::removeNode(CacheNode* node) {
    node->prev->next = node->next;
    node->next->prev = node->prev;
    // node's own prev/next are left dangling — caller owns lifetime.
}

// Insert `node` immediately after head_ sentinel (MRU position).
void LRUCache::insertAfterHead(CacheNode* node) {
    node->next       = head_->next;
    node->prev       = head_;
    head_->next->prev = node;
    head_->next      = node;
}

std::optional<std::string> LRUCache::get(const std::string& key) {
    auto it = map_.find(key);
    if (it == map_.end()) {
        ++misses_;
        return std::nullopt;
    }
    ++hits_;
    // Promote to MRU by removing from current position and reinserting at front.
    removeNode(it->second);
    insertAfterHead(it->second);
    return it->second->value;
}

void LRUCache::put(const std::string& key, const std::string& value) {
    auto it = map_.find(key);
    if (it != map_.end()) {
        // Update value in-place and move to MRU.
        it->second->value = value;
        removeNode(it->second);
        insertAfterHead(it->second);
        return;
    }

    if (map_.size() >= capacity_) {
        // Evict the LRU entry: the real node just before tail_.
        CacheNode* lru = tail_->prev;
        removeNode(lru);
        map_.erase(lru->key);
        delete lru;
        ++evictions_;
    }

    CacheNode* node = new CacheNode(key, value);
    insertAfterHead(node);
    map_[key] = node;
}

// O(1) removal of an arbitrary key — the operation that sets this apart
// from a basic LRU that can only evict from the tail.
bool LRUCache::invalidate(const std::string& key) {
    auto it = map_.find(key);
    if (it == map_.end()) return false;

    // map_ gives us the node pointer directly; no list scan needed.
    removeNode(it->second);
    delete it->second;
    map_.erase(it);
    return true;
}

bool LRUCache::contains(const std::string& key) const {
    return map_.count(key) > 0;
}

std::vector<std::string> LRUCache::getOrder() const {
    std::vector<std::string> order;
    for (CacheNode* cur = head_->next; cur != tail_; cur = cur->next)
        order.push_back(cur->key);
    return order;
}

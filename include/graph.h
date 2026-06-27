#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <cstddef>

class DependencyGraph {
public:
    using NodeId = std::string;

    void addNode(const NodeId& id);
    // Declares that `from` depends on `to`: edge from → to
    void addEdge(const NodeId& from, const NodeId& to);
    void loadFromFile(const std::string& path);

    // BFS on reverse adjacency: finds every file that must be rebuilt
    // when `changed` changes (directly and transitively dependent files).
    // The `changed` node itself is NOT included in the result.
    std::vector<NodeId> getAffected(const NodeId& changed) const;

    // DFS 3-coloring cycle detection.
    // Returns true if a cycle exists; fills cycle_path with the nodes involved.
    bool hasCycle(std::vector<NodeId>& cycle_path) const;

    bool hasNode(const NodeId& id) const;
    std::size_t nodeCount() const { return nodes_.size(); }
    std::size_t edgeCount() const;

    const std::unordered_map<NodeId, std::vector<NodeId>>& forwardAdj() const { return adj_; }
    const std::unordered_map<NodeId, std::vector<NodeId>>& reverseAdj() const { return rev_adj_; }
    const std::unordered_set<NodeId>& nodes() const { return nodes_; }

private:
    // adj_[A] = {B, C} means "A depends on B and C"
    std::unordered_map<NodeId, std::vector<NodeId>> adj_;
    // rev_adj_[B] = {A} means "A depends on B" (reverse: who needs B?)
    std::unordered_map<NodeId, std::vector<NodeId>> rev_adj_;
    std::unordered_set<NodeId> nodes_;

    // Recursive DFS helper: `path` is the current DFS call stack.
    bool dfsCycle(const NodeId& node,
                  std::unordered_map<NodeId, int>& color,
                  std::vector<NodeId>& path,
                  std::vector<NodeId>& cycle_path) const;
};

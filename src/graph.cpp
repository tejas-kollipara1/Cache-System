#include "graph.h"
#include <queue>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <algorithm>

void DependencyGraph::addNode(const NodeId& id) {
    if (nodes_.insert(id).second) {
        adj_[id];      // default-construct empty adjacency list if absent
        rev_adj_[id];
    }
}

void DependencyGraph::addEdge(const NodeId& from, const NodeId& to) {
    addNode(from);
    addNode(to);
    adj_[from].push_back(to);
    rev_adj_[to].push_back(from);
}

void DependencyGraph::loadFromFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("Cannot open dependency file: " + path);

    auto trim = [](std::string s) {
        const char* ws = " \t\r";
        s.erase(0, s.find_first_not_of(ws));
        auto end = s.find_last_not_of(ws);
        if (end != std::string::npos) s.resize(end + 1);
        else s.clear();
        return s;
    };

    std::string line;
    while (std::getline(f, line)) {
        // Strip inline comments
        auto hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;

        auto colon = line.find(':');
        if (colon == std::string::npos) continue;

        NodeId from = trim(line.substr(0, colon));
        if (from.empty()) continue;

        addNode(from);

        std::istringstream iss(line.substr(colon + 1));
        NodeId dep;
        while (iss >> dep) addEdge(from, dep);
    }
}

// BFS on reverse adjacency starting from `changed`.
// Every reachable node (except `changed` itself) depends on `changed`
// and therefore must be rebuilt.
std::vector<DependencyGraph::NodeId>
DependencyGraph::getAffected(const NodeId& changed) const {
    if (!hasNode(changed)) return {};

    std::vector<NodeId> affected;
    std::unordered_set<NodeId> visited;
    std::queue<NodeId> q;

    q.push(changed);
    visited.insert(changed);

    while (!q.empty()) {
        NodeId curr = q.front();
        q.pop();

        if (curr != changed) affected.push_back(curr);

        auto it = rev_adj_.find(curr);
        if (it != rev_adj_.end()) {
            for (const NodeId& up : it->second) {
                if (!visited.count(up)) {
                    visited.insert(up);
                    q.push(up);
                }
            }
        }
    }
    return affected;
}

bool DependencyGraph::hasCycle(std::vector<NodeId>& cycle_path) const {
    // 3-color DFS: 0=white (unvisited), 1=gray (on current stack), 2=black (done)
    std::unordered_map<NodeId, int> color;
    std::vector<NodeId> path;   // current DFS call stack (for cycle extraction)

    for (const auto& n : nodes_) color[n] = 0;

    for (const auto& n : nodes_) {
        if (color[n] == 0) {
            if (dfsCycle(n, color, path, cycle_path)) return true;
        }
    }
    return false;
}

bool DependencyGraph::dfsCycle(const NodeId& node,
                                std::unordered_map<NodeId, int>& color,
                                std::vector<NodeId>& path,
                                std::vector<NodeId>& cycle_path) const {
    color[node] = 1;   // mark gray: currently on DFS stack
    path.push_back(node);

    auto it = adj_.find(node);
    if (it != adj_.end()) {
        for (const NodeId& nbr : it->second) {
            if (color.at(nbr) == 0) {
                // White: unexplored — recurse
                if (dfsCycle(nbr, color, path, cycle_path)) return true;
            } else if (color.at(nbr) == 1) {
                // Gray: back edge to an ancestor → cycle found.
                // Extract the cycle segment from `path`.
                for (std::size_t i = 0; i < path.size(); ++i) {
                    if (path[i] == nbr) {
                        cycle_path.assign(path.begin() + i, path.end());
                        cycle_path.push_back(nbr);  // close the loop
                        return true;
                    }
                }
            }
            // Black: fully explored subtree, no cycle through here
        }
    }

    path.pop_back();
    color[node] = 2;  // mark black: fully explored
    return false;
}

bool DependencyGraph::hasNode(const NodeId& id) const {
    return nodes_.count(id) > 0;
}

std::size_t DependencyGraph::edgeCount() const {
    std::size_t n = 0;
    for (const auto& [_, vs] : adj_) n += vs.size();
    return n;
}

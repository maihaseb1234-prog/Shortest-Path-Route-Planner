#include "graph.h"
#include <algorithm>

int Graph::addNode(const std::string& name, double x, double y) {
    Node n;
    n.name = name;
    n.x = x;
    n.y = y;
    return addPlace(n);
}

int Graph::addPlace(const Node& n) {
    nodes.push_back(n);
    adj.emplace_back();
    return (int)nodes.size() - 1;
}

void Graph::addEdge(int u, int v, double w, bool bidirectional) {
    adj[u].push_back({v, w});
    if (bidirectional)
        adj[v].push_back({u, w});
}

void Graph::removeEdge(int u, int v) {
    auto rm = [&](int a, int b) {
        adj[a].erase(
            std::remove_if(adj[a].begin(), adj[a].end(),
                           [&](const Edge& e) { return e.to == b; }),
            adj[a].end());
    };
    rm(u, v);
    rm(v, u);
}

bool Graph::hasEdge(int u, int v) const {
    return edgeWeight(u, v) >= 0;
}

double Graph::edgeWeight(int u, int v) const {
    for (const Edge& e : adj[u])
        if (e.to == v) return e.weight;
    return -1;
}

bool Graph::isClosed(int u, int v) const {
    for (const Edge& e : adj[u])
        if (e.to == v) return e.closed;
    return false;
}

void Graph::setClosed(int u, int v, bool closed) {
    for (Edge& e : adj[u])
        if (e.to == v) e.closed = closed;
    for (Edge& e : adj[v])
        if (e.to == u) e.closed = closed;
}
#pragma once
#include <vector>
#include <string>

struct Edge {
    int to;
    double weight;          // المسافة بالكيلومتر
    bool closed = false;    // الطريق مقفول مؤقتًا
};

struct Node {
    std::string name;
    double x = 0, y = 0;          // مكانه على الشاشة
    std::string nameAr;
    std::string governorate;
    std::string type;             // capital / city / landmark
    double lat = 0, lon = 0;      // الإحداثيات الحقيقية
};

class Graph {
public:
    int addNode(const std::string& name, double x, double y);
    int addPlace(const Node& n);
    void addEdge(int u, int v, double w, bool bidirectional = true);
    void removeEdge(int u, int v);
    bool hasEdge(int u, int v) const;
    double edgeWeight(int u, int v) const;   // -1 لو مفيش طريق

    bool isClosed(int u, int v) const;
    void setClosed(int u, int v, bool closed);

    int size() const { return (int)nodes.size(); }
    const std::vector<Edge>& neighbors(int u) const { return adj[u]; }
    const Node& node(int i) const { return nodes[i]; }

private:
    std::vector<Node> nodes;
    std::vector<std::vector<Edge>> adj;
};
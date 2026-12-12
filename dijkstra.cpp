#include "dijkstra.h"
#include <queue>
#include <limits>
#include <algorithm>
#include <cmath>

double speedKmh(double km)
{
    if (km < 25) return 45;    // طرق قصيرة داخل المدن
    if (km < 80) return 65;    // طرق رئيسية
    return 85;                 // طرق سريعة
}

double edgeCost(double km, CostMode mode)
{
    if (mode == CostMode::Time)
        return km / speedKmh(km) * 60.0;   // دقايق
    return km;                              // كيلومتر
}

// المسافة المستقيمة بين مكانين بالكيلومتر (Haversine)
static double haversineKm(const Node& a, const Node& b)
{
    const double PI_ = 3.14159265358979323846;
    const double R = 6371.0, rad = PI_ / 180.0;
    double dLat = (b.lat - a.lat) * rad;
    double dLon = (b.lon - a.lon) * rad;
    double h = std::sin(dLat / 2) * std::sin(dLat / 2) +
               std::cos(a.lat * rad) * std::cos(b.lat * rad) *
                   std::sin(dLon / 2) * std::sin(dLon / 2);
    return 2 * R * std::asin(std::sqrt(h));
}

// نبني المسار من الـ parent ونحسب المسافة والوقت والوقود
static void finishPath(const Graph& g, const std::vector<int>& parent,
                       int dst, double cost, PathResult& res)
{
    res.cost = cost;
    for (int v = dst; v != -1; v = parent[v])
        res.path.push_back(v);
    std::reverse(res.path.begin(), res.path.end());

    for (size_t i = 0; i + 1 < res.path.size(); i++) {
        double w = g.edgeWeight(res.path[i], res.path[i + 1]);
        res.km += w;
        res.minutes += w / speedKmh(w) * 60.0;
        res.liters += w * 0.08;                     // 8 لتر لكل 100 كم
    }
}

// ================= Dijkstra =================
PathResult dijkstra(const Graph& g, int src, int dst, CostMode mode)
{
    const double INF = std::numeric_limits<double>::infinity();
    int n = g.size();

    std::vector<double> dist(n, INF);
    std::vector<int> parent(n, -1);

    using P = std::pair<double, int>;
    std::priority_queue<P, std::vector<P>, std::greater<P>> pq;  // Min-Heap

    PathResult res;
    dist[src] = 0;
    pq.push({0, src});

    while (!pq.empty()) {
        auto [d, u] = pq.top();
        pq.pop();

        if (d > dist[u]) continue;
        res.visitOrder.push_back(u);
        if (u == dst) break;

        for (const Edge& e : g.neighbors(u)) {
            if (e.closed) continue;                 // الطريق المقفول بيتتجاهل
            double c = edgeCost(e.weight, mode);
            if (dist[u] + c < dist[e.to]) {
                dist[e.to] = dist[u] + c;
                parent[e.to] = u;
                pq.push({dist[e.to], e.to});
            }
        }
    }

    if (dist[dst] == INF) return res;
    finishPath(g, parent, dst, dist[dst], res);
    return res;
}

// ================= A* =================
PathResult astar(const Graph& g, int src, int dst, CostMode mode)
{
    const double INF = std::numeric_limits<double>::infinity();
    int n = g.size();

    std::vector<double> dist(n, INF);
    std::vector<int> parent(n, -1);

    // التقدير: المسافة المستقيمة للهدف (أقل من أو تساوي المسافة الحقيقية)
    // وفي نمط الوقت: بنقسمها على أعلى سرعة (85 كم/س)
    std::vector<double> hv(n);
    for (int u = 0; u < n; u++) {
        double km = haversineKm(g.node(u), g.node(dst));
        hv[u] = (mode == CostMode::Time) ? km / 85.0 * 60.0 : km;
    }
    auto h = [&](int u) { return hv[u]; };

    using P = std::pair<double, int>;
    std::priority_queue<P, std::vector<P>, std::greater<P>> pq;

    PathResult res;
    dist[src] = 0;
    pq.push({h(src), src});

    while (!pq.empty()) {
        auto [f, u] = pq.top();
        pq.pop();

        if (f > dist[u] + h(u) + 1e-9) continue;    // نسخة قديمة
        res.visitOrder.push_back(u);
        if (u == dst) break;

        for (const Edge& e : g.neighbors(u)) {
            if (e.closed) continue;
            double c = edgeCost(e.weight, mode);
            if (dist[u] + c < dist[e.to]) {
                dist[e.to] = dist[u] + c;
                parent[e.to] = u;
                pq.push({dist[e.to] + h(e.to), e.to});
            }
        }
    }

    if (dist[dst] == INF) return res;
    finishPath(g, parent, dst, dist[dst], res);
    return res;
}

// ================= Bellman-Ford =================
PathResult bellmanFord(const Graph& g, int src, int dst, CostMode mode)
{
    const double INF = std::numeric_limits<double>::infinity();
    int n = g.size();

    std::vector<double> dist(n, INF);
    std::vector<int> parent(n, -1);
    dist[src] = 0;

    PathResult res;
    for (int round = 0; round < n - 1; round++) {
        bool changed = false;
        for (int u = 0; u < n; u++) {
            if (dist[u] == INF) continue;
            for (const Edge& e : g.neighbors(u)) {
                if (e.closed) continue;
                res.edgeChecks++;
                double c = edgeCost(e.weight, mode);
                if (dist[u] + c < dist[e.to] - 1e-12) {
                    dist[e.to] = dist[u] + c;
                    parent[e.to] = u;
                    changed = true;
                }
            }
        }
        res.rounds = round + 1;
        if (!changed) break;                        // خلاص مفيش تحسين
    }

    if (dist[dst] == INF) return res;
    finishPath(g, parent, dst, dist[dst], res);
    return res;
}
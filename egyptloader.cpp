#include "egyptloader.h"
#include <QFile>
#include <QTextStream>
#include <QStringList>
#include <algorithm>
#include <numeric>
#include <cmath>
#include <limits>

static const double PI = 3.14159265358979323846;
static const double ROAD_FACTOR = 1.3;   // الطريق الفعلي أطول من الخط المستقيم

// معادلة Haversine: المسافة بالكيلومتر بين نقطتين على الكرة الأرضية
static double haversineKm(double lat1, double lon1, double lat2, double lon2) {
    const double R = 6371.0, rad = PI / 180.0;
    double dLat = (lat2 - lat1) * rad;
    double dLon = (lon2 - lon1) * rad;
    double a = std::sin(dLat / 2) * std::sin(dLat / 2) +
               std::cos(lat1 * rad) * std::cos(lat2 * rad) *
                   std::sin(dLon / 2) * std::sin(dLon / 2);
    return 2 * R * std::asin(std::sqrt(a));
}

static int findRoot(std::vector<int>& p, int x) {
    while (p[x] != x) {
        p[x] = p[p[x]];
        x = p[x];
    }
    return x;
}

bool loadEgyptGraph(Graph& g, const QString& path, int k)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    QTextStream in(&file);
    in.readLine();  // نتخطى سطر العناوين

    std::vector<Node> places;
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;
        QStringList f = line.split(',');
        if (f.size() < 6) continue;

        Node n;
        n.name        = f[0].trimmed().toStdString();
        n.nameAr      = f[1].trimmed().toStdString();
        n.governorate = f[2].trimmed().toStdString();
        n.type        = f[3].trimmed().toStdString();
        n.lat         = f[4].toDouble();
        n.lon         = f[5].toDouble();
        places.push_back(n);
    }
    if (places.empty()) return false;

    // ===== تحويل الإحداثيات لمكان على الشاشة =====
    double minLon = 1e9, maxLat = -1e9;
    for (const Node& n : places) {
        minLon = std::min(minLon, n.lon);
        maxLat = std::max(maxLat, n.lat);
    }
    const double K = 100.0;                         // بكسل لكل درجة
    const double cosLat = std::cos(27.0 * PI / 180.0);
    for (Node& n : places) {
        n.x = (n.lon - minLon) * cosLat * K;
        n.y = (maxLat - n.lat) * K;
        g.addPlace(n);
    }

    int n = g.size();

    // ===== نوصل كل مكان بأقرب k جيران =====
    // ===== نوصل الأماكن بطريقة Gabriel Graph =====
    // الطريق بين i و j بيتعمل بس لو مفيش مكان تالت m جوه الدايرة اللي قطرها ij
    (void)k;
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            double dx = g.node(i).x - g.node(j).x;
            double dy = g.node(i).y - g.node(j).y;
            double dij2 = dx * dx + dy * dy;

            bool ok = true;
            for (int m = 0; m < n && ok; m++) {
                if (m == i || m == j) continue;
                double ax = g.node(i).x - g.node(m).x;
                double ay = g.node(i).y - g.node(m).y;
                double bx = g.node(j).x - g.node(m).x;
                double by = g.node(j).y - g.node(m).y;
                if (ax * ax + ay * ay + bx * bx + by * by < dij2)
                    ok = false;          // m جوه الدايرة، فنلغي الطريق
            }
            if (ok) {
                double km = haversineKm(g.node(i).lat, g.node(i).lon,
                                        g.node(j).lat, g.node(j).lon);
                g.addEdge(i, j, std::max(1.0, std::round(km * ROAD_FACTOR)));
            }
        }
    }

    // ===== نتأكد إن الجراف كله متوصل (مفيش جزر معزولة) =====
    std::vector<int> parent(n);
    std::iota(parent.begin(), parent.end(), 0);
    for (int u = 0; u < n; u++)
        for (const Edge& e : g.neighbors(u))
            parent[findRoot(parent, u)] = findRoot(parent, e.to);

    while (true) {
        double best = std::numeric_limits<double>::infinity();
        int bi = -1, bj = -1;
        for (int i = 0; i < n; i++) {
            for (int j = i + 1; j < n; j++) {
                if (findRoot(parent, i) == findRoot(parent, j)) continue;
                double dist = haversineKm(g.node(i).lat, g.node(i).lon,
                                          g.node(j).lat, g.node(j).lon);
                if (dist < best) { best = dist; bi = i; bj = j; }
            }
        }
        if (bi < 0) break;
        g.addEdge(bi, bj, std::max(1.0, std::round(best * ROAD_FACTOR)));
        parent[findRoot(parent, bi)] = findRoot(parent, bj);
    }
    return true;
}
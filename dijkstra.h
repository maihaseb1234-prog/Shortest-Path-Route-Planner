#pragma once
#include "graph.h"
#include <vector>

// الهدف من الحساب: أقصر مسافة أو أسرع وقت
enum class CostMode { Distance, Time };

// سرعة تقريبية (كم/س) حسب طول الطريق: الطرق الطويلة أسرع
double speedKmh(double km);

// تكلفة طريق واحد حسب النمط (كم أو دقايق)
double edgeCost(double km, CostMode mode);

struct PathResult {
    std::vector<int> path;        // المسار من المصدر للوجهة
    double cost = -1;             // التكلفة حسب النمط (-1 يعني مفيش طريق)
    double km = 0;                // المسافة الكلية
    double minutes = 0;           // الوقت الكلي بالدقايق
    double liters = 0;            // الوقود التقريبي باللتر
    std::vector<int> visitOrder;  // ترتيب زيارة العقد (للأنيميشن)
    long edgeChecks = 0;          // عدد فحوصات الطرق (Bellman-Ford)
    int rounds = 0;               // عدد الجولات (Bellman-Ford)
};

PathResult dijkstra(const Graph& g, int src, int dst,
                    CostMode mode = CostMode::Distance);

// A*: زي Dijkstra + تقدير المسافة المستقيمة للهدف
PathResult astar(const Graph& g, int src, int dst,
                 CostMode mode = CostMode::Distance);

// Bellman-Ford: بتراجع كل الطرق جولة ورا جولة
PathResult bellmanFord(const Graph& g, int src, int dst,
                       CostMode mode = CostMode::Distance);
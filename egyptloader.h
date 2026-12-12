#pragma once
#include "graph.h"
#include <QString>

// تقرأ ملف الأماكن، تبني الجراف، وتوصل كل مكان بأقرب k جيران
bool loadEgyptGraph(Graph& g, const QString& path, int k = 3);
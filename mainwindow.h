#pragma once
#include <QMainWindow>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QGraphicsTextItem>
#include <QComboBox>
#include <QPushButton>
#include <QTextEdit>
#include <QTimer>
#include <QPoint>
#include <QPixmap>
#include <QCheckBox>
#include <vector>
#include "graph.h"
#include "dijkstra.h"

class QResizeEvent;
class QEvent;
class QGraphicsEllipseItem;
class QGraphicsSimpleTextItem;

struct LabelInfo {
    QGraphicsTextItem *item = nullptr;
    int priority = 0;   // الأعلى = الأهم
};
struct EdgeLabel {
    QGraphicsTextItem *item = nullptr;
    QPointF mid;
    double len = 0;     // طول الطريق على الخريطة (وحدات الرسم)
};
// وضع التعامل مع الخريطة
enum class Mode { Normal, AddRoad, DeleteRoad, CloseRoad, AddPlace };

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void onFindPath();
    void onAnimStep();
    void onCompare();
    void onBenchmark();
    void onSelfTest();
    void onCarStep();
    void startCar();

private:
    void drawMap();
    void updateLabels();
    void updateExtraLabels();
    void applyVisibility();
    void applyTheme();
    void setMode(Mode m);
    void handleMapClick(const QPoint &pos);
    void refreshCombos();
    void buildRegions();
    void saveMap();
    void loadMap();
    QGraphicsEllipseItem *addDot(int idx, const QColor &color, qreal z);
    void highlightLabel(int idx);

    Graph graph;
    QGraphicsScene *scene = nullptr;
    QGraphicsView *view = nullptr;
    QComboBox *srcBox = nullptr;
    QComboBox *dstBox = nullptr;
    QComboBox *costBox = nullptr;
    QPushButton *findBtn = nullptr;
    QPushButton *compareBtn = nullptr;
    QPushButton *benchBtn = nullptr;
    QPushButton *resetBtn = nullptr;
    QPushButton *testBtn = nullptr;

    // تقسيم المحافظات (Voronoi)
    std::vector<int> regionMap;        // رقم المحافظة لكل خلية (-1 = خارج مصر)
    int regW = 0, regH = 0;
    double regX0 = 0, regY0 = 0;
    std::vector<QString> govNames;
    std::vector<QPointF> govCenters;
    std::vector<long> govArea;
    std::vector<QGraphicsTextItem *> govLabels;
    std::vector<EdgeLabel> edgeLabels;
    QPixmap regionPix;
    QGraphicsPixmapItem *regionItem = nullptr;
    QCheckBox *govChk = nullptr;
    QCheckBox *roadChk = nullptr;
    bool showGov = true;
    bool showRoads = true;
    bool regionPixDark = true;
    QTimer *carTimer = nullptr;
    QGraphicsSimpleTextItem *carItem = nullptr;
    std::vector<QPointF> carPts;
    std::vector<double> carCum;
    int carFrame = 0;
    QPushButton *addRoadBtn = nullptr;
    QPushButton *delRoadBtn = nullptr;
    QPushButton *closeRoadBtn = nullptr;
    QPushButton *addPlaceBtn = nullptr;
    QPushButton *saveBtn = nullptr;
    QPushButton *loadBtn = nullptr;
    QPushButton *themeBtn = nullptr;
    QTextEdit *output = nullptr;

    std::vector<LabelInfo> labels;   // اسم لكل مكان

    QTimer *timer = nullptr;
    PathResult currentResult;
    CostMode currentMode = CostMode::Distance;
    int animPhase = 0;   // 0 = استكشاف، 1 = رسم المسار
    int animIndex = 0;
    bool userZoomed = false;
    bool darkMode = true;

    bool panning = false;
    bool moved = false;
    QPoint lastPan;
    QPoint pressPos;

    Mode mode = Mode::Normal;
    int firstSel = -1;   // أول مدينة اتختارت

    // معاملات تحويل الإحداثيات لمكان على الشاشة
    double projMinLon = 0;
    double projMaxLat = 0;
};
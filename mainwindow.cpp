#include "mainwindow.h"
#include "egyptloader.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QCompleter>
#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QFile>
#include <QTextStream>
#include <QStringList>
#include <QInputDialog>
#include <QFileDialog>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QGraphicsEllipseItem>
#include <QGraphicsLineItem>
#include <QGraphicsTextItem>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QMouseEvent>
#include <QScrollBar>
#include <QEvent>
#include <algorithm>
#include <numeric>
#include <cmath>
#include <chrono>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsPixmapItem>
#include <QImage>
#include <QCheckBox>
#include <map>
#include <QPolygonF>
#include <QPainterPath>
#include <QGraphicsPolygonItem>
#include <QGraphicsPathItem>
#include <utility>
static const double REG_CELL = 1.5;   // حجم خلية تقسيم المحافظات (وحدات الرسم)
// ================= الألوان =================
struct Palette {
    QColor mapBg, road, dotBorder;
    QColor landmarkDot, landmarkText;
    QColor capitalDot, capitalText;
    QColor cityDot, cityText;
    QColor path, pathText;
    QColor closed;
};

static Palette makePalette(bool dark)
{
    Palette p;
    p.closed = QColor("#e74c3c");
    if (dark) {
        p.mapBg        = QColor("#141824");
        p.road         = QColor("#3a4260");
        p.dotBorder    = QColor("#141824");
        p.landmarkDot  = QColor("#c77dff");
        p.landmarkText = QColor("#d7a8ff");
        p.capitalDot   = QColor("#4da3ff");
        p.capitalText  = QColor("#e6e9ef");
        p.cityDot      = QColor("#8a93a8");
        p.cityText     = QColor("#9aa3b8");
        p.path         = QColor("#2ecc71");
        p.pathText     = QColor("#2ecc71");
    } else {
        p.mapBg        = QColor("#f4f6f8");
        p.road         = QColor("#b8c2cc");
        p.dotBorder    = QColor("#ffffff");
        p.landmarkDot  = QColor("#8e44ad");
        p.landmarkText = QColor("#8e44ad");
        p.capitalDot   = QColor("#2980b9");
        p.capitalText  = QColor("#2c3e50");
        p.cityDot      = QColor("#7f8c8d");
        p.cityText     = QColor("#566573");
        p.path         = QColor("#27ae60");
        p.pathText     = QColor("#1e8449");
    }
    return p;
}

static QString makeStyle(bool dark)
{
    QString bg          = dark ? "#1b1f2e" : "#eef1f5";
    QString panel       = dark ? "#262c40" : "#ffffff";
    QString border      = dark ? "#3b4260" : "#d0d7de";
    QString text        = dark ? "#e6e9ef" : "#2c3e50";
    QString accent      = dark ? "#3d5afe" : "#2980b9";
    QString accentHover = dark ? "#5470ff" : "#3498db";
    QString disabled    = dark ? "#3b4260" : "#b8c2cc";
    QString titleColor  = dark ? "#7c9cff" : "#2980b9";

    return QString(
               "QMainWindow, QWidget#central { background: %1; }"
               "QLabel { color: %4; background: transparent; }"
               "QCheckBox { color: %4; background: transparent; padding: 3px; }"
               "QLabel#title { font-size: 20px; font-weight: bold; color: %8; }"
               "QComboBox, QTextEdit { background: %2; color: %4; border: 1px solid %3;"
               "  border-radius: 6px; padding: 6px; }"
               "QComboBox QAbstractItemView { background: %2; color: %4;"
               "  selection-background-color: %5; }"
               "QPushButton { background: %5; color: white; border: none;"
               "  border-radius: 8px; padding: 10px; font-weight: bold; }"
               "QPushButton:hover { background: %6; }"
               "QPushButton:disabled { background: %7; color: #8a90a6; }"
               "QPushButton#themeBtn, QPushButton#toolBtn { background: transparent;"
               "  color: %4; border: 1px solid %3; }"
               "QPushButton#themeBtn:hover, QPushButton#toolBtn:hover { background: %2; }"
               "QPushButton#toolBtn:checked { background: #e67e22; color: white;"
               "  border: 1px solid #e67e22; }"
               "QGraphicsView { border: 1px solid %3; border-radius: 8px; }"
               ).arg(bg, panel, border, text, accent, accentHover, disabled, titleColor);
}

// حجم النقطة بالبكسل (ثابت مهما كبّرنا)
static double radiusOf(const Node &n)
{
    if (n.type == "landmark") return 6.5;
    if (n.type == "capital")  return 5.5;
    return 3.5;
}

// قلم سُمكه ثابت على الشاشة مهما كبّرنا
static QPen cosmeticPen(const QColor &c, double w, Qt::PenStyle style = Qt::SolidLine)
{
    QPen p(c, w);
    p.setCosmetic(true);
    p.setStyle(style);
    return p;
}

// المسافة بالكيلومتر بين نقطتين (Haversine) × معامل الطرق
static double roadKm(const Node &a, const Node &b)
{
    const double PI_ = 3.14159265358979323846;
    const double R = 6371.0, rad = PI_ / 180.0;
    double dLat = (b.lat - a.lat) * rad;
    double dLon = (b.lon - a.lon) * rad;
    double h = std::sin(dLat / 2) * std::sin(dLat / 2) +
               std::cos(a.lat * rad) * std::cos(b.lat * rad) *
                   std::sin(dLon / 2) * std::sin(dLon / 2);
    double km = 2 * R * std::asin(std::sqrt(h));
    return std::max(1.0, std::round(km * 1.3));
}

// تحويل الإحداثيات <-> مكان على الشاشة (نفس معادلة egyptloader)
static const double PROJ_K = 100.0;
static double projCosLat()
{
    return std::cos(27.0 * 3.14159265358979323846 / 180.0);
}

// النص اللي بيظهر في القوائم
static QString placeText(const Node &n)
{
    return QString::fromStdString(n.name) + " (" +
           QString::fromStdString(n.nameAr) + ")";
}
// حدود مصر المبسطة (lat, lon) بترتيب دوراني
static const std::vector<std::pair<double, double>> &egyptOutline()
{
    static const std::vector<std::pair<double, double>> pts = {
        {31.57, 25.15}, {31.60, 25.98}, {31.35, 27.24}, {30.83, 28.95},
        {31.20, 29.90}, {31.47, 30.40}, {31.55, 31.00}, {31.52, 31.80},
        {31.27, 32.30}, {31.13, 33.80}, {31.28, 34.24}, {29.50, 34.90},
        {29.00, 34.67}, {28.50, 34.50}, {27.85, 34.30}, {27.73, 34.25},
        {28.24, 33.62}, {29.05, 33.10}, {29.60, 32.70}, {29.95, 32.55},
        {29.60, 32.35}, {29.10, 32.65}, {28.36, 33.08}, {27.26, 33.81},
        {26.73, 33.94}, {25.07, 34.89}, {23.90, 35.78}, {22.00, 36.90},
        {22.00, 25.00}
    };
    return pts;
}

// نهر النيل المبسط: الفرع الرئيسي + فرع رشيد + فرع دمياط
static const std::vector<std::vector<std::pair<double, double>>> &nileLines()
{
    static const std::vector<std::vector<std::pair<double, double>>> lines = {
        {{24.09, 32.90}, {24.98, 32.87}, {25.29, 32.56}, {25.69, 32.64},
         {26.05, 32.24}, {26.56, 31.69}, {27.18, 31.18}, {27.73, 30.84},
         {28.11, 30.75}, {29.07, 31.10}, {30.04, 31.24}},
        {{30.04, 31.24}, {30.82, 30.81}, {31.40, 30.42}},
        {{30.04, 31.24}, {31.04, 31.38}, {31.42, 31.81}}
    };
    return lines;
}
MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("Egypt Shortest Path & Route Planner");
    resize(1200, 800);

    // ===== بناء الواجهة =====
    QWidget *central = new QWidget(this);
    central->setObjectName("central");
    setCentralWidget(central);
    QHBoxLayout *mainLayout = new QHBoxLayout(central);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(12);

    scene = new QGraphicsScene(this);
    view = new QGraphicsView(scene);
    view->setRenderHint(QPainter::Antialiasing);
    view->setDragMode(QGraphicsView::NoDrag);
    view->viewport()->setCursor(Qt::OpenHandCursor);
    view->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    view->viewport()->installEventFilter(this);
    mainLayout->addWidget(view, 3);

    QVBoxLayout *panel = new QVBoxLayout();
    panel->setSpacing(8);

    QLabel *title = new QLabel("Egypt Route Planner");
    title->setObjectName("title");
    panel->addWidget(title);

    panel->addWidget(new QLabel("From:"));
    srcBox = new QComboBox();
    panel->addWidget(srcBox);
    panel->addWidget(new QLabel("To:"));
    dstBox = new QComboBox();
    panel->addWidget(dstBox);

    panel->addWidget(new QLabel("Optimize for:"));
    costBox = new QComboBox();
    costBox->addItem("Shortest distance");
    costBox->addItem("Fastest time");
    panel->addWidget(costBox);

    findBtn = new QPushButton("Find Shortest Path");
    panel->addWidget(findBtn);
    compareBtn = new QPushButton("Compare Algorithms");
    compareBtn->setObjectName("toolBtn");
    panel->addWidget(compareBtn);
    benchBtn = new QPushButton("Benchmark (large map)");
    benchBtn->setObjectName("toolBtn");
    panel->addWidget(benchBtn);
    resetBtn = new QPushButton("Reset View");
    resetBtn->setObjectName("toolBtn");
    panel->addWidget(resetBtn);

    govChk = new QCheckBox("Show governorates");
    govChk->setChecked(true);
    panel->addWidget(govChk);

    roadChk = new QCheckBox("Show roads");
    roadChk->setChecked(true);
    panel->addWidget(roadChk);

    testBtn = new QPushButton("Run Self-Test");
    testBtn->setObjectName("toolBtn");
    panel->addWidget(testBtn);

    // أزرار التحكم في الطرق والأماكن
    QHBoxLayout *toolRow1 = new QHBoxLayout();
    addRoadBtn = new QPushButton("Add Road");
    addRoadBtn->setObjectName("toolBtn");
    addRoadBtn->setCheckable(true);
    delRoadBtn = new QPushButton("Delete Road");
    delRoadBtn->setObjectName("toolBtn");
    delRoadBtn->setCheckable(true);
    toolRow1->addWidget(addRoadBtn);
    toolRow1->addWidget(delRoadBtn);
    panel->addLayout(toolRow1);

    QHBoxLayout *toolRow2 = new QHBoxLayout();
    closeRoadBtn = new QPushButton("Close Road");
    closeRoadBtn->setObjectName("toolBtn");
    closeRoadBtn->setCheckable(true);
    addPlaceBtn = new QPushButton("Add Place");
    addPlaceBtn->setObjectName("toolBtn");
    addPlaceBtn->setCheckable(true);
    toolRow2->addWidget(closeRoadBtn);
    toolRow2->addWidget(addPlaceBtn);
    panel->addLayout(toolRow2);

    // حفظ وتحميل
    QHBoxLayout *fileRow = new QHBoxLayout();
    saveBtn = new QPushButton("Save Map");
    saveBtn->setObjectName("toolBtn");
    loadBtn = new QPushButton("Load Map");
    loadBtn->setObjectName("toolBtn");
    fileRow->addWidget(saveBtn);
    fileRow->addWidget(loadBtn);
    panel->addLayout(fileRow);

    themeBtn = new QPushButton("Switch Light / Dark");
    themeBtn->setObjectName("themeBtn");
    panel->addWidget(themeBtn);

    output = new QTextEdit();
    output->setReadOnly(true);
    panel->addWidget(output);
    mainLayout->addLayout(panel, 1);

    applyTheme();   // الثيم الغامق افتراضيًا

    // ===== تحميل بيانات مصر =====
    QString dataPath = ":/egypt_places.csv";
    if (!QFile::exists(dataPath))
        dataPath = QCoreApplication::applicationDirPath() + "/egypt_places.csv";

    if (!loadEgyptGraph(graph, dataPath, 3)) {
        output->setText(QString("Failed to load data.\nTried: %1\nExists: %2")
                            .arg(dataPath)
                            .arg(QFile::exists(dataPath) ? "YES" : "NO"));
        return;
    }

    // معاملات التحويل (نفس اللي استخدمها الـ loader)
    projMinLon = 1e9;
    projMaxLat = -1e9;
    for (int i = 0; i < graph.size(); i++) {
        projMinLon = std::min(projMinLon, graph.node(i).lon);
        projMaxLat = std::max(projMaxLat, graph.node(i).lat);
    }

    // ===== القوائم (قابلة للكتابة والبحث) =====
    for (QComboBox *b : {srcBox, dstBox}) {
        b->setEditable(true);
        b->setInsertPolicy(QComboBox::NoInsert);
        b->completer()->setCompletionMode(QCompleter::PopupCompletion);
        b->completer()->setFilterMode(Qt::MatchContains);
        b->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    }
    refreshCombos();
    buildRegions();

    drawMap();

    timer = new QTimer(this);
    carTimer = new QTimer(this);
    connect(carTimer, &QTimer::timeout, this, &MainWindow::onCarStep);
    connect(timer, &QTimer::timeout, this, &MainWindow::onAnimStep);
    connect(findBtn, &QPushButton::clicked, this, &MainWindow::onFindPath);
    connect(compareBtn, &QPushButton::clicked, this, &MainWindow::onCompare);
    connect(benchBtn, &QPushButton::clicked, this, &MainWindow::onBenchmark);
    connect(testBtn, &QPushButton::clicked, this, &MainWindow::onSelfTest);
    connect(govChk, &QCheckBox::toggled, this, [this](bool on) {
        showGov = on;
        applyVisibility();
    });
    connect(roadChk, &QCheckBox::toggled, this, [this](bool on) {
        showRoads = on;
        applyVisibility();
    });
    connect(resetBtn, &QPushButton::clicked, this, [this]() {
        userZoomed = false;
        view->resetTransform();
        view->fitInView(scene->sceneRect(), Qt::KeepAspectRatio);
        updateLabels();
    });
    connect(addRoadBtn, &QPushButton::clicked, this, [this]() {
        setMode(addRoadBtn->isChecked() ? Mode::AddRoad : Mode::Normal);
    });
    connect(delRoadBtn, &QPushButton::clicked, this, [this]() {
        setMode(delRoadBtn->isChecked() ? Mode::DeleteRoad : Mode::Normal);
    });
    connect(closeRoadBtn, &QPushButton::clicked, this, [this]() {
        setMode(closeRoadBtn->isChecked() ? Mode::CloseRoad : Mode::Normal);
    });
    connect(addPlaceBtn, &QPushButton::clicked, this, [this]() {
        setMode(addPlaceBtn->isChecked() ? Mode::AddPlace : Mode::Normal);
    });
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::saveMap);
    connect(loadBtn, &QPushButton::clicked, this, &MainWindow::loadMap);
    connect(themeBtn, &QPushButton::clicked, this, [this]() {
        timer->stop();
        findBtn->setEnabled(true);
        darkMode = !darkMode;
        applyTheme();
    });
}

// ملء القوائم من الجراف الحالي
void MainWindow::refreshCombos()
{
    srcBox->clear();
    dstBox->clear();
    for (int i = 0; i < graph.size(); i++) {
        QString t = placeText(graph.node(i));
        srcBox->addItem(t);
        dstBox->addItem(t);
    }
    if (graph.size() == 0) return;

    srcBox->setCurrentIndex(0);
    dstBox->setCurrentIndex(std::min(1, graph.size() - 1));

    // القيم الافتراضية: من جامعة الابتكار إلى الإسكندرية (لو موجودين)
    for (int i = 0; i < graph.size(); i++) {
        if (graph.node(i).name == "Innovation University") srcBox->setCurrentIndex(i);
        if (graph.node(i).name == "Alexandria")            dstBox->setCurrentIndex(i);
    }
}

void MainWindow::applyTheme()
{
    setStyleSheet(makeStyle(darkMode));
    scene->setBackgroundBrush(makePalette(darkMode).mapBg);
    if (graph.size() > 0)
        drawMap();
}

void MainWindow::setMode(Mode m)
{
    mode = m;
    firstSel = -1;
    addRoadBtn->setChecked(m == Mode::AddRoad);
    delRoadBtn->setChecked(m == Mode::DeleteRoad);
    closeRoadBtn->setChecked(m == Mode::CloseRoad);
    addPlaceBtn->setChecked(m == Mode::AddPlace);
    view->viewport()->setCursor(m == Mode::Normal ? Qt::OpenHandCursor
                                                  : Qt::CrossCursor);

    if (m == Mode::AddRoad)
        output->setText("Add Road mode:\nClick the first city, then the second city.");
    else if (m == Mode::DeleteRoad)
        output->setText("Delete Road mode:\nClick the first city, then the second city.\n(The road is removed for good.)");
    else if (m == Mode::CloseRoad)
        output->setText("Close Road mode:\nClick the first city, then the second city.\nClicking a closed road again re-opens it.");
    else if (m == Mode::AddPlace)
        output->setText("Add Place mode:\nClick on an empty spot on the map where the new place should be.");
    else
        output->setText("");

    if (graph.size() > 0)
        drawMap();
}

// كليك على الخريطة في وضع إضافة/حذف/قفل طريق أو إضافة مكان
void MainWindow::handleMapClick(const QPoint &pos)
{
    if (mode == Mode::Normal || graph.size() == 0) return;
    if (timer && timer->isActive()) return;   // مش وقت الأنيميشن

    // أقرب مدينة للكليك (في حدود 14 بكسل)
    int hit = -1;
    double best = 14.0 * 14.0;
    for (int i = 0; i < graph.size(); i++) {
        QPointF p = view->mapFromScene(QPointF(graph.node(i).x, graph.node(i).y));
        double dx = p.x() - pos.x();
        double dy = p.y() - pos.y();
        double d2 = dx * dx + dy * dy;
        if (d2 < best) { best = d2; hit = i; }
    }

    // ===== إضافة مكان جديد =====
    if (mode == Mode::AddPlace) {
        if (hit >= 0) {
            output->setText("There is already a place here.\nZoom in and click on an empty spot.");
            return;
        }
        QPointF sp = view->mapToScene(pos);

        bool ok = false;
        QString nameEn = QInputDialog::getText(this, "Add Place", "English name:",
                                               QLineEdit::Normal, "", &ok).trimmed();
        if (!ok || nameEn.isEmpty()) {
            output->setText("Add place cancelled.");
            return;
        }
        QString nameAr = QInputDialog::getText(this, "Add Place", "Arabic name (optional):",
                                               QLineEdit::Normal, "", &ok).trimmed();
        if (!ok) {
            output->setText("Add place cancelled.");
            return;
        }
        QStringList types;
        types << "city" << "capital" << "landmark";
        QString type = QInputDialog::getItem(this, "Add Place", "Type:",
                                             types, 0, false, &ok);
        if (!ok) {
            output->setText("Add place cancelled.");
            return;
        }

        nameEn.replace(QLatin1Char(','), QLatin1Char(' '));
        nameAr.replace(QLatin1Char(','), QLatin1Char(' '));
        if (nameAr.isEmpty()) nameAr = nameEn;

        Node n;
        n.name = nameEn.toStdString();
        n.nameAr = nameAr.toStdString();
        n.governorate = "Custom";
        n.type = type.toStdString();
        n.x = sp.x();
        n.y = sp.y();
        n.lon = sp.x() / (projCosLat() * PROJ_K) + projMinLon;
        n.lat = projMaxLat - sp.y() / PROJ_K;

        int idx = graph.addPlace(n);

        // نوصله بأقرب مكانين
        std::vector<std::pair<double, int>> d;
        for (int i = 0; i < idx; i++)
            d.push_back({roadKm(graph.node(i), graph.node(idx)), i});
        std::sort(d.begin(), d.end());

        QString info;
        for (int t = 0; t < 2 && t < (int)d.size(); t++) {
            graph.addEdge(idx, d[t].second, d[t].first);
            info += QString("\n%1 <-> %2 (%3 km)")
                        .arg(nameEn,
                             QString::fromStdString(graph.node(d[t].second).name))
                        .arg(d[t].first);
        }

        QString txt = placeText(graph.node(idx));
        srcBox->addItem(txt);
        dstBox->addItem(txt);

        output->setText(QString("Place added: %1\nConnected by roads:%2\n\n"
                                "You can now choose it from the From / To lists.")
                            .arg(nameEn, info));
        drawMap();
        return;
    }

    // ===== إضافة / حذف / قفل طريق =====
    if (hit < 0) {
        output->setText("No city here. Click directly on a city dot.\n(Zoom in if cities are too close.)");
        return;
    }

    // أول مدينة
    if (firstSel < 0) {
        firstSel = hit;
        drawMap();
        output->setText(QString("First city: %1\nNow click the second city.\n(Click the same city again to cancel.)")
                            .arg(QString::fromStdString(graph.node(hit).name)));
        return;
    }

    // نفس المدينة = إلغاء
    if (hit == firstSel) {
        firstSel = -1;
        drawMap();
        output->setText("Selection cancelled.");
        return;
    }

    int a = firstSel;
    int b = hit;
    firstSel = -1;
    QString na = QString::fromStdString(graph.node(a).name);
    QString nb = QString::fromStdString(graph.node(b).name);

    if (mode == Mode::AddRoad) {
        if (graph.hasEdge(a, b)) {
            output->setText(QString("A road between %1 and %2 already exists (%3 km).")
                                .arg(na, nb).arg(graph.edgeWeight(a, b)));
        } else {
            double km = roadKm(graph.node(a), graph.node(b));
            graph.addEdge(a, b, km);
            output->setText(QString("Road added:\n%1 <-> %2 (%3 km)\n\nPick another pair, or press Find Shortest Path.")
                                .arg(na, nb).arg(km));
        }
    } else if (mode == Mode::DeleteRoad) {
        if (!graph.hasEdge(a, b)) {
            output->setText(QString("There is no direct road between %1 and %2.").arg(na, nb));
        } else {
            graph.removeEdge(a, b);
            output->setText(QString("Road deleted:\n%1 <-> %2\n\nPick another pair, or press Find Shortest Path.")
                                .arg(na, nb));
        }
    } else {   // CloseRoad
        if (!graph.hasEdge(a, b)) {
            output->setText(QString("There is no direct road between %1 and %2.").arg(na, nb));
        } else {
            bool nowClosed = !graph.isClosed(a, b);
            graph.setClosed(a, b, nowClosed);
            output->setText(QString("Road %1:\n%2 <-> %3\n\nPress Find Shortest Path to see the new route.")
                                .arg(nowClosed ? "CLOSED (red dashed)" : "RE-OPENED", na, nb));
        }
    }
    drawMap();
}

// حفظ الخريطة الحالية في ملف
void MainWindow::saveMap()
{
    if (graph.size() == 0) return;

    QString start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                    + "/my_map.map";
    QString path = QFileDialog::getSaveFileName(this, "Save Map", start,
                                                "Map files (*.map)");
    if (path.isEmpty()) return;

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        output->setText("Could not write the file.\nTry another folder.");
        return;
    }

    QTextStream out(&f);
    out << "#PLACES\n";
    out << "name_en,name_ar,governorate,type,lat,lon\n";
    for (int i = 0; i < graph.size(); i++) {
        const Node &n = graph.node(i);
        out << QString::fromStdString(n.name) << ","
            << QString::fromStdString(n.nameAr) << ","
            << QString::fromStdString(n.governorate) << ","
            << QString::fromStdString(n.type) << ","
            << QString::number(n.lat, 'f', 6) << ","
            << QString::number(n.lon, 'f', 6) << "\n";
    }

    out << "#ROADS\n";
    int roads = 0;
    for (int u = 0; u < graph.size(); u++) {
        for (const Edge &e : graph.neighbors(u)) {
            if (u < e.to) {
                out << u << "," << e.to << "," << e.weight << ","
                    << (e.closed ? 1 : 0) << "\n";
                roads++;
            }
        }
    }
    f.close();

    output->setText(QString("Map saved:\n%1\n\n%2 places, %3 roads.")
                        .arg(path).arg(graph.size()).arg(roads));
}

// تحميل خريطة من ملف
void MainWindow::loadMap()
{
    QString start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString path = QFileDialog::getOpenFileName(this, "Load Map", start,
                                                "Map files (*.map)");
    if (path.isEmpty()) return;

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        output->setText("Could not open the file.");
        return;
    }

    QTextStream in(&f);
    Graph g2;
    int section = 0;   // 1 = أماكن، 2 = طرق

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;
        if (line == "#PLACES") { section = 1; continue; }
        if (line == "#ROADS")  { section = 2; continue; }
        if (line.startsWith("name_en")) continue;

        QStringList p = line.split(',');
        if (section == 1 && p.size() >= 6) {
            Node n;
            n.name        = p[0].trimmed().toStdString();
            n.nameAr      = p[1].trimmed().toStdString();
            n.governorate = p[2].trimmed().toStdString();
            n.type        = p[3].trimmed().toStdString();
            n.lat         = p[4].toDouble();
            n.lon         = p[5].toDouble();
            n.x = (n.lon - projMinLon) * projCosLat() * PROJ_K;
            n.y = (projMaxLat - n.lat) * PROJ_K;
            g2.addPlace(n);
        } else if (section == 2 && p.size() >= 3) {
            int a = p[0].toInt();
            int b = p[1].toInt();
            double km = p[2].toDouble();
            bool closed = (p.size() >= 4 && p[3].toInt() == 1);
            if (a >= 0 && b >= 0 && a < g2.size() && b < g2.size() &&
                a != b && !g2.hasEdge(a, b)) {
                g2.addEdge(a, b, km);
                if (closed) g2.setClosed(a, b, true);
            }
        }
    }
    f.close();

    if (g2.size() == 0) {
        output->setText("This file has no places.\nIt must be a map saved by this program.");
        return;
    }

    timer->stop();
    findBtn->setEnabled(true);
    firstSel = -1;
    graph = g2;
    refreshCombos();
    buildRegions();
    userZoomed = false;
    drawMap();

    output->setText(QString("Map loaded:\n%1\n\n%2 places.")
                        .arg(path).arg(graph.size()));
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (view && scene && !userZoomed)
        view->fitInView(scene->sceneRect(), Qt::KeepAspectRatio);
    updateLabels();
}

bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{
    if (!view || obj != view->viewport())
        return QMainWindow::eventFilter(obj, event);

    const Qt::CursorShape idleCursor =
        (mode == Mode::Normal) ? Qt::OpenHandCursor : Qt::CrossCursor;

    switch (event->type()) {

    case QEvent::Wheel: {
        QWheelEvent *we = static_cast<QWheelEvent *>(event);
        double factor = we->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15;
        double target = view->transform().m11() * factor;
        if (target < 0.2 || target > 60.0)
            return true;                       // حد أدنى وأقصى للتكبير
        view->scale(factor, factor);
        userZoomed = true;
        updateLabels();
        return true;
    }

    case QEvent::MouseButtonPress: {
        QMouseEvent *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton) {
            panning = true;
            moved = false;
            lastPan = me->position().toPoint();
            pressPos = lastPan;
            if (mode == Mode::Normal)
                view->viewport()->setCursor(Qt::ClosedHandCursor);
            return true;
        }
        break;
    }

    case QEvent::MouseMove: {
        if (panning) {
            QMouseEvent *me = static_cast<QMouseEvent *>(event);
            QPoint p = me->position().toPoint();
            if ((p - pressPos).manhattanLength() > 4)
                moved = true;
            QPoint d = p - lastPan;
            lastPan = p;
            view->horizontalScrollBar()->setValue(
                view->horizontalScrollBar()->value() - d.x());
            view->verticalScrollBar()->setValue(
                view->verticalScrollBar()->value() - d.y());
            return true;
        }
        break;
    }

    case QEvent::MouseButtonRelease: {
        if (panning) {
            QMouseEvent *me = static_cast<QMouseEvent *>(event);
            panning = false;
            view->viewport()->setCursor(idleCursor);
            if (!moved)                       // كليك مش سحب
                handleMapClick(me->position().toPoint());
            return true;
        }
        break;
    }

    default:
        break;
    }
    return QMainWindow::eventFilter(obj, event);
}

QGraphicsEllipseItem *MainWindow::addDot(int idx, const QColor &color, qreal z)
{
    const Node &n = graph.node(idx);
    Palette pal = makePalette(darkMode);
    double r = radiusOf(n);
    QGraphicsEllipseItem *dot = scene->addEllipse(
        -r, -r, 2 * r, 2 * r, QPen(pal.dotBorder, 1.2), QBrush(color));
    dot->setPos(n.x, n.y);
    dot->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);  // حجم ثابت
    dot->setZValue(z);
    dot->setToolTip(QString::fromStdString(n.name) + " - " +
                    QString::fromStdString(n.nameAr));
    return dot;
}

// نخلي اسم المكان بارز (للمسار) وأولويته أعلى حاجة
void MainWindow::highlightLabel(int idx)
{
    if (idx < 0 || idx >= (int)labels.size() || !labels[idx].item) return;
    QGraphicsTextItem *t = labels[idx].item;
    QFont f = t->font();
    f.setBold(true);
    t->setFont(f);
    t->setDefaultTextColor(makePalette(darkMode).pathText);
    t->setZValue(4);
    labels[idx].priority = 5;
}

// نحدد أنهي أسماء تظهر حسب التكبير، ومنع التداخل بالأولوية
void MainWindow::updateLabels()
{
    if (!view || labels.empty()) return;
    updateExtraLabels();

    const double s = view->transform().m11();
    if (s <= 0) return;

    std::vector<int> order(labels.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return labels[a].priority > labels[b].priority;
    });

    std::vector<QRectF> placed;
    for (int i : order) {
        QGraphicsTextItem *t = labels[i].item;
        if (!t) continue;
        const Node &n = graph.node(i);

        t->setScale(1.0 / s);

        QPointF p = view->mapFromScene(QPointF(n.x, n.y));
        QSizeF sz = t->boundingRect().size();
        const double w = sz.width(), h = sz.height();

        // أماكن محتملة للاسم حوالين النقطة (بالبكسل)
        const QPointF cand[4] = {
            QPointF(6, -22),           // فوق يمين
            QPointF(6, 2),             // تحت يمين
            QPointF(-w - 6, -22),      // فوق شمال
            QPointF(-w - 6, 2)         // تحت شمال
        };

        bool mustShow = labels[i].priority >= 5;   // أسماء المسار دايمًا تظهر
        int chosen = -1;
        QRectF chosenRect;
        for (int c = 0; c < 4; c++) {
            QRectF r(p.x() + cand[c].x(), p.y() + cand[c].y(), w, h);
            r.adjust(-2, -1, 2, 1);
            bool overlaps = false;
            for (const QRectF &q : placed) {
                if (q.intersects(r)) { overlaps = true; break; }
            }
            if (!overlaps) { chosen = c; chosenRect = r; break; }
            if (!mustShow) break;      // الأسماء العادية بتجرب مكان واحد بس
        }

        if (chosen < 0) {
            if (!mustShow) { t->setVisible(false); continue; }
            chosen = 0;                // اسم مسار: لازم يظهر
            chosenRect = QRectF(p.x() + cand[0].x(), p.y() + cand[0].y(), w, h);
        }
        t->setPos(n.x + cand[chosen].x() / s, n.y + cand[chosen].y() / s);
        t->setVisible(true);
        placed.push_back(chosenRect);
    }
}
void MainWindow::drawMap()
{
    if (carTimer) carTimer->stop();
    carItem = nullptr;
    scene->clear();
    govLabels.clear();
    edgeLabels.clear();
    regionItem = nullptr;
    labels.assign(graph.size(), LabelInfo());
    Palette pal = makePalette(darkMode);

    double minX = 0, minY = 0, maxX = 0, maxY = 0;
    for (int i = 0; i < graph.size(); i++) {
        minX = std::min(minX, graph.node(i).x);
        minY = std::min(minY, graph.node(i).y);
        maxX = std::max(maxX, graph.node(i).x);
        maxY = std::max(maxY, graph.node(i).y);
    }
    // تحويل إحداثيات جغرافية لمكان على الخريطة
    auto geo = [&](double lat, double lon) {
        return QPointF((lon - projMinLon) * projCosLat() * PROJ_K,
                       (projMaxLat - lat) * PROJ_K);
    };

    // حدود مصر (ونوسّع حدود الرسم عشان تتشاف كلها)
    QPolygonF outline;
    for (const auto &p : egyptOutline()) {
        QPointF q = geo(p.first, p.second);
        outline << q;
        minX = std::min(minX, q.x());
        maxX = std::max(maxX, q.x());
        minY = std::min(minY, q.y());
        maxY = std::max(maxY, q.y());
    }
    scene->setSceneRect(minX - 60, minY - 40,
                        (maxX - minX) + 150, (maxY - minY) + 80);

    // الخلفية: الأرض والنيل
    QColor landFill = darkMode ? QColor(22, 32, 56)   : QColor(228, 232, 238);
    QColor landEdge = darkMode ? QColor(70, 90, 140)  : QColor(170, 180, 195);
    QColor nileCol  = darkMode ? QColor(130, 210, 255, 230) : QColor(70, 140, 220, 170);

    QGraphicsPolygonItem *land = scene->addPolygon(
        outline, cosmeticPen(landEdge, 1.2), QBrush(landFill));
    land->setZValue(-3);

    // ===== تقسيم المحافظات (ألوان + حدود) =====
    if (!regionMap.empty()) {
        if (regionPix.isNull() || regionPixDark != darkMode) {
            QImage img(regW, regH, QImage::Format_ARGB32);
            img.fill(Qt::transparent);

            std::vector<QRgb> col(govNames.size());
            for (size_t g = 0; g < govNames.size(); g++) {
                int hue = (int)((g * 137) % 360);
                QColor c = darkMode ? QColor::fromHsl(hue, 70, 52)
                                    : QColor::fromHsl(hue, 80, 215);
                col[g] = c.rgb();
            }
            QRgb border = darkMode ? qRgb(150, 170, 220) : qRgb(110, 120, 140);

            auto at = [&](int x, int y) {
                if (x < 0 || y < 0 || x >= regW || y >= regH) return -1;
                return regionMap[(size_t)y * regW + x];
            };
            for (int y = 0; y < regH; y++) {
                for (int x = 0; x < regW; x++) {
                    int r = regionMap[(size_t)y * regW + x];
                    if (r < 0) continue;
                    int r1 = at(x + 1, y), r2 = at(x - 1, y);
                    int r3 = at(x, y + 1), r4 = at(x, y - 1);
                    bool edge = (r1 >= 0 && r1 != r) || (r2 >= 0 && r2 != r) ||
                                (r3 >= 0 && r3 != r) || (r4 >= 0 && r4 != r);
                    img.setPixel(x, y, edge ? border : col[(size_t)r]);
                }
            }
            regionPix = QPixmap::fromImage(img);
            regionPixDark = darkMode;
        }

        QGraphicsPixmapItem *reg = scene->addPixmap(regionPix);
        reg->setTransformationMode(Qt::SmoothTransformation);
        reg->setPos(regX0, regY0);
        reg->setScale(REG_CELL);
        reg->setZValue(-2.5);
        regionItem = reg;
        reg->setVisible(showGov);

        // أسماء المحافظات
        QFont gf;
        gf.setPointSize(11);
        gf.setBold(true);
        QColor gc = darkMode ? QColor(210, 225, 255, 170) : QColor(40, 50, 70, 190);
        for (size_t g = 0; g < govNames.size(); g++) {
            QGraphicsTextItem *t = scene->addText(govNames[g]);
            t->setFont(gf);
            t->setDefaultTextColor(gc);
            t->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
            QRectF br = t->boundingRect();
            t->setTransform(QTransform::fromTranslate(-br.width() / 2, -br.height() / 2));
            t->setPos(govCenters[g]);
            t->setZValue(-1);
            govLabels.push_back(t);
        }
    }

    for (const auto &line : nileLines()) {
        QPainterPath path;
        bool first = true;
        for (const auto &p : line) {
            QPointF q = geo(p.first, p.second);
            if (first) { path.moveTo(q); first = false; }
            else       { path.lineTo(q); }
        }
        QGraphicsPathItem *nile = scene->addPath(path, cosmeticPen(nileCol, 3.0));
        nile->setZValue(-2);
    }

    // الطرق (المقفولة أحمر متقطع)
    for (int u = 0; u < graph.size(); u++) {
        for (const Edge &e : graph.neighbors(u)) {
            if (u < e.to) {
                const Node &a = graph.node(u);
                const Node &b = graph.node(e.to);
                QGraphicsLineItem *line;
                if (e.closed) {
                    line = scene->addLine(a.x, a.y, b.x, b.y,
                                          cosmeticPen(pal.closed, 2.2, Qt::DashLine));
                    line->setZValue(0.4);
                } else {
                    line = scene->addLine(a.x, a.y, b.x, b.y,
                                          cosmeticPen(pal.road, 1.2));
                }
            }
        }
    }
    // لو الطرق مخفية
    if (!showRoads) {
        for (QGraphicsItem *it : scene->items())
            if (it->type() == QGraphicsLineItem::Type)
                it->setVisible(false);
    }
    // أرقام المسافات على الطرق (بتظهر لما نكبّر)
    {
        QFont ef;
        ef.setPointSize(8);
        QColor ec = darkMode ? QColor("#9fb4ea") : QColor("#566573");
        for (int u = 0; u < graph.size(); u++) {
            for (const Edge &e : graph.neighbors(u)) {
                if (u >= e.to) continue;
                const Node &a = graph.node(u);
                const Node &b = graph.node(e.to);
                QGraphicsTextItem *t = scene->addText(QString::number(e.weight) + " km");
                t->setFont(ef);
                t->setDefaultTextColor(ec);
                t->setZValue(2.5);
                t->setVisible(false);
                EdgeLabel el;
                el.item = t;
                el.mid = QPointF((a.x + b.x) / 2, (a.y + b.y) / 2);
                el.len = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
                edgeLabels.push_back(el);
            }
        }
    }
    // الأماكن + أسماؤها
    for (int i = 0; i < graph.size(); i++) {
        const Node &n = graph.node(i);

        QColor dotColor, textColor;
        bool bold = false;
        int priority = 1;
        if (n.type == "landmark") {
            dotColor = pal.landmarkDot;
            textColor = pal.landmarkText;
            bold = true;
            priority = 3;
        } else if (n.type == "capital") {
            dotColor = pal.capitalDot;
            textColor = pal.capitalText;
            priority = 2;
        } else {
            dotColor = pal.cityDot;
            textColor = pal.cityText;
            priority = 1;
        }

        addDot(i, dotColor, 1);

        QGraphicsTextItem *t = scene->addText(QString::fromStdString(n.name));
        QFont f = t->font();
        f.setPointSize(9);
        f.setBold(bold);
        t->setFont(f);
        t->setDefaultTextColor(textColor);
        t->setZValue(3);
        t->setPos(n.x, n.y);
        labels[i].item = t;
        labels[i].priority = priority;
    }

    // المدينة المختارة (أصفر) وإظهار اسمها
    if (firstSel >= 0 && firstSel < graph.size()) {
        addDot(firstSel, QColor("#f1c40f"), 5);
        labels[firstSel].priority = 5;
        labels[firstSel].item->setDefaultTextColor(QColor("#f1c40f"));
    }

    if (view && !userZoomed)
        view->fitInView(scene->sceneRect(), Qt::KeepAspectRatio);
    updateLabels();
}

void MainWindow::onFindPath()
{
    timer->stop();
    findBtn->setEnabled(true);
    firstSel = -1;
    drawMap();

    int s = srcBox->findText(srcBox->currentText());
    int d = dstBox->findText(dstBox->currentText());
    if (s < 0 || d < 0) {
        output->setText("Please pick both places from the list.");
        return;
    }
    if (s == d) {
        output->setText("Please choose two different places.");
        return;
    }

    currentMode = (costBox->currentIndex() == 1) ? CostMode::Time
                                                 : CostMode::Distance;
    currentResult = dijkstra(graph, s, d, currentMode);
    if (currentResult.cost < 0) {
        output->setText("No route found between these places.\n(A road may be closed or deleted.)");
        return;
    }

    animPhase = 0;
    animIndex = 0;
    findBtn->setEnabled(false);
    output->setText("Exploring...");
    timer->start(40);
}

void MainWindow::onAnimStep()
{
    const std::vector<int> &order = currentResult.visitOrder;
    const std::vector<int> &path = currentResult.path;
    Palette pal = makePalette(darkMode);

    // ===== المرحلة 0: استكشاف (برتقالي) =====
    if (animPhase == 0) {
        if (animIndex < (int)order.size()) {
            addDot(order[animIndex], QColor("#f39c12"), 1.2);
            output->setText(QString("Exploring...\nVisited %1 of %2 places")
                                .arg(animIndex + 1).arg(graph.size()));
            animIndex++;
        } else {
            animPhase = 1;
            animIndex = 0;
            timer->setInterval(200);
        }
        return;
    }

    // ===== المرحلة 1: رسم المسار (أخضر) =====
    if (animIndex + 1 < (int)path.size()) {
        int u = path[animIndex];
        int v = path[animIndex + 1];
        const Node &a = graph.node(u);
        const Node &b = graph.node(v);

        QGraphicsLineItem *line = scene->addLine(
            a.x, a.y, b.x, b.y, cosmeticPen(pal.path, 4));
        line->setZValue(0.5);

        addDot(u, pal.path, 2);
        addDot(v, pal.path, 2);
        highlightLabel(u);
        highlightLabel(v);
        updateLabels();

        animIndex++;
        return;
    }

    // ===== النهاية =====
    timer->stop();
    findBtn->setEnabled(true);

    QString text = QString("Optimized for: %1\n\nRoute (%2 stops):\n")
                       .arg(currentMode == CostMode::Time ? "Fastest time"
                                                          : "Shortest distance")
                       .arg(path.size());
    for (size_t i = 0; i < path.size(); i++) {
        QString nm = QString::fromStdString(graph.node(path[i]).name);
        if (i == 0) {
            text += QString("Start at %1\n").arg(nm);
        } else {
            double km = graph.edgeWeight(path[i - 1], path[i]);
            int mins = (int)std::round(km / speedKmh(km) * 60.0);
            text += QString("%1. %2 %3  (%4 km, ~%5 min)\n")
                        .arg(i)
                        .arg(i + 1 == path.size() ? "Arrive at" : "Drive to")
                        .arg(nm).arg(km).arg(mins);
        }
    }

    int totalMin = (int)std::round(currentResult.minutes);
    text += QString("\nTotal distance: %1 km").arg(currentResult.km);
    text += QString("\nEstimated time: %1 h %2 min")
                .arg(totalMin / 60).arg(totalMin % 60);
    text += QString("\nEstimated fuel: %1 L").arg(currentResult.liters, 0, 'f', 1);
    text += QString("\nPlaces explored: %1 of %2")
                .arg(order.size()).arg(graph.size());
    output->setText(text);
        startCar();
}

// مقارنة Dijkstra و A* و Bellman-Ford على نفس المسار
void MainWindow::onCompare()
{
    if (timer && timer->isActive()) return;

    int s = srcBox->findText(srcBox->currentText());
    int d = dstBox->findText(dstBox->currentText());
    if (s < 0 || d < 0) {
        output->setText("Please pick both places from the list.");
        return;
    }
    if (s == d) {
        output->setText("Please choose two different places.");
        return;
    }

    CostMode m = (costBox->currentIndex() == 1) ? CostMode::Time
                                                : CostMode::Distance;
    const int RUNS = 300;   // نكرر عشان الوقت يبقى دقيق

    // Dijkstra
    PathResult rd;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < RUNS; i++) rd = dijkstra(graph, s, d, m);
    auto t1 = std::chrono::steady_clock::now();
    double usD = std::chrono::duration<double, std::micro>(t1 - t0).count() / RUNS;

    // A*
    PathResult ra;
    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < RUNS; i++) ra = astar(graph, s, d, m);
    t1 = std::chrono::steady_clock::now();
    double usA = std::chrono::duration<double, std::micro>(t1 - t0).count() / RUNS;

    // Bellman-Ford
    PathResult rb;
    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < RUNS; i++) rb = bellmanFord(graph, s, d, m);
    t1 = std::chrono::steady_clock::now();
    double usB = std::chrono::duration<double, std::micro>(t1 - t0).count() / RUNS;

    if (rd.cost < 0) {
        output->setText("No route found between these places.\n(A road may be closed or deleted.)");
        return;
    }

    QString unit = (m == CostMode::Time) ? "min" : "km";
    bool same = std::fabs(rd.cost - ra.cost) < 1e-6 &&
                std::fabs(rd.cost - rb.cost) < 1e-6;

    QString html;
    html += QString("<b>Algorithm comparison</b><br>%1 &rarr; %2<br>Optimizing for: %3<br><br>")
                .arg(QString::fromStdString(graph.node(s).name),
                     QString::fromStdString(graph.node(d).name),
                     m == CostMode::Time ? "Fastest time" : "Shortest distance");

    html += "<table cellpadding='4'>";
    html += "<tr><th align='left'>Algorithm</th><th>Cost</th>"
            "<th>Explored</th><th>Time (&micro;s)</th></tr>";
    html += QString("<tr><td>Dijkstra</td><td align='center'>%1 %2</td>"
                    "<td align='center'>%3</td><td align='center'>%4</td></tr>")
                .arg(rd.cost, 0, 'f', 1).arg(unit)
                .arg(rd.visitOrder.size()).arg(usD, 0, 'f', 1);
    html += QString("<tr><td>A*</td><td align='center'>%1 %2</td>"
                    "<td align='center'>%3</td><td align='center'>%4</td></tr>")
                .arg(ra.cost, 0, 'f', 1).arg(unit)
                .arg(ra.visitOrder.size()).arg(usA, 0, 'f', 1);
    html += QString("<tr><td>Bellman-Ford</td><td align='center'>%1 %2</td>"
                    "<td align='center'>all %3</td><td align='center'>%4</td></tr>")
                .arg(rb.cost, 0, 'f', 1).arg(unit)
                .arg(graph.size()).arg(usB, 0, 'f', 1);
    html += "</table><br>";

    html += same ? "All three algorithms found the same optimal cost.<br><br>"
                 : "<b>Warning:</b> the costs are different!<br><br>";

    html += QString("Out of %1 places:<br>"
                    "&bull; Dijkstra explored %2<br>"
                    "&bull; A* explored %3 (it is guided toward the goal)<br>"
                    "&bull; Bellman-Ford did %4 rounds and %5 edge checks<br><br>")
                .arg(graph.size()).arg(rd.visitOrder.size())
                .arg(ra.visitOrder.size()).arg(rb.rounds).arg(rb.edgeChecks);

    html += "Complexity:<br>"
            "&bull; Dijkstra: O((V+E) log V)<br>"
            "&bull; A*: same worst case, usually explores less<br>"
            "&bull; Bellman-Ford: O(V*E)";

    output->setHtml(html);
}

// قياس الأداء على خريطة صناعية كبيرة (شبكة 70 × 70)
void MainWindow::onBenchmark()
{
    if (timer && timer->isActive()) return;

    output->setText("Running benchmark on a large map...");
    QCoreApplication::processEvents();

    const int ROWS = 70, COLS = 70;
    Graph big;
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            Node n;
            n.name = "N" + std::to_string(r * COLS + c);
            n.lat = 31.0 - r * 0.12 + ((r * 7 + c * 13) % 5) * 0.01;
            n.lon = 25.0 + c * 0.14 + ((r * 11 + c * 3) % 5) * 0.01;
            big.addPlace(n);
        }
    }
    auto id = [&](int r, int c) { return r * COLS + c; };
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            int u = id(r, c);
            auto link = [&](int rr, int cc) {
                if (rr < 0 || rr >= ROWS || cc < 0 || cc >= COLS) return;
                int v = id(rr, cc);
                big.addEdge(u, v, roadKm(big.node(u), big.node(v)));
            };
            link(r, c + 1);       // يمين
            link(r + 1, c);       // تحت
            link(r + 1, c + 1);   // قطري
            link(r + 1, c - 1);   // قطري
        }
    }

    int V = big.size();
    long E = 0;
    for (int u = 0; u < V; u++) E += (long)big.neighbors(u).size();
    E /= 2;

    const int src = V - 1, dst = 0;
    const int RUNS = 10;

    PathResult rd, ra, rb;

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < RUNS; i++) rd = dijkstra(big, src, dst, CostMode::Distance);
    auto t1 = std::chrono::steady_clock::now();
    double msD = std::chrono::duration<double, std::milli>(t1 - t0).count() / RUNS;

    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < RUNS; i++) ra = astar(big, src, dst, CostMode::Distance);
    t1 = std::chrono::steady_clock::now();
    double msA = std::chrono::duration<double, std::milli>(t1 - t0).count() / RUNS;

    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < RUNS; i++) rb = bellmanFord(big, src, dst, CostMode::Distance);
    t1 = std::chrono::steady_clock::now();
    double msB = std::chrono::duration<double, std::milli>(t1 - t0).count() / RUNS;

    bool same = std::fabs(rd.cost - ra.cost) < 1e-6 &&
                std::fabs(rd.cost - rb.cost) < 1e-6;

    QString html;
    html += QString("<b>Benchmark: large synthetic map</b><br>"
                    "%1 places, %2 roads (corner to corner)<br><br>")
                .arg(V).arg(E);
    html += "<table cellpadding='4'>";
    html += "<tr><th align='left'>Algorithm</th><th>Explored</th><th>Time (ms)</th></tr>";
    html += QString("<tr><td>Dijkstra</td><td align='center'>%1</td><td align='center'>%2</td></tr>")
                .arg(rd.visitOrder.size()).arg(msD, 0, 'f', 2);
    html += QString("<tr><td>A*</td><td align='center'>%1</td><td align='center'>%2</td></tr>")
                .arg(ra.visitOrder.size()).arg(msA, 0, 'f', 2);
    html += QString("<tr><td>Bellman-Ford</td><td align='center'>all %1</td><td align='center'>%2</td></tr>")
                .arg(V).arg(msB, 0, 'f', 2);
    html += "</table><br>";

    html += same ? "All three found the same optimal cost.<br><br>"
                 : "<b>Warning:</b> the costs are different!<br><br>";

    if (msD > 0)
        html += QString("Bellman-Ford took %1x the time of Dijkstra<br>"
                        "(%2 rounds, %3 edge checks).<br><br>")
                    .arg(msB / msD, 0, 'f', 1).arg(rb.rounds).arg(rb.edgeChecks);

    html += "Times depend on this laptop.<br>"
            "Run it a few times and report the typical result.";
    output->setHtml(html);
}

// تجهيز مسار العربية وتشغيلها
void MainWindow::startCar()
{
    carPts.clear();
    carCum.clear();
    for (int idx : currentResult.path)
        carPts.push_back(QPointF(graph.node(idx).x, graph.node(idx).y));
    if (carPts.size() < 2) return;

    carCum.push_back(0);
    for (size_t i = 1; i < carPts.size(); i++) {
        QPointF d = carPts[i] - carPts[i - 1];
        carCum.push_back(carCum.back() + std::sqrt(d.x() * d.x() + d.y() * d.y()));
    }

    carItem = scene->addSimpleText(QString::fromUtf8("\xF0\x9F\x9A\x97"));
    QFont f = carItem->font();
    f.setPointSize(16);
    carItem->setFont(f);
    carItem->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
    carItem->setZValue(10);
    QRectF br = carItem->boundingRect();
    carItem->setTransform(QTransform::fromTranslate(-br.width() / 2, -br.height() / 2));
    carItem->setPos(carPts.front());

    carFrame = 0;
    carTimer->start(16);
}

// خطوة واحدة من حركة العربية
void MainWindow::onCarStep()
{
    const int FRAMES = 200;   // حوالي 3 ثواني
    if (!carItem || carPts.size() < 2) {
        carTimer->stop();
        return;
    }

    carFrame++;
    double total = carCum.back();
    double target = total * std::min(1.0, (double)carFrame / FRAMES);

    size_t seg = 1;
    while (seg < carCum.size() - 1 && carCum[seg] < target) seg++;
    double segLen = carCum[seg] - carCum[seg - 1];
    double t = segLen > 0 ? (target - carCum[seg - 1]) / segLen : 1.0;
    carItem->setPos(carPts[seg - 1] + (carPts[seg] - carPts[seg - 1]) * t);

    if (carFrame >= FRAMES) carTimer->stop();
}

// اختبارات تلقائية للخوارزميات
void MainWindow::onSelfTest()
{
    if (timer && timer->isActive()) return;
    if (graph.size() < 2) return;

    // ===== اختبار 1: مثال صغير جوابه معروف =====
    bool t1 = false;
    {
        Graph tiny;
        int A = tiny.addNode("A", 0, 0);
        int B = tiny.addNode("B", 0, 0);
        int C = tiny.addNode("C", 0, 0);
        tiny.addEdge(A, B, 1);
        tiny.addEdge(B, C, 1);
        tiny.addEdge(A, C, 5);
        PathResult r1 = dijkstra(tiny, A, C);
        PathResult r2 = astar(tiny, A, C);
        PathResult r3 = bellmanFord(tiny, A, C);
        t1 = r1.cost == 2 && r2.cost == 2 && r3.cost == 2 &&
             r1.path.size() == 3 && r1.path[1] == B;
    }

    // ===== اختبار 2: مكانين مش متوصلين =====
    bool t2 = false;
    {
        Graph iso;
        iso.addNode("X", 0, 0);
        iso.addNode("Y", 0, 0);
        t2 = dijkstra(iso, 0, 1).cost < 0 &&
             astar(iso, 0, 1).cost < 0 &&
             bellmanFord(iso, 0, 1).cost < 0;
    }

    // ===== اختبار 3 و 4: على الخريطة الحالية (نسخة منها) =====
    Graph g = graph;
    const int n = g.size();
    unsigned seed = 12345;
    auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };

    int pairs = 0, noRoute = 0, failAlgo = 0, failPath = 0;
    int closeTests = 0, failClose = 0;

    for (int t = 0; t < 300; t++) {
        int s = (int)(rnd() % n);
        int d = (int)(rnd() % n);
        if (s == d) continue;

        for (CostMode m : {CostMode::Distance, CostMode::Time}) {
            PathResult a = dijkstra(g, s, d, m);
            PathResult b = astar(g, s, d, m);
            PathResult c = bellmanFord(g, s, d, m);
            pairs++;

            bool reach = a.cost >= 0;
            if ((b.cost >= 0) != reach || (c.cost >= 0) != reach) {
                failAlgo++;
                continue;
            }
            if (!reach) { noRoute++; continue; }

            if (std::fabs(a.cost - b.cost) > 1e-6 ||
                std::fabs(a.cost - c.cost) > 1e-6)
                failAlgo++;

            // المسار لازم يبدأ وينتهي صح وكل طريق فيه موجود وغير مقفول
            bool ok = a.path.front() == s && a.path.back() == d;
            double km = 0;
            for (size_t i = 0; i + 1 < a.path.size(); i++) {
                double w = g.edgeWeight(a.path[i], a.path[i + 1]);
                if (w < 0 || g.isClosed(a.path[i], a.path[i + 1])) ok = false;
                else km += w;
            }
            if (std::fabs(km - a.km) > 1e-6) ok = false;
            if (!ok) failPath++;
        }

        // اختبار القفل: نقفل أول طريق في المسار
        PathResult base = dijkstra(g, s, d, CostMode::Distance);
        if (base.cost >= 0 && base.path.size() >= 2) {
            int u = base.path[0], v = base.path[1];
            bool wasClosed = g.isClosed(u, v);
            g.setClosed(u, v, true);
            PathResult after = dijkstra(g, s, d, CostMode::Distance);
            closeTests++;

            bool ok = true;
            if (after.cost >= 0) {
                if (after.cost + 1e-9 < base.cost) ok = false;
                for (size_t i = 0; i + 1 < after.path.size(); i++) {
                    int p = after.path[i], q = after.path[i + 1];
                    if ((p == u && q == v) || (p == v && q == u)) ok = false;
                }
            }
            if (!ok) failClose++;
            g.setClosed(u, v, wasClosed);
        }
    }

    auto tag = [](bool pass) {
        return pass ? QString("<span style='color:#2ecc71'><b>PASS</b></span>")
                    : QString("<span style='color:#e74c3c'><b>FAIL</b></span>");
    };

    QString html = "<b>Self-Test results</b><br><br>";
    html += QString("1. Small known example: %1<br>").arg(tag(t1));
    html += QString("2. Disconnected places give no route: %1<br>").arg(tag(t2));
    html += QString("3. Three algorithms agree (%1 random routes): %2<br>")
                .arg(pairs).arg(tag(failAlgo == 0));
    html += QString("4. Every route is valid: %1<br>").arg(tag(failPath == 0));
    html += QString("5. Closed road is avoided (%1 cases): %2<br><br>")
                .arg(closeTests).arg(tag(failClose == 0));
    if (noRoute > 0)
        html += QString("Routes with no path: %1<br>").arg(noRoute);

    bool all = t1 && t2 && failAlgo == 0 && failPath == 0 && failClose == 0;
    html += all ? "<br><b>All tests passed.</b>"
                : "<br><b>Some tests failed. Take a screenshot and send it.</b>";
    output->setHtml(html);
}

// تقسيم مصر لمحافظات: كل خلية بتاخد محافظة أقرب مكان ليها (Voronoi)
void MainWindow::buildRegions()
{
    regionMap.clear();
    govNames.clear();
    govCenters.clear();
    govArea.clear();
    regionPix = QPixmap();

    std::vector<QPointF> seedPos;
    std::vector<int> seedGov;
    std::map<std::string, int> govId;
    for (int i = 0; i < graph.size(); i++) {
        const Node &n = graph.node(i);
        if (n.governorate.empty() || n.governorate == "Custom") continue;
        auto it = govId.find(n.governorate);
        int gid;
        if (it == govId.end()) {
            gid = (int)govNames.size();
            govId[n.governorate] = gid;
            govNames.push_back(QString::fromStdString(n.governorate));
        } else {
            gid = it->second;
        }
        seedPos.push_back(QPointF(n.x, n.y));
        seedGov.push_back(gid);
    }
    if (seedPos.empty()) { govNames.clear(); return; }

    QPolygonF outline;
    for (const auto &p : egyptOutline())
        outline << QPointF((p.second - projMinLon) * projCosLat() * PROJ_K,
                           (projMaxLat - p.first) * PROJ_K);
    QRectF bb = outline.boundingRect();
    regX0 = bb.left();
    regY0 = bb.top();
    regW = (int)std::ceil(bb.width() / REG_CELL);
    regH = (int)std::ceil(bb.height() / REG_CELL);
    regionMap.assign((size_t)regW * regH, -1);

    std::vector<double> sx(govNames.size(), 0.0), sy(govNames.size(), 0.0);
    govArea.assign(govNames.size(), 0);

    for (int y = 0; y < regH; y++) {
        for (int x = 0; x < regW; x++) {
            QPointF p(regX0 + (x + 0.5) * REG_CELL, regY0 + (y + 0.5) * REG_CELL);
            if (!outline.containsPoint(p, Qt::OddEvenFill)) continue;

            int best = 0;
            double bd = 1e18;
            for (size_t k = 0; k < seedPos.size(); k++) {
                double dx = p.x() - seedPos[k].x();
                double dy = p.y() - seedPos[k].y();
                double d = dx * dx + dy * dy;
                if (d < bd) { bd = d; best = (int)k; }
            }
            int g = seedGov[(size_t)best];
            regionMap[(size_t)y * regW + x] = g;
            sx[(size_t)g] += p.x();
            sy[(size_t)g] += p.y();
            govArea[(size_t)g]++;
        }
    }

    govCenters.resize(govNames.size());
    for (size_t g = 0; g < govNames.size(); g++) {
        if (govArea[g] > 0)
            govCenters[g] = QPointF(sx[g] / govArea[g], sy[g] / govArea[g]);
    }

    // ننقل مكان الاسم لأقرب خلية جوه المحافظة نفسها
    std::vector<double> bestD(govNames.size(), 1e18);
    std::vector<QPointF> snapped = govCenters;
    for (int y = 0; y < regH; y++) {
        for (int x = 0; x < regW; x++) {
            int g = regionMap[(size_t)y * regW + x];
            if (g < 0) continue;
            QPointF p(regX0 + (x + 0.5) * REG_CELL, regY0 + (y + 0.5) * REG_CELL);
            double dx = p.x() - govCenters[(size_t)g].x();
            double dy = p.y() - govCenters[(size_t)g].y();
            double d = dx * dx + dy * dy;
            if (d < bestD[(size_t)g]) { bestD[(size_t)g] = d; snapped[(size_t)g] = p; }
        }
    }
    govCenters = snapped;

}

// أرقام الطرق وأسماء المحافظات: بتظهر وتختفي حسب التكبير
void MainWindow::updateExtraLabels()
{
    if (!view) return;
    const double s = view->transform().m11();
    if (s <= 0) return;

    for (EdgeLabel &el : edgeLabels) {
             bool show = showRoads && s >= 1.3 && el.len * s > 110;   // بيظهر بس مع التكبير
        el.item->setVisible(show);
        if (show) {
            QSizeF sz = el.item->boundingRect().size();
            el.item->setScale(1.0 / s);
            el.item->setPos(el.mid.x() - sz.width() / 2 / s,
                            el.mid.y() - sz.height() / 2 / s);
        }
    }

    std::vector<int> order(govLabels.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return govArea[(size_t)a] > govArea[(size_t)b];
    });
    std::vector<QRectF> placed;
    for (int g : order) {
        QGraphicsTextItem *t = govLabels[(size_t)g];
        QPointF p = view->mapFromScene(govCenters[(size_t)g]);
        QSizeF sz = t->boundingRect().size();
        QRectF r(p.x() - sz.width() / 2, p.y() - sz.height() / 2,
                 sz.width(), sz.height());
        bool overlaps = false;
        for (const QRectF &q : placed) {
            if (q.intersects(r)) { overlaps = true; break; }
        }
        bool show = showGov && (s < 2.2) && !overlaps;
        t->setVisible(show);
        if (show) placed.push_back(r);
    }
}

// إظهار وإخفاء المحافظات والطرق من غير ما نمسح المسار
void MainWindow::applyVisibility()
{
    // خطوط الطرق (مش خط المسار الأخضر، لأن ارتفاعه 0.5)
    for (QGraphicsItem *it : scene->items()) {
        if (it->type() == QGraphicsLineItem::Type && it->zValue() < 0.45)
            it->setVisible(showRoads);
    }
    if (regionItem)
        regionItem->setVisible(showGov);
    updateLabels();   // بيخفي أو بيظهر أسماء المحافظات وأرقام الطرق
}
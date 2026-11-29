#include <QApplication>
#include <QMainWindow>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QUrl>
#include <QFont>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QMap>
#include <algorithm>
#include <cmath>
#include "poller.hpp"
#include "graph.hpp"

static const QString BG = "#0e1116";
static const QString PANEL = "#161b22";
static const QString LINE = "#262d38";
static const QString TEXT = "#e6edf3";
static const QString DIM = "#8b96a5";
static const QString ACCENT = "#3fb950";
static const QString LIVE = "#f2b84b";
static const QString PREFILL = "#58a6ff";
static const QString BAD = "#f85149";


static QString promptText(const QJsonValue& prompt) {
    if (prompt.isString()) return prompt.toString();
    auto o = prompt.toObject();
    QStringList parts;
    auto msgs = o["messages"].toArray();
    for (const auto& m : msgs) {
        auto mo = m.toObject();
        auto c = mo["content"];
        if (c.isString()) parts.append(c.toString());
        else if (c.isArray()) {
            for (const auto& part : c.toArray()) {
                auto po = part.toObject();
                if (po["text"].isString()) parts.append(po["text"].toString());
            }
        }
    }
    if (!parts.isEmpty()) return parts.join(" ");
    return prompt.toVariant().toString();
}

static QString topWords(int n = 6, int entries = 10) {
    QDir dir(QDir::homePath() + "/.local/state/llmproxy");
    auto files = dir.entryList({"llmproxy-*.jsonl"}, QDir::Files, QDir::Time);
    if (files.isEmpty()) return "top words: (no log)";
    QFile f(dir.absoluteFilePath(files.first()));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return "top words: (unreadable)";
    // Only read the tail of the file — we only care about the last 10 minutes.
    qint64 size = f.size();
    qint64 tail = qMin(size, (qint64)2 * 1024 * 1024);
    f.seek(size - tail);
    QStringList lines = QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts);
    if (tail < size && !lines.isEmpty()) lines.removeFirst();  // drop partial first line
    QStringList filtered;
    double cutoff = QDateTime::currentSecsSinceEpoch() - 600;
    for (const auto& line : lines) {
        auto doc = QJsonDocument::fromJson(line.toUtf8());
        if (!doc.isObject()) continue;
        auto t = doc.object()["t"].toString();
        auto dt = QDateTime::fromString(t, "yyyy-MM-dd HH:mm:ss");
        if (dt.isValid() && dt.toSecsSinceEpoch() >= cutoff) filtered.append(line);
    }
    lines = filtered;
    if (lines.isEmpty()) return "(no entries in last 10 min)";
    if (lines.size() > entries) lines = lines.mid(lines.size() - entries);
    QRegularExpression wordRe("[a-zA-Z][a-zA-Z']{1,}");
    QMap<QString, int> counts;
    QMap<QString, int> entryHits;
    int valid = 0;
    for (const auto& line : lines) {
        auto doc = QJsonDocument::fromJson(line.toUtf8());
        if (!doc.isObject()) continue;
        auto o = doc.object();
        QString text = promptText(o["prompt"]) + " " + o["out"].toString();
        QSet<QString> seen;
        auto it = wordRe.globalMatch(text.toLower());
        while (it.hasNext()) {
            auto w = it.next().captured();
            counts[w] += 1;
            seen.insert(w);
        }
        for (const auto& w : seen) entryHits[w] += 1;
        valid++;
    }
    QList<QPair<QString, int>> sorted;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
        // skip words that appeared in every entry (uninformative)
        if (entryHits.value(it.key()) >= valid) continue;
        sorted.append({it.key(), it.value()});
    }
    std::sort(sorted.begin(), sorted.end(), [](const QPair<QString,int>& a, const QPair<QString,int>& b){ return a.second > b.second; });
    QStringList parts;
    for (int i = 0; i < qMin(n, sorted.size()); ++i)
        parts.append(QString("%1 (%2)").arg(sorted[i].first).arg(sorted[i].second));
    return parts.join("\n");
}

static QString fmtUptime(double s) {
    int h = int(s) / 3600, m = (int(s) % 3600) / 60, sec = int(s) % 60;
    return QString("%1h %2m %3s").arg(h).arg(m).arg(sec);
}

// Animated flow canvas: particles stream left->right, one per recent request.
class FlowCanvas : public QWidget {
    Q_OBJECT
public:
    explicit FlowCanvas(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumHeight(90);
        setAttribute(Qt::WA_OpaquePaintEvent);
    }
    void setRequests(const QJsonArray& last) {
        m_requests.clear();
        for (const auto& v : last) {
            auto o = v.toObject();
            m_requests.append({o["id"].toInt(), o["tok_s"].toDouble(), o["tokens"].toInt(),
                               o["start"].toDouble()});
        }
        update();
    }
    void setTime(double t) { m_t = t; update(); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(BG));
        // baseline track
        int mid = height() / 2;
        p.setPen(QPen(QColor(LINE), 2));
        p.drawLine(0, mid, width(), mid);

        int n = m_requests.size();
        for (int i = 0; i < n; ++i) {
            auto& r = m_requests[i];
            double age = m_t - r.start; // seconds since request started
            if (age < 0 || age > 12) continue;
            double progress = age / 12.0;
            double x = progress * (width() + 40) - 20;
            double y = mid + (i % 2 == 0 ? -14 : 14);
            double speed = qBound(0.2, r.tok_s / 200.0, 1.0);
            // trail
            QLinearGradient trail(x - 60, y, x, y);
            trail.setColorAt(0, QColor(63, 185, 80, 0));
            trail.setColorAt(1, QColor(63, 185, 80, int(180 * (1 - progress))));
            p.setPen(QPen(QColor(63, 185, 80, 0), 0));
            p.setBrush(QColor(63, 185, 80, 0));
            p.fillRect(QRectF(x - 60, y - 2, 60, 4), trail);
            // head
            p.setBrush(QColor(63, 185, 80, int(220 * (1 - progress))));
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(x, y), 4 + 2 * speed, 4 + 2 * speed);
        }
        p.setPen(QColor(DIM));
        p.setFont(QFont("monospace", 9));
        p.drawText(QRect(8, 4, width() - 16, 16), Qt::AlignLeft,
                   QString("LIVE FLOW  %1 recent requests").arg(n));
    }

private:
    struct Req { int id; double tok_s; int tokens; double start; };
    QVector<Req> m_requests;
    double m_t = 0;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow() {
        setWindowTitle("proxyliveview — llmproxy");
        resize(1180, 760);
        setStyleSheet(QString("QMainWindow, QWidget { background: %1; color: %2; }").arg(BG, TEXT));

        auto* root = new QWidget;
        auto* layout = new QVBoxLayout(root);
        layout->setContentsMargins(14, 12, 14, 12);
        layout->setSpacing(10);

        // header
        auto* header = new QHBoxLayout;
        auto* title = new QLabel("PROXYLIVEVIEW");
        title->setStyleSheet("font: 700 20px monospace; letter-spacing: 2px; color: #e6edf3;");
        m_statusChip = new QLabel("● CONNECTING");
        m_statusChip->setStyleSheet(QString("color: %1; font: 600 12px monospace; padding: 4px 12px; border: 1px solid %2; border-radius: 999px; background: %3;").arg(DIM, LINE, PANEL));
        m_clock = new QLabel("");
        m_clock->setStyleSheet("color: #8b96a5; font: 12px monospace;");
        m_liveLabel = new QLabel("");
        m_liveLabel->setStyleSheet("font: 700 16px monospace; color: #f2b84b;");
        header->addWidget(title);
        header->addStretch();
        header->addWidget(m_liveLabel);
        header->addWidget(m_statusChip);
        header->addWidget(m_clock);
        layout->addLayout(header);

        // stat cards
        auto* cards = new QGridLayout;
        cards->setSpacing(8);
        m_cards[0] = makeCard("REQUESTS (60s)", "0", ACCENT);
        m_cards[1] = makeCard("TOKENS (60s)", "0", PREFILL);
        m_cards[2] = makeCard("AVG TOK/S", "0.0", LIVE);
        m_cards[3] = makeCard("TOTAL REQUESTS", "0", DIM);
        m_cards[4] = makeCard("TOTAL TOKENS", "0", DIM);
        m_cards[5] = makeCard("UPTIME", "0s", DIM);
        for (int i = 0; i < 6; ++i) cards->addWidget(m_cards[i], 0, i);
        layout->addLayout(cards);

        // graph
        m_graph = new Graph;
        layout->addWidget(m_graph, 1);

        // flow canvas
        m_flow = new FlowCanvas;
        layout->addWidget(m_flow);

        // bottom row: engine + recent requests
        auto* bottom = new QHBoxLayout;
        bottom->setSpacing(10);

        m_enginePanel = new QFrame;
        m_enginePanel->setStyleSheet(QString("QFrame { background: %1; border: 1px solid %2; border-radius: 10px; }").arg(PANEL, LINE));
        auto* el = new QVBoxLayout(m_enginePanel);
        el->setContentsMargins(12, 10, 12, 10);
        m_engineLabel = new QLabel("engine: —");
        m_engineLabel->setStyleSheet("font: 12px monospace; color: #8b96a5;");
        m_engineLabel->setWordWrap(true);
        el->addWidget(m_engineLabel);
        el->addStretch();
        bottom->addWidget(m_enginePanel, 1);

        m_recentPanel = new QFrame;
        m_recentPanel->setStyleSheet(QString("QFrame { background: %1; border: 1px solid %2; border-radius: 10px; }").arg(PANEL, LINE));
        auto* rl = new QVBoxLayout(m_recentPanel);
        rl->setContentsMargins(12, 10, 12, 10);
        auto* rlTitle = new QLabel("RECENT REQUESTS");
        rlTitle->setStyleSheet("font: 700 11px monospace; color: #8b96a5; letter-spacing: 1px;");
        rl->addWidget(rlTitle);
        m_recentLabel = new QLabel("—");
        m_recentLabel->setStyleSheet("font: 11px monospace; color: #e6edf3;");
        m_recentLabel->setWordWrap(true);
        rl->addWidget(m_recentLabel);
        rl->addStretch();
        bottom->addWidget(m_recentPanel, 2);

        layout->addLayout(bottom);

        setCentralWidget(root);

        m_poller = new Poller(this);
        connect(m_poller, &Poller::statsReady, this, &MainWindow::onStats);
        connect(m_poller, &Poller::metricsReady, this, &MainWindow::onMetrics);
        connect(m_poller, &Poller::error, this, &MainWindow::onError);
        m_poller->start();

        m_animTimer.setInterval(50);
        connect(&m_animTimer, &QTimer::timeout, this, [this]() {
            m_animT += 0.05;
            m_graph->setAnimTime(m_animT);
            m_flow->setTime(m_animT);
            m_clock->setText(QDateTime::currentDateTime().toString("HH:mm:ss"));
        });
        m_animTimer.start();
    }

private:
    QFrame* makeCard(const QString& title, const QString& value, const QString& accent) {
        auto* f = new QFrame;
        f->setStyleSheet(QString("QFrame { background: %1; border: 1px solid %2; border-radius: 10px; }").arg(PANEL, LINE));
        auto* l = new QVBoxLayout(f);
        l->setContentsMargins(10, 8, 10, 8);
        l->setSpacing(2);
        auto* t = new QLabel(title);
        t->setStyleSheet("font: 600 9px monospace; color: #8b96a5; letter-spacing: 1px;");
        auto* v = new QLabel(value);
        v->setStyleSheet(QString("font: 700 22px monospace; color: %1;").arg(accent));
        v->setObjectName("value");
        l->addWidget(t);
        l->addWidget(v);
        return f;
    }

    void setCardValue(int i, const QString& v) {
        auto* lbl = m_cards[i]->findChild<QLabel*>("value");
        if (lbl) lbl->setText(v);
    }

    void onStats(const QJsonObject& s) {
        m_lastStats = s;
        int requests = s["requests"].toInt();
        int tokens = s["tokens"].toInt();
        double avg = s["avg_tok_s"].toDouble();
        int totalReq = s["total_requests"].toInt();
        int totalTok = s["total_tokens"].toInt();
        double uptime = s["uptime_s"].toDouble();

        setCardValue(0, QString::number(requests));
        setCardValue(1, QString::number(tokens));
        setCardValue(2, QString::number(avg, 'f', 1));
        setCardValue(3, QString::number(totalReq));
        setCardValue(4, QString::number(totalTok));
        setCardValue(5, fmtUptime(uptime));

        // graph: rolling buffer of current decode tok/s, accumulated across ticks.
        // Prefer the live request's tok_s (real-time); fall back to the last decode point.
        double currentRate = -1.0;
        auto liveArr = s["live"].toArray();
        if (!liveArr.isEmpty()) {
            currentRate = liveArr.first().toObject()["tok_s"].toDouble();
        }
        if (currentRate < 0) {
            auto decode = s["decode"].toArray();
            if (!decode.isEmpty()) {
                auto last = decode.last().toObject();
                auto pts = last["points"].toArray();
                if (!pts.isEmpty()) {
                    auto p = pts.last().toArray();
                    if (p.size() >= 2) currentRate = p[1].toDouble();
                }
            }
        }
        if (currentRate >= 0) {
            m_series.append({QDateTime::currentMSecsSinceEpoch() / 1000.0, currentRate});
            double cutoff = m_series.last().first - 600.0;
            while (!m_series.isEmpty() && m_series.first().first < cutoff) m_series.removeFirst();
        }
        if (m_series.size() >= 2) m_graph->setSeries(m_series, QColor(63, 185, 80), "DECODE tok/s");

        // flow + recent
        auto last = s["last"].toArray();
        m_flow->setRequests(last);
        QStringList lines;
        for (int i = 0; i < qMin(5, last.size()); ++i) {
            auto o = last[i].toObject();
            lines.append(QString("#%1  %2  %3 tok  %4 tok/s  ttft %5ms")
                         .arg(o["id"].toInt())
                         .arg(o["model"].toString().left(22))
                         .arg(o["tokens"].toInt())
                         .arg(QString::number(o["tok_s"].toDouble(), 'f', 1))
                         .arg(o["ttft_ms"].toInt()));
        }
        m_recentLabel->setText(lines.join("\n"));

        // status chip
        auto live = s["live"].toArray();
        auto pending = s["pending"].toArray();
        if (!live.isEmpty() || !pending.isEmpty()) {
            m_statusChip->setText(QString("● LIVE  %1 active  %2 queued").arg(live.size()).arg(pending.size()));
            m_statusChip->setStyleSheet(QString("color: %1; font: 600 12px monospace; padding: 4px 12px; border: 1px solid %2; border-radius: 999px; background: %3;").arg(LIVE, LINE, PANEL));
        } else {
            m_statusChip->setText("● IDLE");
            m_statusChip->setStyleSheet(QString("color: %1; font: 600 12px monospace; padding: 4px 12px; border: 1px solid %2; border-radius: 999px; background: %3;").arg(ACCENT, LINE, PANEL));
        }
    }

    void onMetrics(const QJsonObject& m) {
        auto eng = m["engine"].toObject();
        auto live = m["live"].toObject();
        QStringList lines;
        lines.append(QString("model: %1").arg(eng["model"].toString()));
        lines.append(QString("context: %1  vram free: %2 MiB  sessions: %3")
                     .arg(eng["context"].toInt())
                     .arg(eng["vram_free_mib"].toInt())
                     .arg(eng["sessions"].toInt()));
        lines.append(QString("state: %1  queued: %2").arg(live["state"].toString()).arg(live["queued"].toInt()));
        if (live["phase"].isString() && !live["phase"].toString().isEmpty())
            lines.append(QString("phase: %1  gen: %2/%3  %4 tok/s")
                         .arg(live["phase"].toString())
                         .arg(live["generated"].toInt())
                         .arg(live["max_tokens"].toInt())
                         .arg(QString::number(live["tok_s"].toDouble(), 'f', 1)));
        m_engineLabel->setText(lines.join("\n"));

        // live token counter in header
        if (live["phase"].isString() && !live["phase"].toString().isEmpty()) {
            m_liveLabel->setText(QString("%1 tok  %2 tok/s")
                                 .arg(live["generated"].toInt())
                                 .arg(QString::number(live["tok_s"].toDouble(), 'f', 1)));
        } else {
            m_liveLabel->setText("");
        }

        // static data in the chart's lower-left corner: port out + model served
        QUrl base(m_poller->baseUrl());
        QString staticInfo = QString("port out: %1\nmodel: %2")
                             .arg(base.port())
                             .arg(eng["model"].toString());
        auto tw = topWords();
        m_graph->setTopWords(tw);
        m_graph->setStaticInfo(staticInfo);
    }

    void onError(const QString& msg) {
        m_statusChip->setText("● OFFLINE");
        m_statusChip->setStyleSheet(QString("color: %1; font: 600 12px monospace; padding: 4px 12px; border: 1px solid %2; border-radius: 999px; background: %3;").arg(BAD, LINE, PANEL));
    }

    Poller* m_poller = nullptr;
    Graph* m_graph = nullptr;
    FlowCanvas* m_flow = nullptr;
    QLabel* m_statusChip = nullptr;
    QLabel* m_clock = nullptr;
    QLabel* m_liveLabel = nullptr;
    QLabel* m_engineLabel = nullptr;
    QLabel* m_recentLabel = nullptr;
    QFrame* m_enginePanel = nullptr;
    QFrame* m_recentPanel = nullptr;
    QFrame* m_cards[6] = {};
    QJsonObject m_lastStats;
    QVector<QPair<double, double>> m_series;
    QTimer m_animTimer;
    double m_animT = 0;
};

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    MainWindow w;
    w.show();
    return app.exec();
}

#include "main.moc"

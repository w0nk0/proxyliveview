#include "graph.hpp"
#include <QPainter>
#include <QPainterPath>
#include <QFont>
#include <QtMath>

Graph::Graph(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(120);
    setAttribute(Qt::WA_OpaquePaintEvent);
}

void Graph::setSeries(const QVector<QPair<double, double>>& points, const QColor& color, const QString& label) {
    m_points = points;
    m_color = color;
    m_label = label;
    update();
}

void Graph::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(22, 27, 34));
    if (!m_topWords.isEmpty()) {
        p.setPen(QColor(139, 150, 165));
        p.setFont(QFont("monospace", 9));
        p.drawText(QRect(width() - 320, height() - 110, 312, 106), Qt::AlignRight | Qt::AlignBottom, m_topWords);
    }
    if (m_points.size() < 2) {
        p.setPen(QColor(139, 150, 165));
        p.setFont(QFont("monospace", 10));
        p.drawText(rect(), Qt::AlignCenter, "waiting for data…");
        return;
    }
    double max = m_max > 0 ? m_max : 1.0;
    for (const auto& p : m_points) max = qMax(max, p.second);
    max *= 1.15;

    // grid
    p.setPen(QPen(QColor(38, 45, 56), 1));
    for (int i = 1; i <= 4; ++i) {
        int y = height() * i / 5;
        p.drawLine(0, y, width(), y);
    }

    int n = m_points.size();
    double t0 = m_points.first().first, t1 = m_points.last().first;
    double span = qMax(t1 - t0, 1.0);
    auto x = [&](int i) { return (m_points[i].first - t0) / span * width(); };
    auto y = [&](double v) { return height() - (v / max) * (height() - 24) - 8; };

    // minute-wise vertical lines, low contrast
    p.setPen(QPen(QColor(38, 45, 56, 120), 1));
    double minute = 60.0;
    double firstMinute = qCeil(t0 / minute) * minute;
    for (double t = firstMinute; t <= t1; t += minute) {
        int lx = int((t - t0) / span * width());
        p.drawLine(lx, 0, lx, height());
    }

    // area fill
    QPainterPath area;
    area.moveTo(0, height());
    for (int i = 0; i < n; ++i) area.lineTo(x(i), y(m_points[i].second));
    area.lineTo(width(), height());
    area.closeSubpath();
    QLinearGradient grad(0, 0, 0, height());
    grad.setColorAt(0, QColor(m_color.red(), m_color.green(), m_color.blue(), 90));
    grad.setColorAt(1, QColor(m_color.red(), m_color.green(), m_color.blue(), 5));
    p.fillPath(area, grad);

    // line
    QPainterPath line;
    line.moveTo(x(0), y(m_points[0].second));
    for (int i = 1; i < n; ++i) line.lineTo(x(i), y(m_points[i].second));
    p.setPen(QPen(m_color, 2));
    p.drawPath(line);

    // local extrema annotations (windowed, prominence-filtered)
    p.setFont(QFont("monospace", 8));
    for (int i = 0; i < n; ++i) {
        double v = m_points[i].second;
        int lo = qMax(0, i - 3), hi = qMin(n - 1, i + 3);
        bool isMax = true, isMin = true;
        double wmin = v, wmax = v;
        for (int j = lo; j <= hi; ++j) {
            double w = m_points[j].second;
            wmin = qMin(wmin, w); wmax = qMax(wmax, w);
            if (j == i) continue;
            if (w >= v) isMax = false;
            if (w <= v) isMin = false;
        }
        if (!isMax && !isMin) continue;
        if (isMax && v - wmin < 1.0) continue;
        if (isMin && wmax - v < 1.0) continue;
        QPointF pt(x(i), y(v));
        p.setPen(QPen(isMax ? QColor(242,184,75) : QColor(88,166,255), 2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(pt, 3, 3);
        p.setPen(QColor(230,237,243));
        QString txt = QString("%1 %2").arg(isMax ? "max" : "min").arg(QString::number(v, 'f', 1));
        double ty = isMax ? pt.y() - 18 : pt.y() + 8;
        ty = qBound(0.0, ty, (double)height() - 14);
        double tx = qBound(0.0, pt.x() - 30, (double)width() - 60);
        QRectF tr(tx, ty, 60, 14);
        p.drawText(tr, Qt::AlignCenter, txt);
    }

    // glowing head dot
    double pulse = 0.6 + 0.4 * qSin(m_t * 4.0);
    QPointF head(x(n - 1), y(m_points[n - 1].second));
    p.setBrush(QColor(m_color.red(), m_color.green(), m_color.blue(), int(120 * pulse)));
    p.setPen(Qt::NoPen);
    p.drawEllipse(head, 9 * pulse, 9 * pulse);
    p.setBrush(m_color);
    p.drawEllipse(head, 3.5, 3.5);

    // label + current value
    p.setPen(QColor(230, 237, 243));
    p.setFont(QFont("monospace", 11, QFont::Bold));
    p.drawText(QRect(8, 6, width() - 16, 20), Qt::AlignLeft,
               QString("%1  %2 tok/s").arg(m_label).arg(QString::number(m_points.last().second, 'f', 1)));

    // static data, lower-left corner
    if (!m_staticInfo.isEmpty()) {
        p.setPen(QColor(139, 150, 165));
        p.setFont(QFont("monospace", 9));
        p.drawText(QRect(8, height() - 62, width() - 16, 58), Qt::AlignLeft | Qt::AlignBottom, m_staticInfo);
    }
}

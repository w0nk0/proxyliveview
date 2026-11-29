#include "graph.hpp"
#include <QPainter>
#include <QPainterPath>
#include <QFont>
#include <QtMath>

Graph::Graph(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(120);
    setAttribute(Qt::WA_OpaquePaintEvent);
}

void Graph::setSeries(const QVector<double>& values, const QColor& color, const QString& label) {
    m_values = values;
    m_color = color;
    m_label = label;
    update();
}

void Graph::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(22, 27, 34));
    if (m_values.size() < 2) {
        p.setPen(QColor(139, 150, 165));
        p.setFont(QFont("monospace", 10));
        p.drawText(rect(), Qt::AlignCenter, "waiting for data…");
        return;
    }
    double max = m_max > 0 ? m_max : 1.0;
    for (double v : m_values) max = qMax(max, v);
    max *= 1.15;

    // grid
    p.setPen(QPen(QColor(38, 45, 56), 1));
    for (int i = 1; i <= 4; ++i) {
        int y = height() * i / 5;
        p.drawLine(0, y, width(), y);
    }

    int n = m_values.size();
    auto x = [&](int i) { return (double)i / (n - 1) * width(); };
    auto y = [&](double v) { return height() - (v / max) * (height() - 24) - 8; };

    // area fill
    QPainterPath area;
    area.moveTo(0, height());
    for (int i = 0; i < n; ++i) area.lineTo(x(i), y(m_values[i]));
    area.lineTo(width(), height());
    area.closeSubpath();
    QLinearGradient grad(0, 0, 0, height());
    grad.setColorAt(0, QColor(m_color.red(), m_color.green(), m_color.blue(), 90));
    grad.setColorAt(1, QColor(m_color.red(), m_color.green(), m_color.blue(), 5));
    p.fillPath(area, grad);

    // line
    QPainterPath line;
    line.moveTo(x(0), y(m_values[0]));
    for (int i = 1; i < n; ++i) line.lineTo(x(i), y(m_values[i]));
    p.setPen(QPen(m_color, 2));
    p.drawPath(line);

    // local extrema annotations
    p.setFont(QFont("monospace", 8));
    for (int i = 1; i < n - 1; ++i) {
        double v = m_values[i];
        bool isMax = v > m_values[i-1] && v > m_values[i+1];
        bool isMin = v < m_values[i-1] && v < m_values[i+1];
        if (!isMax && !isMin) continue;
        QPointF pt(x(i), y(v));
        p.setPen(QPen(isMax ? QColor(63,185,80) : QColor(88,166,255), 1));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(pt, 3, 3);
        p.setPen(QColor(230,237,243));
        QString txt = QString("%1 %2").arg(isMax ? "max" : "min").arg(QString::number(v, 'f', 1));
        QRectF tr(pt.x() - 30, isMax ? pt.y() - 18 : pt.y() + 8, 60, 14);
        p.drawText(tr, Qt::AlignCenter, txt);
    }

    // glowing head dot
    double pulse = 0.6 + 0.4 * qSin(m_t * 4.0);
    QPointF head(x(n - 1), y(m_values[n - 1]));
    p.setBrush(QColor(m_color.red(), m_color.green(), m_color.blue(), int(120 * pulse)));
    p.setPen(Qt::NoPen);
    p.drawEllipse(head, 9 * pulse, 9 * pulse);
    p.setBrush(m_color);
    p.drawEllipse(head, 3.5, 3.5);

    // label + current value
    p.setPen(QColor(230, 237, 243));
    p.setFont(QFont("monospace", 11, QFont::Bold));
    p.drawText(QRect(8, 6, width() - 16, 20), Qt::AlignLeft,
               QString("%1  %2 tok/s").arg(m_label).arg(QString::number(m_values.last(), 'f', 1)));

    // static data, lower-left corner
    if (!m_staticInfo.isEmpty()) {
        p.setPen(QColor(139, 150, 165));
        p.setFont(QFont("monospace", 9));
        p.drawText(QRect(8, height() - 62, width() - 16, 58), Qt::AlignLeft | Qt::AlignBottom, m_staticInfo);
    }
}

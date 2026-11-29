#pragma once
#include <QWidget>
#include <QVector>
#include <QColor>

// Rolling line chart of a numeric series.
class Graph : public QWidget {
    Q_OBJECT
public:
    explicit Graph(QWidget* parent = nullptr);
    void setSeries(const QVector<QPair<double, double>>& points, const QColor& color, const QString& label);
    void setMax(double max) { m_max = max; }
    void setAnimTime(double t) { m_t = t; update(); }
    void setStaticInfo(const QString& text) { m_staticInfo = text; update(); }
    void setTopWords(const QString& text) { m_topWords = text; update(); }

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    QVector<QPair<double, double>> m_points;
    QColor m_color = QColor(63, 185, 80);
    QString m_label;
    double m_max = 0;
    double m_t = 0;
    QString m_staticInfo;
    QString m_topWords;
};

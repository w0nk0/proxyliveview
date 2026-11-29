#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QJsonObject>
#include <QJsonArray>
#include <QString>

// Polls http://localhost:8181/stats and /metrics, emits parsed JSON.
class Poller : public QObject {
    Q_OBJECT
public:
    explicit Poller(QObject* parent = nullptr);
    void setBaseUrl(const QString& url) { m_base = url; }
    QString baseUrl() const { return m_base; }
    void start();
    void stop();

signals:
    void statsReady(const QJsonObject& stats);
    void metricsReady(const QJsonObject& metrics);
    void error(const QString& msg);

private slots:
    void tick();

private:
    void fetch(const QString& path, bool metrics);
    QString m_base = "http://localhost:8181";
    QNetworkAccessManager m_net;
    QTimer m_timer;
    bool m_busy = false;
};

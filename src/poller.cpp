#include "poller.hpp"
#include <QJsonDocument>
#include <QUrl>

Poller::Poller(QObject* parent) : QObject(parent) {
    m_timer.setInterval(300);
    connect(&m_timer, &QTimer::timeout, this, &Poller::tick);
}

void Poller::start() { m_timer.start(); tick(); }
void Poller::stop() { m_timer.stop(); }

void Poller::tick() {
    if (m_busy) return;
    m_busy = true;
    fetch("/stats?window=60", false);
    fetch("/metrics", true);
}

void Poller::fetch(const QString& path, bool metrics) {
    QNetworkRequest req(QUrl(m_base + path));
    req.setRawHeader("Cache-Control", "no-cache");
    QNetworkReply* r = m_net.get(req);
    connect(r, &QNetworkReply::finished, this, [this, r, metrics]() {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError) {
            emit error(r->errorString());
            m_busy = false;
            return;
        }
        QJsonDocument doc = QJsonDocument::fromJson(r->readAll());
        if (!doc.isObject()) { emit error("bad json"); m_busy = false; return; }
        if (metrics) emit metricsReady(doc.object());
        else emit statsReady(doc.object());
        m_busy = false;
    });
}

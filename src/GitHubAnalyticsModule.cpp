/*
 * morfAnalytics
 * Copyright (C) 2026 morfredus
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "morfanalytics/GitHubAnalyticsModule.h"
#include "morfanalytics/data/GitHubStore.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkDatagram>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUdpSocket>
#include <QHostAddress>
#include <QUrl>

namespace morfanalytics {

GitHubAnalyticsModule::GitHubAnalyticsModule(const QString& id, QStringList collectors,
                                             QString dbPath, int intervalMs,
                                             quint16 discoveryUdpPort, bool discoveryEnabled,
                                             QObject* parent)
    : IModule(id, QStringLiteral("github"), parent),
      m_collectors(std::move(collectors)),
      m_dbPath(std::move(dbPath)),
      m_intervalMs(intervalMs > 0 ? intervalMs : 300000),
      m_discoveryPort(discoveryUdpPort),
      m_discoveryEnabled(discoveryEnabled) {}

GitHubAnalyticsModule::~GitHubAnalyticsModule() { stop(); }

bool GitHubAnalyticsModule::start() {
    m_store = std::make_unique<GitHubStore>(m_dbPath);
    if (!m_store->open()) {
        m_lastError = QStringLiteral("stockage indisponible : ") + m_store->lastError();
        m_store.reset();
        return true;
    }
    if (m_discoveryEnabled) {
        m_beacon = new QUdpSocket(this);
        if (m_beacon->bind(QHostAddress::AnyIPv4, m_discoveryPort,
                           QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
            connect(m_beacon, &QUdpSocket::readyRead, this, &GitHubAnalyticsModule::onBeaconDatagram);
        } else {
            m_lastError = QStringLiteral("écoute beacon impossible");
            m_beacon->deleteLater();
            m_beacon = nullptr;
        }
    }
    m_timer = new QTimer(this);
    m_timer->setInterval(m_intervalMs);
    connect(m_timer, &QTimer::timeout, this, &GitHubAnalyticsModule::poll);
    m_timer->start();
    return true;
}

void GitHubAnalyticsModule::stop() {
    // Invalide les rappels en vol puis coupe la requete courante : plus aucun rappel
    // ne touchera le magasin ferme ci-dessous.
    ++m_generation;
    m_polling = false;
    m_collectorQueue.clear(); m_sourceQueue.clear(); m_objectQueue.clear();
    if (m_reply) m_reply->abort();
    if (m_timer) { m_timer->stop(); m_timer->deleteLater(); m_timer = nullptr; }
    if (m_beacon) { m_beacon->close(); m_beacon->deleteLater(); m_beacon = nullptr; }
    m_store.reset();
}

QJsonObject GitHubAnalyticsModule::statusJson() const {
    return QJsonObject{
        {QStringLiteral("collectors"), m_collectors.size() + m_discovered.size()},
        {QStringLiteral("imported"), m_imported},
        {QStringLiteral("last_error"), m_lastError},
        {QStringLiteral("store"), m_store && m_store->isOpen()},
    };
}

QJsonObject GitHubAnalyticsModule::overview(const QString& repo, const QString& fromDay,
                                            const QString& toDay) const {
    if (!m_store)
        return QJsonObject{{QStringLiteral("error"), m_lastError.isEmpty()
            ? QStringLiteral("magasin GitHub indisponible") : m_lastError}};
    QJsonObject o = m_store->overview(repo, fromDay, toDay);
    if (!m_lastError.isEmpty())
        o[QStringLiteral("last_error")] = m_lastError;
    return o;
}

QJsonObject GitHubAnalyticsModule::repository(const QString& fullName) const {
    return m_store ? m_store->repository(fullName) : QJsonObject{};
}

QStringList GitHubAnalyticsModule::activeCollectors() const {
    QStringList all = m_collectors;
    for (auto it = m_discovered.constBegin(); it != m_discovered.constEnd(); ++it)
        if (!all.contains(it.key()))
            all << it.key();
    return all;
}

void GitHubAnalyticsModule::onBeaconDatagram() {
    if (!m_beacon) return;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    while (m_beacon->hasPendingDatagrams()) {
        const QNetworkDatagram dg = m_beacon->receiveDatagram();
        const QJsonObject o = QJsonDocument::fromJson(dg.data()).object();
        bool collection = false;
        bool github = false;
        for (const QJsonValue& c : o.value(QStringLiteral("capabilities")).toArray()) {
            if (c.toString() == QLatin1String("collection")) collection = true;
            if (c.toString() == QLatin1String("github-traffic")) github = true;
        }
        // On exige la capacite de collecte ; github-traffic est un bonus (connecteur present).
        if (!collection)
            continue;
        const int port = o.value(QStringLiteral("status_port")).toInt();
        if (port <= 0) continue;
        QString ip = dg.senderAddress().toString();
        if (ip.startsWith(QLatin1String("::ffff:")))
            ip = ip.mid(ip.lastIndexOf(QLatin1Char(':')) + 1);
        Q_UNUSED(github);
        m_discovered.insert(QStringLiteral("http://%1:%2").arg(ip).arg(port), now);
    }
}

void GitHubAnalyticsModule::get(const QString& url, int timeoutMs,
                                std::function<void(int, QByteArray)> done) {
    if (!m_nam) m_nam = new QNetworkAccessManager(this);
    QNetworkRequest req{QUrl(url)};
    req.setTransferTimeout(timeoutMs);
    QNetworkReply* reply = m_nam->get(req);
    m_reply = reply;
    const quint64 gen = m_generation;
    connect(reply, &QNetworkReply::finished, this, [this, reply, gen, done = std::move(done)] {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        reply->deleteLater();
        if (gen != m_generation)   // stop() est passe par la : on abandonne
            return;
        done(status, body);
    });
}

void GitHubAnalyticsModule::poll() {
    // SiteWatch fait foi et POUSSE la verite consolidee. Ce tirage n'est qu'un REPLI
    // quand SiteWatch est reste ferme : on lit seulement les objets que le collecteur
    // n'a pas encore vu consommes (consumed=false), sans jamais ecraser un jour deja
    // connu ; la prochaine publication de SiteWatch purge ce repli (zero doublon).
    // Un tirage encore en cours (collecteur lent) n'est jamais double par le suivant.
    if (!m_store || m_polling)
        return;
    m_polling = true;
    m_collectorQueue = activeCollectors();
    nextCollector();
}

void GitHubAnalyticsModule::endPoll() {
    m_polling = false;
    m_collectorQueue.clear(); m_sourceQueue.clear(); m_objectQueue.clear();
}

void GitHubAnalyticsModule::nextCollector() {
    if (!m_store || m_collectorQueue.isEmpty()) { endPoll(); return; }
    importFrom(m_collectorQueue.takeFirst());
}

bool GitHubAnalyticsModule::ingestAuthority(const QJsonObject& payload) {
    if (!m_store)
        return false;
    if (!m_store->ingestAuthority(payload)) {
        m_lastError = m_store->lastError();
        return false;
    }
    ++m_imported;
    m_lastError.clear();
    return true;
}

bool GitHubAnalyticsModule::deleteRepository(const QString& fullName) {
    if (!m_store || !m_store->deleteRepository(fullName)) {
        if (m_store) m_lastError = m_store->lastError();
        return false;
    }
    return true;
}

QStringList GitHubAnalyticsModule::repositoryNames() const {
    QStringList out;
    if (!m_store) return out;
    for (const QJsonValue& v : m_store->overview().value(QStringLiteral("repos")).toArray())
        out << v.toObject().value(QStringLiteral("full_name")).toString();
    return out;
}

void GitHubAnalyticsModule::importFrom(const QString& baseUrl) {
    m_base = baseUrl;
    get(baseUrl + QStringLiteral("/sources"), 8000, [this, baseUrl](int status, QByteArray body) {
        if (status != 200) {
            m_lastError = QStringLiteral("collecteur injoignable : %1").arg(baseUrl);
            nextCollector();   // un collecteur muet ne bloque pas les suivants
            return;
        }
        m_sourceQueue.clear();
        const QJsonObject sources = QJsonDocument::fromJson(body).object();
        for (const QJsonValue& v : sources.value(QStringLiteral("sources")).toArray()) {
            const QJsonObject s = v.toObject();
            if (s.value(QStringLiteral("connector")).toString() != QLatin1String("github-traffic"))
                continue;
            m_sourceQueue << QString::fromUtf8(QUrl::toPercentEncoding(
                s.value(QStringLiteral("source_id")).toString()));
        }
        nextSource();
    });
}

void GitHubAnalyticsModule::nextSource() {
    if (!m_store || m_sourceQueue.isEmpty()) { nextCollector(); return; }
    const QString enc = m_sourceQueue.takeFirst();
    get(m_base + QStringLiteral("/sources/") + enc + QStringLiteral("/objects"), 8000,
        [this](int, QByteArray body) {
            m_objectQueue.clear();
            for (const QJsonValue& ov : QJsonDocument::fromJson(body).object()
                                            .value(QStringLiteral("objects")).toArray()) {
                const QJsonObject o = ov.toObject();
                const QString oid = o.value(QStringLiteral("object_id")).toString();
                if (oid.isEmpty() || m_store->hasObject(oid))
                    continue;
                // Consomme = SiteWatch le detient deja : il arrivera par sa publication.
                if (o.value(QStringLiteral("consumed")).toBool())
                    continue;
                m_objectQueue << oid;
            }
            nextObject();
        });
}

void GitHubAnalyticsModule::nextObject() {
    if (!m_store || m_objectQueue.isEmpty()) { nextSource(); return; }
    const QString oid = m_objectQueue.takeFirst();
    get(m_base + QStringLiteral("/objects/") + QString::fromUtf8(QUrl::toPercentEncoding(oid)), 20000,
        [this, oid](int status, QByteArray raw) {
            if (status == 200) {
                const QJsonObject snap = QJsonDocument::fromJson(raw).object();
                if (snap.value(QStringLiteral("contract")).toString() == QLatin1String("github-traffic/1")) {
                    if (m_store->importSnapshot(oid, snap, true))
                        ++m_imported;
                    else
                        m_lastError = m_store->lastError();
                }
            }
            nextObject();
        });
}

} // namespace morfanalytics

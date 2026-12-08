/*
 * morfAnalytics
 * Copyright (C) 2026 morfredus
 * SPDX-License-Identifier: GPL-3.0-only
 */

#pragma once
#include "morfanalytics/IModule.h"

#include <QHash>
#include <QPointer>
#include <QJsonObject>
#include <QStringList>
#include <functional>
#include <memory>

class QTimer;
class QNetworkAccessManager;
class QNetworkReply;
class QUdpSocket;

namespace morfanalytics {

class GitHubStore;

// Domaine GitHub : recoit la verite consolidee de SiteWatch (POST /github/ingest).
// Ne lit ni GitHub ni morfCollector.
class GitHubAnalyticsModule : public IModule {
    Q_OBJECT
public:
    GitHubAnalyticsModule(const QString& id, QStringList collectors, QString dbPath,
                          int intervalMs, quint16 discoveryUdpPort, bool discoveryEnabled,
                          QObject* parent = nullptr);
    ~GitHubAnalyticsModule() override;

    bool start() override;
    void stop() override;
    QJsonObject statusJson() const override;

    QJsonObject overview(const QString& repo = {}, const QString& fromDay = {},
                         const QString& toDay = {}) const;
    QJsonObject repository(const QString& fullName) const;
    bool ingestAuthority(const QJsonObject& payload);
    bool deleteRepository(const QString& fullName);
    QStringList repositoryNames() const;

private slots:
    void poll();
    void onBeaconDatagram();

private:
    QStringList activeCollectors() const;
    // Tirage de repli ASYNCHRONE : une seule requete en vol a la fois, chainee par des
    // rappels. Aucune boucle d'evenements imbriquee : le service reste reactif
    // (/healthz, pages) pendant qu'un collecteur lent ou injoignable repond.
    void get(const QString& url, int timeoutMs, std::function<void(int, QByteArray)> done);
    void nextCollector();
    void importFrom(const QString& baseUrl);
    void nextSource();
    void nextObject();
    void endPoll();

    QStringList m_collectors;
    QString     m_dbPath;
    int         m_intervalMs = 300000;
    quint16     m_discoveryPort = 45454;
    bool        m_discoveryEnabled = true;
    QString     m_lastError;
    int         m_imported = 0;
    QHash<QString, qint64> m_discovered;
    std::unique_ptr<GitHubStore> m_store;
    QTimer* m_timer = nullptr;
    QUdpSocket* m_beacon = nullptr;

    // Etat du tirage en cours (voir poll()).
    QNetworkAccessManager* m_nam = nullptr;
    QPointer<QNetworkReply> m_reply;
    bool        m_polling = false;
    quint64     m_generation = 0;      // change a stop() : les rappels en vol s'abandonnent
    QStringList m_collectorQueue;      // collecteurs restant a interroger
    QString     m_base;                // collecteur en cours
    QStringList m_sourceQueue;         // sources github-traffic (ids encodes) restantes
    QStringList m_objectQueue;         // objets a importer (ids bruts) restants
};

} // namespace morfanalytics

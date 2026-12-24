/*
 * morfAnalytics
 * Copyright (C) 2026 morfredus
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "morfanalytics/HttpServer.h"
#include <morfbeacon/PortAllocator.h>
#include "morfanalytics/HttpGuards.h"
#include "morfanalytics/ModuleRegistry.h"
#include "morfanalytics/AnalyticsModule.h"
#include "morfanalytics/StatePaths.h"
#include "morfanalytics/Version.h"
#include "morfanalytics/SelfDescription.h"
#include "morfanalytics/pages/PortalPage.h"
#include "morfanalytics/pages/MeteoHubPage.h"
#include "morfanalytics/pages/MeteoGraphsPage.h"
#include "morfanalytics/pages/SiteWatchPage.h"
#include "morfanalytics/pages/SiteWatchSettingsPage.h"
#include "morfanalytics/analysis/SiteWatchInsights.h"
#include "morfanalytics/pages/PhotoPage.h"
#include "morfanalytics/pages/WorldOutline.h"
#include "morfanalytics/pages/MonitorPage.h"
#include "morfanalytics/PhotoAnalyticsModule.h"
#include "morfanalytics/MonitorModule.h"
#include "morfanalytics/GitHubAnalyticsModule.h"
#include "morfanalytics/pages/GitHubPage.h"
#include "morfanalytics/pages/GitHubSettingsPage.h"
#include "morfanalytics/pages/Theme.h"

#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QHostAddress>
#include <QHostInfo>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QDateTime>
#include <QUrl>
#include <QUrlQuery>
#include <QSettings>
#include <QSqlQuery>
#include <QSqlError>
#include <QFileInfo>
#include <QDir>
#include <QUuid>
#include <QLocale>
#include <QPair>
#include <QVector>
#include <QStringList>
#include <QDate>

#include <algorithm>
#include <cmath>
#include <utility>

namespace morfanalytics {

namespace {
// Les rapports SiteWatch peuvent contenir des classements et des séries
// journalières. Une limite d'un mégaoctet reste protectrice sur le réseau local
// tout en acceptant les rapports produits par les versions antérieures.
constexpr int kMaxRequestBytes = 1024 * 1024;
// Plafond de connexions ouvertes et delai pour recevoir une requete complete.
constexpr int kMaxConnections = 64;
constexpr int kRequestTimeoutMs = 15000;

QByteArray toJson(const QJsonObject& o) {
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

int contentLength(const QByteArray& headerBlock) {
    for (const QByteArray& line : headerBlock.split('\n')) {
        const QByteArray l = line.trimmed();
        if (l.toLower().startsWith("content-length:"))
            return l.mid(l.indexOf(':') + 1).trimmed().toInt();
    }
    return 0;
}

// Qt peut envoyer la forme absolue (http://host/path) ; un slash final casse
// la comparaison exacte des routes POST.
QByteArray canonicalPath(QByteArray rawPath) {
    const int q = rawPath.indexOf('?');
    if (q >= 0)
        rawPath = rawPath.left(q);
    if (rawPath.startsWith("http://") || rawPath.startsWith("https://")) {
        const int scheme = rawPath.indexOf("://");
        const int slash = rawPath.indexOf('/', scheme + 3);
        rawPath = slash >= 0 ? rawPath.mid(slash) : QByteArray("/");
    }
    while (rawPath.size() > 1 && rawPath.endsWith('/'))
        rawPath.chop(1);
    return rawPath;
}

// Fenêtre temporelle demandée par l'onglet Graphiques, en secondes epoch.
// Deux formes acceptées :
//   - `from` + `to` : période de consultation choisie librement (jour + heure) ;
//   - `hours`       : période glissante [maintenant - hours, maintenant] (défaut 24 h).
// Une période libre invalide (vide, inversée, plus courte que 5 min) retombe sur la
// forme glissante plutôt que de renvoyer une erreur : le graphe reste lisible.
// L'étendue est plafonnée à un an pour borner la lecture du cache sur le Pi.
void resolveWindow(const QByteArray& rawPath, qint64* from, qint64* to) {
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    int hours = 24;
    qint64 f = 0, t = 0;
    const int qm = rawPath.indexOf('?');
    if (qm >= 0) {
        const QUrlQuery q(QString::fromUtf8(rawPath.mid(qm + 1)));
        const int h = q.queryItemValue(QStringLiteral("hours")).toInt();
        if (h > 0) hours = h;
        f = q.queryItemValue(QStringLiteral("from")).toLongLong();
        t = q.queryItemValue(QStringLiteral("to")).toLongLong();
    }
    constexpr qint64 kMinSpan = 5 * 60;
    constexpr qint64 kMaxSpan = 366LL * 24 * 3600;
    if (f > 0 && t - f >= kMinSpan) {
        *to = t;
        *from = (t - f > kMaxSpan) ? t - kMaxSpan : f;
        return;
    }
    *to = now;
    *from = now - static_cast<qint64>(hours) * 3600;
}
} // namespace

HttpServer::HttpServer(ServiceConfig config, ModuleRegistry* registry, QObject* parent)
    : QObject(parent),
      m_config(std::move(config)),
      m_registry(registry),
      m_server(new QTcpServer(this)) {
    openSiteWatchStore();
    loadSiteWatchReports();
    // Alertes SiteWatch : evaluees a chaque rapport recu, mais le SILENCE de SiteWatch ne
    // produit aucun rapport. Une evaluation periodique est donc la seule facon de le voir.
    m_alertTimer = new QTimer(this);
    m_alertTimer->setInterval(60 * 60 * 1000);
    connect(m_alertTimer, &QTimer::timeout, this, &HttpServer::evaluateAllSiteWatchAlerts);
    m_alertTimer->start();
    QTimer::singleShot(20000, this, &HttpServer::evaluateAllSiteWatchAlerts);
    connect(m_server, &QTcpServer::newConnection, this, &HttpServer::onNewConnection);
}

HttpServer::~HttpServer() {
    closeSiteWatchStore();
}

bool HttpServer::openSiteWatchStore() {
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        m_siteWatchStoreError = QStringLiteral("pilote QSQLITE indisponible");
        return false;
    }

    // Vide => etat sous /var/lib (StateDirectory), jamais /opt (voir StatePaths.h).
    const QString swDir = m_config.siteWatchCacheDir.isEmpty()
                              ? stateDir() : m_config.siteWatchCacheDir;
    const QString dbPath = QDir(swDir).filePath(QStringLiteral("sitewatch-history.sqlite"));
    if (!QDir().mkpath(QFileInfo(dbPath).absolutePath())) {
        m_siteWatchStoreError = QStringLiteral("impossible de créer %1").arg(swDir);
        return false;
    }

    m_siteWatchConnectionName = QStringLiteral("morfanalytics-sitewatch-%1")
        .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    m_siteWatchDb = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_siteWatchConnectionName);
    m_siteWatchDb.setDatabaseName(dbPath);
    if (!m_siteWatchDb.open()) {
        m_siteWatchStoreError = m_siteWatchDb.lastError().text();
        return false;
    }

    // Tables, migrations et reglages : tout est dans SiteWatchAlertStore (testable seul).
    m_alerts = std::make_unique<SiteWatchAlertStore>(m_siteWatchDb);
    if (!m_alerts->ensureSchema()) {
        m_siteWatchStoreError = m_alerts->lastError();
        closeSiteWatchStore();
        return false;
    }
    return true;
}

void HttpServer::closeSiteWatchStore() {
    m_alerts.reset();   // avant la fermeture de la connexion qu'il utilise
    if (m_siteWatchDb.isOpen()) m_siteWatchDb.close();
    m_siteWatchDb = QSqlDatabase();
    if (!m_siteWatchConnectionName.isEmpty() && QSqlDatabase::contains(m_siteWatchConnectionName))
        QSqlDatabase::removeDatabase(m_siteWatchConnectionName);
    m_siteWatchConnectionName.clear();
}

bool HttpServer::saveSiteWatchReport(const QJsonObject& report) {
    if (!m_siteWatchDb.isOpen()) return false;
    QSqlQuery q(m_siteWatchDb);
    q.prepare(QStringLiteral("INSERT INTO sitewatch_report(site_id, site_label, received_at, payload) "
                             "VALUES(?, ?, ?, ?)"));
    q.addBindValue(report.value("site_id").toString());
    q.addBindValue(report.value("site_label").toString());
    q.addBindValue(static_cast<qint64>(report.value("received_at").toDouble()));
    q.addBindValue(QJsonDocument(report).toJson(QJsonDocument::Compact));
    if (q.exec()) return true;
    m_siteWatchStoreError = q.lastError().text();
    return false;
}

QJsonArray HttpServer::siteWatchReports() const {
    QJsonArray reports;
    if (m_siteWatchDb.isOpen()) {
        // La page Web lit la base, pas un instantané mémoire : un redémarrage du
        // service ou une longue période d'analyse ne peut donc pas masquer les
        // synthèses déjà historisées.
        QSqlQuery q(m_siteWatchDb);
        if (q.exec(QStringLiteral("SELECT payload FROM sitewatch_report WHERE id IN "
                                  "(SELECT MAX(id) FROM sitewatch_report GROUP BY site_id) "
                                  "ORDER BY received_at DESC"))) {
            while (q.next()) {
                const QJsonObject report = QJsonDocument::fromJson(q.value(0).toByteArray()).object();
                if (!report.isEmpty()) reports.append(report);
            }
            return reports;
        }
    }
    // Compatibilité seulement si une ancienne synthèse QSettings est en cours
    // de migration ou si SQLite n'est pas disponible au démarrage.
    for (const QJsonObject& report : m_siteWatchReports) reports.append(report);
    return reports;
}

QJsonArray HttpServer::siteWatchHistory(const QString& siteId, int limit) const {
    QJsonArray reports;
    if (!m_siteWatchDb.isOpen() || siteId.isEmpty()) return reports;
    QSqlQuery q(m_siteWatchDb);
    q.prepare(QStringLiteral("SELECT payload FROM sitewatch_report WHERE site_id = ? "
                             "ORDER BY received_at DESC LIMIT ?"));
    q.addBindValue(siteId);
    q.addBindValue(qBound(1, limit, 365));
    if (!q.exec()) return reports;
    while (q.next()) {
        const QJsonObject report = QJsonDocument::fromJson(q.value(0).toByteArray()).object();
        if (!report.isEmpty()) reports.append(report);
    }
    return reports;
}

void HttpServer::loadSiteWatchReports() {
    if (m_siteWatchDb.isOpen()) {
        QSqlQuery q(m_siteWatchDb);
        if (q.exec(QStringLiteral("SELECT payload FROM sitewatch_report WHERE id IN "
                                  "(SELECT MAX(id) FROM sitewatch_report GROUP BY site_id)"))) {
            while (q.next()) {
                const QJsonObject report = QJsonDocument::fromJson(q.value(0).toByteArray()).object();
                const QString siteId = report.value("site_id").toString();
                if (!siteId.isEmpty()) m_siteWatchReports.insert(siteId, report);
            }
        }
    }

    // Migration transparente de l'ancien état QSettings, puis abandon de ce
    // stockage limité : SQLite garde chaque analyse et non seulement la dernière.
    const QJsonArray legacy = QJsonDocument::fromJson(
        QSettings("morfSystem", "morfAnalytics").value("sitewatch/reports").toByteArray()).array();
    if (m_siteWatchReports.isEmpty() && !legacy.isEmpty()) {
        for (const QJsonValue& value : legacy) {
            const QJsonObject report = value.toObject();
            const QString siteId = report.value("site_id").toString();
            if (siteId.isEmpty()) continue;
            m_siteWatchReports.insert(siteId, report);
            saveSiteWatchReport(report);
        }
    }
}

bool HttpServer::start() {
    if (m_config.httpPort == 0)
        return false;
    m_uptime.start();
    QHostAddress addr(m_config.bindAddress);
    if (addr.isNull())
        addr = QHostAddress(QHostAddress::AnyIPv4);
    // Port prefere occupe : prendre le suivant, l'annonce morfBeacon porte le port reel.
    return morfbeacon::listenPreferred(*m_server, addr, m_config.httpPort);
}

void HttpServer::stop()            { m_server->close(); }
bool HttpServer::isListening() const { return m_server->isListening(); }
quint16 HttpServer::port() const   { return m_server->isListening() ? m_server->serverPort() : 0; }

void HttpServer::onNewConnection() {
    while (m_server->hasPendingConnections()) {
        QTcpSocket* sock = m_server->nextPendingConnection();
        // Plafond de connexions simultanees : des sockets ouverts sans rien envoyer
        // (ou en-tetes jamais finis) ne doivent pas epuiser les descripteurs du Pi.
        if (m_openSockets >= kMaxConnections) {
            sock->abort();
            sock->deleteLater();
            continue;
        }
        ++m_openSockets;
        connect(sock, &QObject::destroyed, this, [this]() { --m_openSockets; });
        // Delai d'inactivite : une requete doit arriver COMPLETE dans ce delai, sinon
        // la connexion est coupee (client lent ou malveillant, en-tetes partiels).
        // `sock` sert de contexte : socket detruit => timer annule.
        QTimer::singleShot(kRequestTimeoutMs, sock, [sock]() {
            if (!sock->property("started").toBool()) sock->abort();
        });
        connect(sock, &QTcpSocket::readyRead, this, [this, sock]() { onSocketReadyRead(sock); });
        // Destruction différée si une requête est EN COURS sur ce socket. Certaines
        // routes attendent le réseau dans une boucle d'événements imbriquée
        // (/photo/data interroge morfPhoto, le module GitHub son collecteur) : si le
        // navigateur ferme la connexion pendant cette attente (changement de page),
        // un deleteLater immédiat est exécuté DANS la boucle imbriquée, et la réponse
        // finale s'écrit sur un socket libéré (segfault reproduit : ouvrir /photo puis
        // changer de page). Le socket est alors détruit à la fin de la requête.
        connect(sock, &QTcpSocket::disconnected, sock, [sock]() {
            if (sock->property("busy").toBool()) sock->setProperty("closed", true);
            else sock->deleteLater();
        });
    }
}

void HttpServer::onSocketReadyRead(QTcpSocket* sock) {
    // Requete deja en cours de traitement sur ce socket (boucle imbriquee d'une route
    // lourde) : ne rien lire ni relancer, la reponse partira a la fin du traitement.
    if (sock->property("busy").toBool() || sock->property("started").toBool())
        return;
    QByteArray buf = sock->property("buf").toByteArray();
    buf += sock->readAll();

    const int headerEnd = buf.indexOf("\r\n\r\n");
    if (headerEnd < 0) {
        if (buf.size() > kMaxRequestBytes) { sock->abort(); return; }
        sock->setProperty("buf", buf);
        return;
    }

    const QByteArray headerBlock = buf.left(headerEnd);
    const int needed = contentLength(headerBlock);
    const int bodyStart = headerEnd + 4;
    if (needed < 0 || needed > kMaxRequestBytes) { sock->abort(); return; }
    if (buf.size() - bodyStart < needed) {
        if (buf.size() > kMaxRequestBytes) { sock->abort(); return; }
        sock->setProperty("buf", buf);
        return;
    }

    const int lineEnd = buf.indexOf("\r\n");
    const QList<QByteArray> parts = buf.left(lineEnd).split(' ');
    const QByteArray method = parts.value(0);
    const QByteArray path   = parts.value(1);
    const QByteArray body   = buf.mid(bodyStart, needed);

    sock->setProperty("buf", QByteArray());
    sock->setProperty("started", true);   // requete complete : le delai d'inactivite ne s'applique plus

    // CSRF : refuser une ecriture venue d'une autre origine (voir HttpGuards.h).
    if (isCrossOriginWrite(method, headerBlock)) {
        reply(sock, 403, "Forbidden", "{\"error\":\"cross_origin_forbidden\"}");
        return;
    }

    // Routes LOURDES : elles attendent le reseau dans une boucle d'evenements imbriquee
    // (test de notification, destinations morfNotify, dataset morfPhoto). Pendant cette
    // attente le serveur traite d'autres requetes ; en empiler plusieurs imbriquerait les
    // boucles sans borne. Une seule a la fois, les suivantes recoivent 503 + Retry-After.
    const QByteArray canon = canonicalPath(path);
    const bool heavy = canon == "/sitewatch/config/test" || canon == "/sitewatch/config/targets"
        || (canon == "/photo/data" && path.contains("source"));
    if (heavy && m_heavyBusy) {
        reply(sock, 503, "Service Unavailable", "{\"error\":\"busy\",\"retry\":true}");
        return;
    }
    if (heavy) m_heavyBusy = true;
    sock->setProperty("busy", true);
    handleRequest(sock, method, path, body);
    sock->setProperty("busy", false);
    if (heavy) m_heavyBusy = false;
    // Client parti pendant le traitement : la destruction avait été différée.
    if (sock->property("closed").toBool()) sock->deleteLater();
}

void HttpServer::handleRequest(QTcpSocket* sock, const QByteArray& method,
                               const QByteArray& rawPath, const QByteArray& body) {
    const QByteArray path = canonicalPath(rawPath);
    int        code   = 200;
    QByteArray reason = "OK";
    QByteArray out;

    // ---- Analyse a la demande (POST), servie par AnalyticsModule -------------
    if (path == "/sitewatch/ingest") {
        if (method != "POST") { code = 405; reason = "Method Not Allowed"; out = "{\"error\":\"use POST /sitewatch/ingest\"}"; }
        else out = handleSiteWatchPost(body, code, reason);
    } else if (path == "/github/ingest") {
        if (method != "POST") { code = 405; reason = "Method Not Allowed"; out = "{\"error\":\"use POST /github/ingest\"}"; }
        else out = handleGitHubIngest(body, code, reason);
    } else if (path == "/sitewatch/config") {
        if (method == "POST") out = handleSiteWatchConfigPost(body, code, reason);
        else out = siteWatchConfigJson();
    } else if (path == "/sitewatch/config/mute") {
        if (method != "POST") { code = 405; reason = "Method Not Allowed"; out = "{\"error\":\"use POST\"}"; }
        else out = handleSiteWatchMutePost(body, code, reason);
    } else if (path == "/github/config") {
        if (method == "POST") out = handleGitHubConfigPost(body, code, reason);
        else out = githubConfigJson();
    } else if (path == "/github/config/mute") {
        if (method != "POST") { code = 405; reason = "Method Not Allowed"; out = "{\"error\":\"use POST\"}"; }
        else out = handleGitHubMutePost(body, code, reason);
    } else if (path == "/github/delete") {
        if (method != "POST") { code = 405; reason = "Method Not Allowed"; out = "{\"error\":\"use POST\"}"; }
        else out = handleGitHubDeletePost(body, code, reason);
    } else if (path == "/sitewatch/delete") {
        if (method != "POST") { code = 405; reason = "Method Not Allowed"; out = "{\"error\":\"use POST\"}"; }
        else out = handleSiteWatchDeletePost(body, code, reason);
    } else if (path == "/sitewatch/config/test") {
        if (method != "POST") { code = 405; reason = "Method Not Allowed"; out = "{\"error\":\"use POST\"}"; }
        else out = handleSiteWatchTestPost(body);
    } else if (path == "/sitewatch/config/targets") {
        out = siteWatchTargetsJson();
    } else if (path == "/analyze") {
        if (method != "POST") {
            code = 405; reason = "Method Not Allowed";
            out = "{\"error\":\"use POST /analyze\"}";
        } else {
            out = handleAnalyzePost(body, code, reason);
        }
    }
    // ---- Nettoyage du cache local (POST) ---------------------------------
    // N'agit QUE sur la copie de travail : les mesures d'origine, sur
    // l'appareil, ne sont jamais touchees (le collecteur n'emet que des GET).
    else if (path == "/data/cleanup") {
        if (method != "POST") {
            code = 405; reason = "Method Not Allowed";
            out = "{\"error\":\"use POST /data/cleanup\"}";
        } else {
            out = handleCleanupPost(body, code, reason);
        }
    }
    // ---- Ingestion d'activite (POST) : compilations, indexations... ------
    // Signalee par le composant qui CONNAIT l'activite (morfDeploy pour un build),
    // jamais devinee d'un pic CPU. Historisee dans le domaine Monitor.
    else if (path == "/api/monitor/activity") {
        if (method != "POST") {
            code = 405; reason = "Method Not Allowed";
            out = "{\"error\":\"use POST /api/monitor/activity\"}";
        } else {
            auto* module = m_registry
                ? qobject_cast<MonitorModule*>(m_registry->firstOfType(QStringLiteral("monitor")))
                : nullptr;
            const QJsonDocument doc = QJsonDocument::fromJson(body);
            if (!module) {
                code = 503; reason = "Service Unavailable";
                out = "{\"error\":\"aucun module 'monitor' configure\"}";
            } else if (!doc.isObject()) {
                code = 400; reason = "Bad Request";
                out = "{\"error\":\"corps JSON attendu\"}";
            } else {
                const qint64 id = module->ingestActivity(doc.object());
                if (id < 0) {
                    code = 400; reason = "Bad Request";
                    out = "{\"accepted\":false,\"error\":\"champ 'type' manquant ou stockage indisponible\"}";
                } else {
                    out = toJson(QJsonObject{{"accepted", true}, {"id", static_cast<double>(id)}});
                }
            }
        }
    }
    // ---- Oubli d'une machine (POST) : suppression definitive ----------------
    // Geste explicite de l'utilisateur (« Oublier cette machine »), le seul moyen
    // de retirer une machine reellement partie. Efface la machine ET tout son
    // historique. Corps : {"machine":"<cle/hostname>"}.
    else if (path == "/api/monitor/forget") {
        if (method != "POST") {
            code = 405; reason = "Method Not Allowed";
            out = "{\"error\":\"use POST /api/monitor/forget\"}";
        } else {
            auto* module = m_registry
                ? qobject_cast<MonitorModule*>(m_registry->firstOfType(QStringLiteral("monitor")))
                : nullptr;
            const QJsonObject in = QJsonDocument::fromJson(body).object();
            const QString key = in.value(QStringLiteral("machine")).toString();
            if (!module) {
                code = 503; reason = "Service Unavailable";
                out = "{\"error\":\"aucun module 'monitor' configure\"}";
            } else if (key.isEmpty()) {
                code = 400; reason = "Bad Request";
                out = "{\"error\":\"champ 'machine' obligatoire\"}";
            } else if (bool failed = false; !module->forgetMachine(key, &failed)) {
                if (failed) {
                    code = 500; reason = "Internal Server Error";
                    out = "{\"forgotten\":false,\"error\":\"suppression annulee\"}";
                } else {
                    code = 404; reason = "Not Found";
                    out = "{\"forgotten\":false,\"error\":\"machine inconnue\"}";
                }
            } else {
                out = toJson(QJsonObject{{"forgotten", true}, {"machine", key}});
            }
        }
    }
    else if (path == "/photo/analysis") {
        // Relais vers le moteur d'analyse de morfPhoto (Sillage) : le corps est une requete du
        // contrat du moteur, la reponse est la sienne. ?source=<url> choisit la phototheque,
        // sinon la source configuree. Une seule photothèque par requete (une base = un moteur).
        auto* module = m_registry
            ? qobject_cast<PhotoAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("photo")))
            : nullptr;
        if (!module) {
            code = 503; reason = "Service Unavailable";
            out = "{\"error\":\"aucun module 'photo' configure\"}";
        } else if (method != "POST") {
            code = 405; reason = "Method Not Allowed";
            out = "{\"error\":\"use POST /photo/analysis\"}";
        } else {
            QString source;
            const int qm = rawPath.indexOf('?');
            if (qm >= 0)
                source = QUrlQuery(QString::fromUtf8(rawPath.mid(qm + 1)))
                             .queryItemValue(QStringLiteral("source"), QUrl::FullyDecoded);
            if (source.isEmpty())
                source = module->sourceUrl();
            bool okA = false;
            QString err;
            const QByteArray res = module->analysisSync(source, body, &okA, &err);
            if (!okA) {
                code = 502; reason = "Bad Gateway";
                out = toJson(QJsonObject{{"error", err}});
            } else {
                out = res;
            }
        }
    }
    else if (path == "/photo/settings") {
        // Reglages de morfPhoto exposes dans la page Photo (cadence de l'indexation automatique) : GET lit,
        // POST ecrit. Relais vers /api/v1/settings de la photothèque choisie (?source=), sinon la configuree.
        auto* module = m_registry
            ? qobject_cast<PhotoAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("photo")))
            : nullptr;
        if (!module) {
            code = 503; reason = "Service Unavailable";
            out = "{\"error\":\"aucun module 'photo' configure\"}";
        } else if (method != "GET" && method != "POST") {
            code = 405; reason = "Method Not Allowed";
            out = "{\"error\":\"use GET or POST /photo/settings\"}";
        } else {
            QString source;
            const int qm = rawPath.indexOf('?');
            if (qm >= 0)
                source = QUrlQuery(QString::fromUtf8(rawPath.mid(qm + 1)))
                             .queryItemValue(QStringLiteral("source"), QUrl::FullyDecoded);
            if (source.isEmpty())
                source = module->sourceUrl();
            int st = 0;
            QString err;
            const QByteArray res = module->relaySync(source, QStringLiteral("/api/v1/settings"),
                                                     method == "POST", body, &st, &err);
            if (st == 0) {
                code = 502; reason = "Bad Gateway";
                out = toJson(QJsonObject{{"error", err}});
            } else {
                if (st >= 400) { code = st; reason = "Error"; }
                out = res;
            }
        }
    }
    else if (path == "/photo/practice") {
        // Périmètre « boîtiers possédés » : GET pour le relire, POST pour l'enregistrer
        // dans l'état du service (modifiable depuis l'onglet Configuration).
        auto* module = m_registry
            ? qobject_cast<PhotoAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("photo")))
            : nullptr;
        if (!module) {
            code = 503; reason = "Service Unavailable";
            out = "{\"error\":\"aucun module 'photo' configure\"}";
        } else if (method == "GET") {
            QJsonArray owned;
            for (const QString& c : module->ownedCameras())
                owned.append(c);
            out = toJson(QJsonObject{{"owned_cameras", owned}});
        } else if (method == "POST") {
            const QJsonObject in = QJsonDocument::fromJson(body).object();
            if (!in.contains(QStringLiteral("owned_cameras")) || !in.value(QStringLiteral("owned_cameras")).isArray()) {
                code = 400; reason = "Bad Request";
                out = "{\"error\":\"champ 'owned_cameras' (tableau) obligatoire\"}";
            } else {
                QStringList names;
                for (const QJsonValue& v : in.value(QStringLiteral("owned_cameras")).toArray())
                    if (v.isString())
                        names << v.toString();
                const bool saved = module->setOwnedCameras(names);
                QJsonArray owned;
                for (const QString& c : module->ownedCameras())
                    owned.append(c);
                out = toJson(QJsonObject{
                    {"ok", true},
                    {"saved", saved},
                    {"owned_cameras", owned},
                });
            }
        } else {
            code = 405; reason = "Method Not Allowed";
            out = "{\"error\":\"use GET or POST /photo/practice\"}";
        }
    }
    else if (path == "/meteohub/annotations" || path == "/meteohub/annotations/delete") {
        // Observations meteo humaines (Phase 1). CRUD minimal sur l'etat persistant
        // du module meteo, jamais sur le cache des mesures :
        //   GET  /meteohub/annotations         -> liste + vocabulaire propose
        //   POST /meteohub/annotations         -> creation (sans id) ou mise a jour
        //   POST /meteohub/annotations/delete  -> suppression { "id": ... }
        auto* module = m_registry
            ? qobject_cast<AnalyticsModule*>(m_registry->firstOfType(QStringLiteral("analytics")))
            : nullptr;
        if (!module) {
            code = 503; reason = "Service Unavailable";
            out = "{\"error\":\"aucun module d'analyse actif\"}";
        } else if (method == "GET" && path == "/meteohub/annotations") {
            out = toJson(module->annotationsJson());
        } else if (method == "POST") {
            QJsonParseError pe{};
            const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
            if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
                code = 400; reason = "Bad Request";
                out = "{\"error\":\"corps JSON invalide\"}";
            } else {
                int st = 200;
                QString err;
                const QJsonObject result = (path == "/meteohub/annotations/delete")
                    ? module->deleteAnnotation(doc.object().value(QStringLiteral("id")).toString(), &st, &err)
                    : module->saveAnnotation(doc.object(), &st, &err);
                if (st != 200) {
                    code = st;
                    reason = (st == 404) ? "Not Found"
                           : (st == 400) ? "Bad Request" : "Internal Server Error";
                    out = toJson(QJsonObject{{"error", err}});
                } else {
                    out = toJson(result);
                }
            }
        } else {
            code = 405; reason = "Method Not Allowed";
            out = "{\"error\":\"use GET or POST\"}";
        }
    }
    // ---- Routes GET ------------------------------------------------------
    else if (method != "GET") {
        code = 405; reason = "Method Not Allowed";
        out = "{\"error\":\"method not allowed\"}";
    } else if (path == "/" || path == "/index.html") {
        reply(sock, 200, "OK", pages::Theme::apply(pages::PortalPage::render(siteWatchReports())), "text/html; charset=utf-8");
        return;
    } else if (path == "/meteohub") {
        // Page d'accueil : c'est la cible du lien "Analyse avancee" affiche par
        // MeteoHub quand il detecte ce service sur le reseau. Elle doit donc
        // repondre quelque chose d'utile des la premiere version, avant meme
        // que les analyses existent.
        reply(sock, 200, "OK", pages::Theme::apply(pages::MeteoHubPage::render(landingPage())), "text/html; charset=utf-8");
        return;
    } else if (path == "/meteohub/graphs") {
        // Onglet Graphiques : « montrer ce que font les données » (complément visuel
        // des analyses). Page autonome, données via /meteohub/series.
        reply(sock, 200, "OK", pages::Theme::apply(pages::MeteoGraphsPage::render()), "text/html; charset=utf-8");
        return;
    } else if (path == "/meteohub/series") {
        // Série temporelle sous-échantillonnée pour l'onglet Graphiques.
        auto* module = m_registry
            ? qobject_cast<AnalyticsModule*>(m_registry->firstOfType(QStringLiteral("analytics")))
            : nullptr;
        QString ctx = QStringLiteral("out"), metric = QStringLiteral("temp");
        const int qm = rawPath.indexOf('?');
        if (qm >= 0) {
            const QUrlQuery q(QString::fromUtf8(rawPath.mid(qm + 1)));
            const QString c = q.queryItemValue(QStringLiteral("ctx"));
            const QString m = q.queryItemValue(QStringLiteral("metric"));
            if (c == QLatin1String("in") || c == QLatin1String("out")) ctx = c;
            if (m == QLatin1String("temp") || m == QLatin1String("hum") || m == QLatin1String("pres")) metric = m;
        }
        qint64 from = 0, to = 0;
        resolveWindow(rawPath, &from, &to);
        if (!module) {
            out = toJson(QJsonObject{{"ts", QJsonArray{}}, {"v", QJsonArray{}},
                                     {"error", QStringLiteral("aucun module 'analytics' configuré")}});
        } else {
            out = toJson(module->seriesJson(ctx, metric, from, to, 400));
        }
    } else if (path == "/meteohub/export") {
        // Export CSV de la période affichée (même fenêtre que les Graphiques) ou, avec
        // all=1, de tout l'historique du cache. Le nom du fichier est choisi côté page
        // (attribut download) : reply() ne porte pas d'en-tête Content-Disposition.
        auto* module = m_registry
            ? qobject_cast<AnalyticsModule*>(m_registry->firstOfType(QStringLiteral("analytics")))
            : nullptr;
        QString ctx = QStringLiteral("both");
        bool all = false;
        const int qm = rawPath.indexOf('?');
        if (qm >= 0) {
            const QUrlQuery q(QString::fromUtf8(rawPath.mid(qm + 1)));
            const QString c = q.queryItemValue(QStringLiteral("ctx"));
            if (c == QLatin1String("in") || c == QLatin1String("out")) ctx = c;
            all = q.queryItemValue(QStringLiteral("all")) == QLatin1String("1");
        }
        qint64 from = 0, to = 0;
        if (!all) resolveWindow(rawPath, &from, &to);
        if (!module) {
            reply(sock, 503, "Service Unavailable", "aucun module 'analytics' configure\n",
                  "text/plain; charset=utf-8");
        } else {
            reply(sock, 200, "OK", module->exportCsv(ctx, from, to), "text/csv; charset=utf-8");
        }
        return;
    } else if (path == "/meteohub/events") {
        // Événements temporels de la fenêtre affichée (croisements IN/OUT,
        // changements de tendance et de régime). Source COMMUNE avec les analyses :
        // même calcul (MeteoEvents), consommé ici par les Graphiques (marqueurs +
        // encart) via un seul appel.
        auto* module = m_registry
            ? qobject_cast<AnalyticsModule*>(m_registry->firstOfType(QStringLiteral("analytics")))
            : nullptr;
        qint64 from = 0, to = 0;
        resolveWindow(rawPath, &from, &to);
        if (!module) {
            out = toJson(QJsonObject{{"crossings", QJsonArray{}},
                                     {"trend_changes", QJsonArray{}},
                                     {"regime_changes", QJsonArray{}},
                                     {"error", QStringLiteral("aucun module 'analytics' configuré")}});
        } else {
            out = toJson(module->eventsJson(from, to));
        }
    } else if (path == "/meteohub/diagnosis") {
        // Diagnostic météo extérieur (situation + convergence des signaux), calculé
        // par MeteoDiagnosis. Instant = fin de fenêtre si fournie, sinon maintenant.
        auto* module = m_registry
            ? qobject_cast<AnalyticsModule*>(m_registry->firstOfType(QStringLiteral("analytics")))
            : nullptr;
        qint64 from = 0, to = 0;
        resolveWindow(rawPath, &from, &to);
        out = toJson(module ? module->diagnosisJson(to > from ? to : 0)
                            : QJsonObject{{"valid", false},
                                          {"error", QStringLiteral("aucun module 'analytics' configuré")}});
    } else if (path == "/sitewatch") {
        reply(sock, 200, "OK", pages::Theme::apply(pages::SiteWatchPage::render()), "text/html; charset=utf-8");
        return;
    } else if (path == "/sitewatch/settings") {
        reply(sock, 200, "OK", pages::Theme::apply(pages::SiteWatchSettingsPage::render()), "text/html; charset=utf-8");
        return;
    } else if (path == "/sitewatch/insights") {
        out = siteWatchInsightsJson(rawPath);
    } else if (path == "/sitewatch/alerts") {
        out = siteWatchAlertsJson(rawPath);
    } else if (path == "/sitewatch/overview") {
        out = siteWatchOverviewJson(rawPath);
    } else if (path == "/sitewatch/export") {
        QByteArray type;
        const QByteArray data = siteWatchExport(rawPath, &type);
        reply(sock, 200, "OK", data, type);
        return;
    } else if (path == "/photo") {
        // Specialisation Photo : lit l'instantane du module (agregats de morfPhoto
        // deja interpretes), sans interroger morfPhoto a chaque requete.
        auto* module = m_registry
            ? qobject_cast<PhotoAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("photo")))
            : nullptr;
        const QJsonObject snap = module ? module->snapshot() : QJsonObject{{"reachable", false},
            {"last_error", QStringLiteral("aucun module 'photo' configure")}};
        reply(sock, 200, "OK", pages::Theme::apply(pages::PhotoPage::render(snap)), "text/html; charset=utf-8");
        return;
    } else if (path == "/photo/outline.json") {
        // Fond de la carte des lieux : contours des pays, embarques (aucun appel exterieur).
        reply(sock, 200, "OK", pages::worldOutlineJson(), "application/json; charset=utf-8");
        return;
    } else if (path == "/photo/sources") {
        // Postes morfPhoto connus (déclarés + découverts par beacon), pour que la page
        // /photo propose les cases à cocher des sources à inclure dans l'analyse.
        auto* module = m_registry
            ? qobject_cast<PhotoAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("photo")))
            : nullptr;
        out = toJson(QJsonObject{{"items", module ? module->availableSources() : QJsonArray{}}});
    } else if (path == "/photo/data") {
        // Donnees brutes de la page Photo (agregats + dataset compact rapatries de
        // morfPhoto). La page les recupere en JS et fait tout l'agregation/le filtrage
        // cote navigateur. Separer donnees et rendu evite d'inliner un gros dataset et
        // permet de recharger seul.
        auto* module = m_registry
            ? qobject_cast<PhotoAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("photo")))
            : nullptr;
        // Sélection MULTI-SOURCES : ?sources=url1,url2,... => fusionner et dédoublonner
        // ces photothèques. Rétro-compat : ?source=<un> (handoff PhotoHub), sinon la
        // source périodique configurée.
        QString source, sourcesCsv;
        bool light = false;
        const int qm = rawPath.indexOf('?');
        if (qm >= 0) {
            const QUrlQuery q(QString::fromUtf8(rawPath.mid(qm + 1)));
            source = q.queryItemValue(QStringLiteral("source"), QUrl::FullyDecoded);
            sourcesCsv = q.queryItemValue(QStringLiteral("sources"), QUrl::FullyDecoded);
            light = q.queryItemValue(QStringLiteral("light")) == QLatin1String("1");
        }
        if (module && !sourcesCsv.isEmpty()) {
            QStringList list = sourcesCsv.split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (QString& s : list) s = s.trimmed();
            list.removeAll(QString());
            out = toJson(module->fetchMerged(list));
        } else if (module && (!source.isEmpty() || light)) {
            out = toJson(module->fetchNow(source, light));
        } else {
            out = toJson(module ? module->snapshot()
                                : QJsonObject{{"reachable", false},
                                              {"last_error", QStringLiteral("aucun module 'photo' configure")}});
        }
    } else if (path == "/monitor") {
        // Domaine Monitor : historique des machines. Page autonome qui récupère
        // ses données via /monitor/data.
        reply(sock, 200, "OK", pages::Theme::apply(pages::MonitorPage::render()), "text/html; charset=utf-8");
        return;
    } else if (path == "/monitor/data") {
        // Données de la page Monitor : machines connues + vue d'ensemble + séries
        // sous-échantillonnées pour la machine et la période demandées.
        auto* module = m_registry
            ? qobject_cast<MonitorModule*>(m_registry->firstOfType(QStringLiteral("monitor")))
            : nullptr;
        QString machine;
        int periodS = 86400;                 // 24 h par défaut
        const int qm = rawPath.indexOf('?');
        if (qm >= 0) {
            const QUrlQuery q(QString::fromUtf8(rawPath.mid(qm + 1)));
            machine = q.queryItemValue(QStringLiteral("machine"), QUrl::FullyDecoded);
            const int p = q.queryItemValue(QStringLiteral("period")).toInt();
            if (p > 0)
                periodS = p;
        }
        if (!module) {
            out = toJson(QJsonObject{{"machines", QJsonArray{}},
                                     {"error", QStringLiteral("aucun module 'monitor' configure")}});
        } else {
            const qint64 to = QDateTime::currentSecsSinceEpoch();
            const qint64 from = to - periodS;
            // ~300 points : assez pour un tracé net, sans jamais déverser le brut.
            out = toJson(module->data(machine, from, to, 300));
        }
    } else if (path == "/monitor/history") {
        // Historique de supervision (contrat morfhistory/1) de la machine, lu en
        // read-through par le module et servi depuis son cache : chronologie 24 h,
        // stats du jour, table de vie. Non bloquant (aucune requete reseau ici).
        auto* module = m_registry
            ? qobject_cast<MonitorModule*>(m_registry->firstOfType(QStringLiteral("monitor")))
            : nullptr;
        QString machine;
        const int qm = rawPath.indexOf('?');
        if (qm >= 0) {
            const QUrlQuery q(QString::fromUtf8(rawPath.mid(qm + 1)));
            machine = q.queryItemValue(QStringLiteral("machine"), QUrl::FullyDecoded);
        }
        if (!module)
            out = toJson(QJsonObject{{QStringLiteral("error"),
                                      QStringLiteral("aucun module 'monitor' configure")}});
        else
            out = toJson(module->history(machine));
    } else if (path == "/github") {
        reply(sock, 200, "OK", pages::Theme::apply(pages::GitHubPage::render()), "text/html; charset=utf-8");
        return;
    } else if (path == "/github/settings") {
        reply(sock, 200, "OK", pages::Theme::apply(pages::GitHubSettingsPage::render()), "text/html; charset=utf-8");
        return;
    } else if (path == "/github/alerts") {
        // Historique des alertes GitHub : d'un depot (?repo=) ou de tous (identifiants « github:* »).
        const int qm = rawPath.indexOf('?');
        const QUrlQuery q(qm < 0 ? QString() : QString::fromUtf8(rawPath.mid(qm + 1)));
        const QString repo = q.queryItemValue(QStringLiteral("repo"), QUrl::FullyDecoded);
        const int asked = q.queryItemValue(QStringLiteral("limit")).toInt();
        out = toJson(QJsonObject{{"alerts", m_alerts ? m_alerts->history(
            repo.isEmpty() ? QStringLiteral("github:*") : QStringLiteral("github:") + repo, asked > 0 ? asked : 50)
            : QJsonArray{}}});
    } else if (path == "/github/data") {
        auto* module = m_registry
            ? qobject_cast<GitHubAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("github")))
            : nullptr;
        QString repo;
        QString fromDay;
        QString toDay;
        const int qm = rawPath.indexOf('?');
        if (qm >= 0) {
            const QUrlQuery q(QString::fromUtf8(rawPath.mid(qm + 1)));
            repo = q.queryItemValue(QStringLiteral("repo"), QUrl::FullyDecoded);
            fromDay = q.queryItemValue(QStringLiteral("from"));
            toDay = q.queryItemValue(QStringLiteral("to"));
        }
        if (!module) {
            out = toJson(QJsonObject{{QStringLiteral("error"),
                                      QStringLiteral("aucun module github configure")}});
        } else if (!repo.isEmpty() && fromDay.isEmpty() && toDay.isEmpty()) {
            out = toJson(module->repository(repo));
        } else {
            out = toJson(module->overview(repo, fromDay, toDay));
        }
    } else if (path == "/sitewatch/reports") {
        out = toJson(QJsonObject{{"reports", siteWatchReports()}, {"storage", "sqlite"}});
    } else if (path == "/analyses") {
        // Catalogue des analyses : l'interface se construit a partir de cette
        // liste, sans qu'aucune analyse ne soit codee en dur cote page.
        QJsonObject o;
        auto* module = m_registry
            ? qobject_cast<AnalyticsModule*>(m_registry->firstOfType(QStringLiteral("analytics")))
            : nullptr;
        o["analyses"] = module ? module->analysisCatalog() : QJsonArray{};
        out = toJson(o);
    } else if (path == "/healthz") {
        out = "{\"status\":\"ok\"}";
    } else if (path == "/status") {
        out = buildStatusJson();
    } else if (path == "/modules") {
        QJsonObject o;
        o["modules"] = m_registry ? m_registry->modulesJson() : QJsonArray{};
        o["count"]   = m_registry ? m_registry->count() : 0;
        o["ts"]      = static_cast<double>(QDateTime::currentSecsSinceEpoch());
        out = toJson(o);
    } else if (path.startsWith("/modules/")) {
        const QString id = QUrl::fromPercentEncoding(path.mid(9));
        bool found = false;
        const QJsonObject o = m_registry ? m_registry->moduleJson(id, &found) : QJsonObject{};
        if (found) { out = toJson(o); }
        else { code = 404; reason = "Not Found"; out = "{\"error\":\"module not found\"}"; }
    } else {
        code = 404; reason = "Not Found";
        out = "{\"error\":\"not found\"}";
    }

    reply(sock, code, reason, out);
}

QByteArray HttpServer::handleAnalyzePost(const QByteArray& body, int& code, QByteArray& reason) const {
    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        code = 400; reason = "Bad Request";
        return "{\"error\":\"corps JSON invalide\"}";
    }

    auto* module = m_registry
        ? qobject_cast<AnalyticsModule*>(m_registry->firstOfType(QStringLiteral("analytics")))
        : nullptr;
    if (!module) {
        code = 503; reason = "Service Unavailable";
        return "{\"error\":\"aucun module d'analyse actif\"}";
    }

    // Une analyse qui echoue faute de donnees n'est pas une erreur HTTP : le
    // service a bien repondu, et le corps explique pourquoi le resultat manque.
    // Reserver les codes d'erreur aux vrais problemes de requete garde les
    // diagnostics lisibles.
    return toJson(module->analyze(doc.object()));
}

QByteArray HttpServer::handleCleanupPost(const QByteArray& body, int& code, QByteArray& reason) const {
    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        code = 400; reason = "Bad Request";
        return "{\"error\":\"corps JSON invalide\"}";
    }

    auto* module = m_registry
        ? qobject_cast<AnalyticsModule*>(m_registry->firstOfType(QStringLiteral("analytics")))
        : nullptr;
    if (!module) {
        code = 503; reason = "Service Unavailable";
        return "{\"error\":\"aucun module d'analyse actif\"}";
    }
    return toJson(module->cleanupData(doc.object()));
}

QByteArray HttpServer::handleSiteWatchPost(const QByteArray& body, int& code, QByteArray& reason) {
    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        code = 400; reason = "Bad Request"; return "{\"error\":\"corps JSON invalide\"}";
    }
    QJsonObject report = doc.object();
    const QString siteId = report.value("site_id").toString();
    if (siteId.isEmpty()) { code = 400; reason = "Bad Request"; return "{\"error\":\"site_id manquant\"}"; }
    report["received_at"] = static_cast<double>(QDateTime::currentSecsSinceEpoch());
    if (!saveSiteWatchReport(report)) {
        code = 503; reason = "Service Unavailable";
        return toJson(QJsonObject{{"error", "stockage SiteWatch indisponible"},
                                  {"detail", m_siteWatchStoreError}});
    }
    m_siteWatchReports.insert(siteId, report);
    if (m_alerts) m_alerts->pruneReports(siteId, reportsPerSite());
    evaluateSiteWatchAlerts(report);
    return toJson(QJsonObject{{"ok", true}, {"site_id", siteId}});
}

QByteArray HttpServer::handleGitHubIngest(const QByteArray& body, int& code, QByteArray& reason) {
    auto* module = m_registry
        ? qobject_cast<GitHubAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("github")))
        : nullptr;
    if (!module) {
        code = 503; reason = "Service Unavailable";
        return "{\"error\":\"aucun module github configure\"}";
    }
    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        code = 400; reason = "Bad Request";
        return "{\"error\":\"corps JSON invalide\"}";
    }
    if (!module->ingestAuthority(doc.object())) {
        code = 400; reason = "Bad Request";
        return toJson(QJsonObject{{"error", "ingestion refusee"},
                                  {"detail", module->statusJson().value(QStringLiteral("last_error")).toString()}});
    }
    evaluateGitHubAlerts();
    return toJson(QJsonObject{{"ok", true}});
}

namespace {
QUrlQuery queryOf(const QByteArray& rawPath) {
    const int qm = rawPath.indexOf('?');
    return QUrlQuery(qm < 0 ? QString() : QString::fromUtf8(rawPath.mid(qm + 1)));
}
QDate lastDayOf(const QJsonObject& report) {
    QDate d = QDate::fromString(report.value(QStringLiteral("source_up_to")).toString(), Qt::ISODate);
    if (!d.isValid()) d = QDate::fromString(report.value(QStringLiteral("to")).toString(), Qt::ISODate);
    return d;
}
constexpr int kDefaultReportsPerSite = 90;

bool validUrl(const QString& s) {
    const QUrl u(s);
    return u.isValid() && (u.scheme() == QLatin1String("http") || u.scheme() == QLatin1String("https")) && !u.host().isEmpty();
}
QString validLevelOr(const QString& v, const QString& def) {
    return (v == QLatin1String("info") || v == QLatin1String("warning") || v == QLatin1String("error")) ? v : def;
}
} // namespace

// ---- Configuration -----------------------------------------------------------

sitewatch::AlertConfig HttpServer::alertConfigFor(const QString& siteId) const {
    if (!m_alerts) return {};
    const sitewatch::AlertConfig global = sitewatch::alertConfigFromJson(m_alerts->settings(QStringLiteral("global")));
    return siteId.isEmpty() ? global
                            : sitewatch::mergeSiteConfig(global, m_alerts->settings(QStringLiteral("site:") + siteId));
}

QJsonObject HttpServer::notifySettings() const {
    const QJsonObject n = m_alerts ? m_alerts->settings(QStringLiteral("global")).value(QStringLiteral("notify")).toObject()
                                   : QJsonObject{};
    const QString url = n.value(QStringLiteral("url")).toString().trimmed();
    return QJsonObject{{"enabled", n.value(QStringLiteral("enabled")).toBool(true)},
                       {"url", validUrl(url) ? url : QString()},
                       {"min_level", validLevelOr(n.value(QStringLiteral("min_level")).toString(), QStringLiteral("warning"))},
                       {"targets", QJsonArray::fromStringList(sitewatch::sanitizeTargets(n.value(QStringLiteral("targets")).toArray()))}};
}

// Destinations globales (telegram, mail...) ; vide = morfNotify applique les siennes par defaut.
QStringList HttpServer::notifyTargets() const {
    QStringList out;
    for (const QJsonValue& v : notifySettings().value(QStringLiteral("targets")).toArray()) out << v.toString();
    return out;
}

int HttpServer::reportsPerSite() const {
    const QJsonObject r = m_alerts ? m_alerts->settings(QStringLiteral("global")).value(QStringLiteral("retention")).toObject()
                                   : QJsonObject{};
    return std::max(5, std::min(1000, r.value(QStringLiteral("reports_per_site")).toInt(kDefaultReportsPerSite)));
}

// Adresse de morfNotify : reglage de l'interface, sinon variable d'environnement, sinon le port du parc.
QString HttpServer::notifyUrl() const {
    const QString configured = notifySettings().value(QStringLiteral("url")).toString();
    if (!configured.isEmpty()) return configured;
    const QString env = qEnvironmentVariable("MORFNOTIFY_URL").trimmed();
    return env.isEmpty() ? QStringLiteral("http://127.0.0.1:8789/notify") : env;
}

// 127.0.0.1 est exact pour le service (morfNotify sur la meme machine) mais trompeur a l'ecran : dans
// un navigateur, « 127.0.0.1 » designe le poste de l'utilisateur. On affiche donc le nom de la machine.
QString HttpServer::notifyUrlDisplay(bool* local) const {
    QUrl u(notifyUrl());
    const QString host = u.host().toLower();
    const bool loop = host == QLatin1String("127.0.0.1") || host == QLatin1String("localhost") || host == QLatin1String("::1");
    if (local) *local = loop;
    if (loop) u.setHost(QHostInfo::localHostName());
    return u.toString();
}

QByteArray HttpServer::siteWatchConfigJson() const {
    QJsonObject global = sitewatch::alertConfigToJson(alertConfigFor(QString()));
    global.insert(QStringLiteral("notify"), notifySettings());
    global.insert(QStringLiteral("retention"), QJsonObject{{"reports_per_site", reportsPerSite()}});
    QJsonArray rules;
    for (const sitewatch::RuleInfo& r : sitewatch::ruleCatalog())
        rules.append(QJsonObject{{"id", r.id}, {"label", r.label}, {"description", r.description},
                                 {"default_level", r.defaultLevel}});
    QJsonArray sites;
    for (const QJsonValue& v : siteWatchReports()) {
        const QJsonObject r = v.toObject();
        const QString id = r.value(QStringLiteral("site_id")).toString();
        sites.append(QJsonObject{{"site_id", id}, {"site_label", r.value(QStringLiteral("site_label"))},
            {"overrides", m_alerts ? m_alerts->settings(QStringLiteral("site:") + id) : QJsonObject{}}});
    }
    return toJson(QJsonObject{{"global", global}, {"defaults", sitewatch::alertConfigToJson(sitewatch::AlertConfig())},
        {"rules", rules}, {"sites", sites}, {"notify_url_effective", notifyUrlDisplay()},
        {"notify_url_same_host", [this] { bool l = false; notifyUrlDisplay(&l); return l; }()},
        {"delivery_backlog", m_alerts ? m_alerts->failedCount() : 0}});
}

// POST /sitewatch/config {scope, settings} : « global » ou l'identifiant d'un site. Tout est
// borne a la lecture (alertConfigFromJson) : une saisie aberrante ne coupe jamais la detection.
QByteArray HttpServer::handleSiteWatchConfigPost(const QByteArray& body, int& code, QByteArray& reason) {
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (!doc.isObject() || !m_alerts) {
        code = 400; reason = "Bad Request"; return "{\"error\":\"corps JSON invalide\"}";
    }
    const QString scope = doc.object().value(QStringLiteral("scope")).toString();
    const QJsonObject in = doc.object().value(QStringLiteral("settings")).toObject();
    if (scope.isEmpty()) { code = 400; reason = "Bad Request"; return "{\"error\":\"scope manquant\"}"; }

    if (scope == QLatin1String("global")) {
        QJsonObject out = sitewatch::alertConfigToJson(sitewatch::alertConfigFromJson(in));
        // Les sourdines ne se changent pas depuis ce formulaire : on garde celles en place.
        if (!in.contains(QStringLiteral("muted")))
            out.insert(QStringLiteral("muted"),
                       m_alerts->settings(QStringLiteral("global")).value(QStringLiteral("muted")).toObject());
        const QJsonObject n = in.value(QStringLiteral("notify")).toObject();
        const QString url = n.value(QStringLiteral("url")).toString().trimmed();
        if (!url.isEmpty() && !validUrl(url)) {
            code = 400; reason = "Bad Request";
            return "{\"error\":\"adresse morfNotify invalide (http ou https attendu)\"}";
        }
        out.insert(QStringLiteral("notify"), QJsonObject{{"enabled", n.value(QStringLiteral("enabled")).toBool(true)},
            {"url", url}, {"min_level", validLevelOr(n.value(QStringLiteral("min_level")).toString(), QStringLiteral("warning"))},
            {"targets", QJsonArray::fromStringList(sitewatch::sanitizeTargets(n.value(QStringLiteral("targets")).toArray()))}});
        out.insert(QStringLiteral("retention"), QJsonObject{{"reports_per_site",
            std::max(5, std::min(1000, in.value(QStringLiteral("retention")).toObject().value(QStringLiteral("reports_per_site")).toInt(kDefaultReportsPerSite)))}});
        m_alerts->saveSettings(QStringLiteral("global"), out);
    } else {
        // Ecarts propres a un site : seulement les cles connues, le reste est ignore.
        static const QStringList allowed{"sensitivity", "recent_days", "stale_warn_days", "stale_error_days",
                                         "bot_share_points", "ai_growth_factor", "e500_error_at", "rules", "muted"};
        QJsonObject kept;
        for (const QString& k : allowed)
            if (in.contains(k)) kept.insert(k, in.value(k));
        // Normalise les valeurs (bornes) en passant par la lecture, sans fixer d'autres cles.
        const QJsonObject norm = sitewatch::alertConfigToJson(sitewatch::alertConfigFromJson(kept));
        QJsonObject out;
        for (auto it = kept.begin(); it != kept.end(); ++it)
            out.insert(it.key(), norm.value(it.key()));
        m_alerts->saveSettings(QStringLiteral("site:") + scope, out);
    }
    evaluateAllSiteWatchAlerts();   // les nouveaux reglages s'appliquent tout de suite
    return siteWatchConfigJson();
}

// POST /sitewatch/config/mute {site_id?, rule, days} : sourdine d'une regle (« * » = toutes) pour N
// jours ; days = 0 la leve. Une alerte en sourdine reste enregistree et visible, jamais envoyee.
QByteArray HttpServer::handleSiteWatchMutePost(const QByteArray& body, int& code, QByteArray& reason) {
    const QJsonObject in = QJsonDocument::fromJson(body).object();
    const QString rule = in.value(QStringLiteral("rule")).toString();
    bool known = rule == QLatin1String("*");
    for (const sitewatch::RuleInfo& r : sitewatch::ruleCatalog()) if (r.id == rule) known = true;
    if (!m_alerts || !known) { code = 400; reason = "Bad Request"; return "{\"error\":\"regle inconnue\"}"; }
    const QString site = in.value(QStringLiteral("site_id")).toString();
    const QString scope = site.isEmpty() ? QStringLiteral("global") : QStringLiteral("site:") + site;
    const int days = std::max(0, std::min(365, in.value(QStringLiteral("days")).toInt()));
    QJsonObject s = m_alerts->settings(scope);
    QJsonObject muted = s.value(QStringLiteral("muted")).toObject();
    if (days > 0) muted.insert(rule, QDate::currentDate().addDays(days).toString(Qt::ISODate));
    else muted.remove(rule);
    s.insert(QStringLiteral("muted"), muted);
    m_alerts->saveSettings(scope, s);
    return siteWatchConfigJson();
}

// POST /sitewatch/delete {site_id} : supprime un site suivi et toutes ses donnees (rapports,
// alertes, reglages du site). Irreversible. Si SiteWatch publie de nouveau pour ce site, il
// reapparaitra : l'arreter cote SiteWatch avant de le supprimer ici.
QByteArray HttpServer::handleSiteWatchDeletePost(const QByteArray& body, int& code, QByteArray& reason) {
    const QString siteId = QJsonDocument::fromJson(body).object().value(QStringLiteral("site_id")).toString();
    if (!m_alerts || siteId.isEmpty()) { code = 400; reason = "Bad Request"; return "{\"error\":\"site_id requis\"}"; }
    if (!m_alerts->deleteSite(siteId)) {
        code = 500; reason = "Internal Server Error";
        return toJson(QJsonObject{{"error", "suppression impossible"}, {"detail", m_alerts->lastError()}});
    }
    m_siteWatchReports.remove(siteId);   // instantane memoire de repli
    return toJson(QJsonObject{{"deleted", siteId}});
}

// POST /sitewatch/config/test : envoie une notification de test et rend le resultat reel.
// Appel d'administration rare : on attend la reponse (boucle locale, 6 s au plus).
QByteArray HttpServer::handleSiteWatchTestPost(const QByteArray& body) {
    if (!m_notifyNet) m_notifyNet = new QNetworkAccessManager(this);
    const QString url = notifyUrl();
    QNetworkRequest req{QUrl(url)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
    req.setTransferTimeout(5000);
    // Destinations a tester : celles du formulaire (non enregistrees), sinon les globales.
    const QJsonObject in = QJsonDocument::fromJson(body).object();
    const QStringList targets = in.contains(QStringLiteral("targets"))
        ? sitewatch::sanitizeTargets(in.value(QStringLiteral("targets")).toArray()) : notifyTargets();
    QJsonObject payload{{"title", QStringLiteral("morfAnalytics : test")},
        {"message", QStringLiteral("Notification de test depuis la configuration des alertes SiteWatch.")},
        {"level", QStringLiteral("info")}};
    if (!targets.isEmpty()) payload.insert(QStringLiteral("targets"), QJsonArray::fromStringList(targets));
    // morfNotify repond « accepte » (202) AVANT de livrer : une destination mal configuree (jeton
    // Telegram factice, SMTP d'exemple) n'apparait pas dans cette reponse. On compare donc ses
    // compteurs d'echecs avant et apres l'envoi pour dire si la livraison a vraiment abouti.
    const QJsonObject before = notifyMetrics();
    QNetworkReply* reply = m_notifyNet->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timeout.start(6000);
    loop.exec();
    const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool ok = reply->isFinished() && reply->error() == QNetworkReply::NoError && http >= 200 && http < 300;
    const QString err = ok ? QString() : (reply->isFinished() ? reply->errorString() : QStringLiteral("delai depasse"));
    if (!reply->isFinished()) reply->abort();
    reply->deleteLater();

    int failures = 0;
    bool checked = false;
    if (ok && !before.isEmpty()) {
        // Laisse a morfNotify le temps de tenter les livraisons (un echec reseau prend 1 a 3 s).
        QEventLoop wait;
        QTimer::singleShot(3500, &wait, &QEventLoop::quit);
        wait.exec();
        const QJsonObject after = notifyMetrics();
        if (!after.isEmpty()) {
            checked = true;
            failures = static_cast<int>(after.value(QStringLiteral("failures_total")).toDouble()
                                        - before.value(QStringLiteral("failures_total")).toDouble());
        }
    }
    return toJson(QJsonObject{{"ok", ok}, {"url", notifyUrlDisplay()}, {"http", http}, {"error", err},
                              {"targets", QJsonArray::fromStringList(targets)},
                              {"delivery_checked", checked}, {"delivery_failures", std::max(0, failures)}});
}

// Compteurs de morfNotify (GET /status > metrics) ; objet vide si injoignable.
QJsonObject HttpServer::notifyMetrics() {
    if (!m_notifyNet) m_notifyNet = new QNetworkAccessManager(this);
    QUrl u(notifyUrl());
    u.setPath(QStringLiteral("/status"));
    u.setQuery(QString());
    QNetworkRequest req{u};
    req.setTransferTimeout(2500);
    QNetworkReply* reply = m_notifyNet->get(req);
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timeout.start(3000);
    loop.exec();
    QJsonObject metrics;
    if (reply->isFinished() && reply->error() == QNetworkReply::NoError)
        metrics = QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("metrics")).toObject();
    if (!reply->isFinished()) reply->abort();
    reply->deleteLater();
    return metrics;
}

// GET /sitewatch/config/targets : les destinations configurees dans morfNotify (nom et type),
// pour les proposer a l'utilisateur. morfAnalytics ne les invente pas : morfNotify en est l'autorite.
QByteArray HttpServer::siteWatchTargetsJson() {
    if (!m_notifyNet) m_notifyNet = new QNetworkAccessManager(this);
    QUrl u(notifyUrl());
    u.setPath(QStringLiteral("/targets"));
    u.setQuery(QString());
    QNetworkRequest req{u};
    req.setTransferTimeout(4000);
    QNetworkReply* reply = m_notifyNet->get(req);
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timeout.start(5000);
    loop.exec();
    const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool ok = reply->isFinished() && reply->error() == QNetworkReply::NoError && http == 200;
    QJsonArray targets;
    if (ok) targets = QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("targets")).toArray();
    const QString err = ok ? QString() : (reply->isFinished() ? reply->errorString() : QStringLiteral("delai depasse"));
    if (!reply->isFinished()) reply->abort();
    reply->deleteLater();
    return toJson(QJsonObject{{"ok", ok}, {"url", u.toString()}, {"targets", targets}, {"error", err}});
}

// ---- Lecture : analyses, vue d'ensemble, export, alertes -----------------------

// Fenetre demandee : `from`+`to` (dates ISO) ou `days` (N ou « all »), 30 jours par defaut.
static void windowOf(const QUrlQuery& q, const QJsonObject& report, QDate* from, QDate* to) {
    *from = QDate::fromString(q.queryItemValue(QStringLiteral("from")), Qt::ISODate);
    *to = QDate::fromString(q.queryItemValue(QStringLiteral("to")), Qt::ISODate);
    const QString days = q.queryItemValue(QStringLiteral("days"));
    if (!from->isValid() && !days.isEmpty()) {
        const QDate end = to->isValid() ? *to : (lastDayOf(report).isValid() ? lastDayOf(report) : QDate::currentDate());
        *to = end;
        *from = days == QLatin1String("all") ? QDate(2000, 1, 1)
                                             : end.addDays(-(std::max(1, std::min(3650, days.toInt())) - 1));
    }
}

static QJsonObject findReport(const QJsonArray& reports, const QString& site) {
    for (const QJsonValue& v : reports) {
        const QJsonObject r = v.toObject();
        if (r.value(QStringLiteral("site_id")).toString() == site || r.value(QStringLiteral("site_label")).toString() == site)
            return r;
    }
    return {};
}

// GET /sitewatch/insights : sans `site`, la liste des sites ; avec `site` (id), l'analyse complete.
QByteArray HttpServer::siteWatchInsightsJson(const QByteArray& rawPath) const {
    const QJsonArray reports = siteWatchReports();
    const QUrlQuery q = queryOf(rawPath);
    const QString site = q.queryItemValue(QStringLiteral("site"));
    const QDate today = QDate::currentDate();
    if (site.isEmpty()) {
        QJsonArray sites;
        for (const QJsonValue& v : reports) {
            const QJsonObject r = v.toObject();
            const QDate up = lastDayOf(r);
            sites.append(QJsonObject{{"site_id", r.value(QStringLiteral("site_id"))},
                {"site_label", r.value(QStringLiteral("site_label"))},
                {"up_to", up.isValid() ? up.toString(Qt::ISODate) : QString()},
                {"lag_days", up.isValid() ? static_cast<int>(std::max<qint64>(0, up.daysTo(today))) : 0}});
        }
        return toJson(QJsonObject{{"sites", sites}});
    }
    const QJsonObject r = findReport(reports, site);
    if (r.isEmpty()) return toJson(QJsonObject{{"error", QStringLiteral("site inconnu")}});
    QDate from, to;
    windowOf(q, r, &from, &to);
    return toJson(sitewatch::insights(r, from, to, today, alertConfigFor(r.value(QStringLiteral("site_id")).toString())));
}

// GET /sitewatch/overview?days=N : une ligne par site, pour voir l'etat du parc d'un coup d'oeil.
QByteArray HttpServer::siteWatchOverviewJson(const QByteArray& rawPath) const {
    const QUrlQuery q = queryOf(rawPath);
    const QDate today = QDate::currentDate();
    QJsonArray rows;
    for (const QJsonValue& v : siteWatchReports()) {
        const QJsonObject r = v.toObject();
        QDate from, to;
        windowOf(q, r, &from, &to);
        const QString id = r.value(QStringLiteral("site_id")).toString();
        const QJsonObject ins = sitewatch::insights(r, from, to, today, alertConfigFor(id));
        if (!ins.value(QStringLiteral("has_data")).toBool()) continue;
        const QJsonObject k = ins.value(QStringLiteral("kpis")).toObject();
        int errors = 0, warnings = 0, muted = 0;
        for (const QJsonValue& a : ins.value(QStringLiteral("alerts")).toArray()) {
            const QJsonObject ao = a.toObject();
            if (ao.value(QStringLiteral("muted")).toBool()) { ++muted; continue; }
            if (ao.value(QStringLiteral("level")).toString() == QLatin1String("error")) ++errors;
            else if (ao.value(QStringLiteral("level")).toString() == QLatin1String("warning")) ++warnings;
        }
        rows.append(QJsonObject{{"site_id", id}, {"site_label", ins.value(QStringLiteral("site_label"))},
            {"window", ins.value(QStringLiteral("window"))}, {"freshness", ins.value(QStringLiteral("freshness"))},
            {"kpis", QJsonObject{{"humans", k.value(QStringLiteral("humans"))}, {"requests", k.value(QStringLiteral("requests"))},
                {"bots", k.value(QStringLiteral("bots"))}, {"e500", k.value(QStringLiteral("e500"))},
                {"attacks", k.value(QStringLiteral("attacks"))}, {"bot_share_pct", k.value(QStringLiteral("bot_share_pct"))},
                {"error_rate_pct", k.value(QStringLiteral("error_rate_pct"))}}},
            {"alerts", QJsonObject{{"error", errors}, {"warning", warnings}, {"muted", muted},
                                   {"total", ins.value(QStringLiteral("alerts")).toArray().size()}}},
            {"anomalies", ins.value(QStringLiteral("anomalies")).toArray().size()}});
    }
    return toJson(QJsonObject{{"sites", rows}});
}

// GET /sitewatch/export?site=&format=csv|json&days=|from=&to= : les series quotidiennes de la fenetre.
QByteArray HttpServer::siteWatchExport(const QByteArray& rawPath, QByteArray* contentType) const {
    const QUrlQuery q = queryOf(rawPath);
    const QJsonObject r = findReport(siteWatchReports(), q.queryItemValue(QStringLiteral("site")));
    if (r.isEmpty()) { *contentType = "application/json; charset=utf-8"; return "{\"error\":\"site inconnu\"}"; }
    QDate from, to;
    windowOf(q, r, &from, &to);
    const QJsonObject ins = sitewatch::insights(r, from, to, QDate::currentDate(),
                                                alertConfigFor(r.value(QStringLiteral("site_id")).toString()));
    const QJsonObject series = ins.value(QStringLiteral("series")).toObject();
    if (q.queryItemValue(QStringLiteral("format")) == QLatin1String("json")) {
        *contentType = "application/json; charset=utf-8";
        return toJson(QJsonObject{{"site", ins.value(QStringLiteral("site_label"))}, {"window", ins.value(QStringLiteral("window"))},
                                  {"series", series}});
    }
    static const QStringList cols{"humans", "bots", "ai", "seo", "e404", "e403", "e500", "attacks", "normal"};
    QString csv = QStringLiteral("date;") + cols.join(QLatin1Char(';')) + QLatin1Char('\n');
    const QJsonArray dates = series.value(QStringLiteral("dates")).toArray();
    for (int i = 0; i < dates.size(); ++i) {
        csv += dates[i].toString();
        for (const QString& c : cols) csv += QLatin1Char(';') + QString::number(series.value(c).toArray().at(i).toDouble(), 'f', 0);
        csv += QLatin1Char('\n');
    }
    *contentType = "text/csv; charset=utf-8";
    return csv.toUtf8();
}

QByteArray HttpServer::siteWatchAlertsJson(const QByteArray& rawPath) const {
    const QUrlQuery q = queryOf(rawPath);
    const int asked = q.queryItemValue(QStringLiteral("limit")).toInt();
    return toJson(QJsonObject{{"alerts", m_alerts ? m_alerts->history(q.queryItemValue(QStringLiteral("site")), asked > 0 ? asked : 100) : QJsonArray{}}});
}

// ---- Alertes : evaluation, envoi suivi, nouvelles tentatives ---------------------

// Enregistre les alertes d'un rapport et envoie les NOUVELLES. La cle (regle|site|jour)
// garantit un seul envoi par situation ; l'envoi est suivi (voir sendNotification).
void HttpServer::evaluateSiteWatchAlerts(const QJsonObject& report) {
    if (!m_alerts) return;
    const QString siteId = report.value(QStringLiteral("site_id")).toString();
    if (siteId.isEmpty()) return;
    auto alerts = sitewatch::evaluateAlerts(report, QDate::currentDate(), alertConfigFor(siteId));
    // Destination d'une alerte : celle de sa regle, sinon la liste globale (vide = defaut de morfNotify).
    const QStringList globalTargets = notifyTargets();
    for (sitewatch::Alert& a : alerts)
        if (a.targets.isEmpty()) a.targets = globalTargets;
    const QJsonObject n = notifySettings();
    const auto pending = m_alerts->record(siteId, alerts, n.value(QStringLiteral("min_level")).toString(),
                                          n.value(QStringLiteral("enabled")).toBool());
    for (const auto& p : pending) sendNotification(p);
}

void HttpServer::evaluateAllSiteWatchAlerts() {
    for (const QJsonValue& v : siteWatchReports())
        evaluateSiteWatchAlerts(v.toObject());
    evaluateGitHubAlerts();
    // Echecs d'envoi precedents (morfNotify arrete, reseau coupe) : on retente a chaque passage.
    if (m_alerts)
        for (const auto& p : m_alerts->due()) sendNotification(p);
}

// Envoi a morfNotify, asynchrone : une notification lente ne bloque jamais le service. Le
// resultat REEL (2xx ou non) est enregistre : un echec reste a retenter, il n'est pas perdu.
// Pas de destinataires : morfNotify applique les siens.
void HttpServer::sendNotification(const SiteWatchAlertStore::Pending& p) {
    if (!m_alerts || m_notifyInflight.contains(p.key)) return;
    if (!m_notifyNet) m_notifyNet = new QNetworkAccessManager(this);
    m_notifyInflight.insert(p.key);
    QNetworkRequest req{QUrl(notifyUrl())};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
    req.setTransferTimeout(5000);
    QJsonObject payload{{"title", p.title}, {"message", p.message}, {"level", p.level}};
    if (!p.targets.isEmpty()) payload.insert(QStringLiteral("targets"), QJsonArray::fromStringList(p.targets));
    QNetworkReply* reply = m_notifyNet->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    const QString key = p.key;
    connect(reply, &QNetworkReply::finished, this, [this, reply, key] {
        const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool ok = reply->error() == QNetworkReply::NoError && http >= 200 && http < 300;
        if (m_alerts)
            m_alerts->markDelivery(key, ok, ok ? QString() : (http ? QStringLiteral("HTTP %1").arg(http) : reply->errorString()));
        m_notifyInflight.remove(key);
        reply->deleteLater();
    });
}

// ---- Alertes GitHub ------------------------------------------------------------

// Configuration : seuils et regles dans la portee « github » ; sourdines par depot dans
// « site:github:<depot> » (meme schema que SiteWatch, donc deleteSite() efface tout d'un coup).
github::AlertConfig HttpServer::githubAlertConfigFor(const QString& repo) const {
    if (!m_alerts) return {};
    github::AlertConfig cfg = github::alertConfigFromJson(m_alerts->settings(QStringLiteral("github")));
    if (!repo.isEmpty()) {
        const QJsonObject muted = m_alerts->settings(QStringLiteral("site:github:") + repo)
                                      .value(QStringLiteral("muted")).toObject();
        for (auto it = muted.begin(); it != muted.end(); ++it)
            if (QDate::fromString(it.value().toString(), Qt::ISODate).isValid())
                cfg.muted.insert(it.key(), it.value().toString());
    }
    return cfg;
}

QByteArray HttpServer::githubConfigJson() const {
    QJsonArray rules;
    for (const sitewatch::RuleInfo& r : github::ruleCatalog())
        rules.append(QJsonObject{{"id", r.id}, {"label", r.label}, {"description", r.description},
                                 {"default_level", r.defaultLevel}});
    QJsonArray repos;
    auto* module = m_registry
        ? qobject_cast<GitHubAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("github"))) : nullptr;
    if (module)
        for (const QString& name : module->repositoryNames())
            repos.append(QJsonObject{{"full_name", name}, {"muted",
                m_alerts ? m_alerts->settings(QStringLiteral("site:github:") + name).value(QStringLiteral("muted")).toObject()
                         : QJsonObject{}}});
    const QJsonObject n = notifySettings();
    return toJson(QJsonObject{{"global", github::alertConfigToJson(githubAlertConfigFor(QString()))},
        {"defaults", github::alertConfigToJson(github::AlertConfig())}, {"rules", rules}, {"repos", repos},
        {"notify", QJsonObject{{"enabled", n.value(QStringLiteral("enabled"))}, {"min_level", n.value(QStringLiteral("min_level"))},
                               {"targets", n.value(QStringLiteral("targets"))}}},
        {"delivery_backlog", m_alerts ? m_alerts->failedCount() : 0}});
}

// POST /github/config {settings} : seuils et regles. Tout est borne a la lecture ; les sourdines
// ne se changent pas depuis ce formulaire (elles ont leur propre appel).
QByteArray HttpServer::handleGitHubConfigPost(const QByteArray& body, int& code, QByteArray& reason) {
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (!doc.isObject() || !m_alerts) {
        code = 400; reason = "Bad Request"; return "{\"error\":\"corps JSON invalide\"}";
    }
    QJsonObject out = github::alertConfigToJson(github::alertConfigFromJson(doc.object().value(QStringLiteral("settings")).toObject()));
    out.insert(QStringLiteral("muted"), m_alerts->settings(QStringLiteral("github")).value(QStringLiteral("muted")).toObject());
    m_alerts->saveSettings(QStringLiteral("github"), out);
    evaluateGitHubAlerts();   // les nouveaux reglages s'appliquent tout de suite
    return githubConfigJson();
}

// POST /github/config/mute {repo?, rule, days} : sourdine d'une regle (« * » = toutes), globale ou
// pour un depot ; days = 0 la leve. Une alerte en sourdine reste enregistree, jamais envoyee.
QByteArray HttpServer::handleGitHubMutePost(const QByteArray& body, int& code, QByteArray& reason) {
    const QJsonObject in = QJsonDocument::fromJson(body).object();
    const QString rule = in.value(QStringLiteral("rule")).toString();
    bool known = rule == QLatin1String("*");
    for (const sitewatch::RuleInfo& r : github::ruleCatalog()) if (r.id == rule) known = true;
    if (!m_alerts || !known) { code = 400; reason = "Bad Request"; return "{\"error\":\"regle inconnue\"}"; }
    const QString repo = in.value(QStringLiteral("repo")).toString();
    const QString scope = repo.isEmpty() ? QStringLiteral("github") : QStringLiteral("site:github:") + repo;
    const int days = std::max(0, std::min(365, in.value(QStringLiteral("days")).toInt()));
    QJsonObject s = m_alerts->settings(scope);
    QJsonObject muted = s.value(QStringLiteral("muted")).toObject();
    if (days > 0) muted.insert(rule, QDate::currentDate().addDays(days).toString(Qt::ISODate));
    else muted.remove(rule);
    s.insert(QStringLiteral("muted"), muted);
    m_alerts->saveSettings(scope, s);
    return githubConfigJson();
}

// POST /github/delete {repo} : supprime un depot et toutes ses donnees (trafic, releases, telechargements,
// alertes, sourdines). Irreversible. Si SiteWatch publie de nouveau pour ce depot, il reapparaitra.
QByteArray HttpServer::handleGitHubDeletePost(const QByteArray& body, int& code, QByteArray& reason) {
    const QString repo = QJsonDocument::fromJson(body).object().value(QStringLiteral("repo")).toString();
    auto* module = m_registry
        ? qobject_cast<GitHubAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("github"))) : nullptr;
    if (!module || repo.isEmpty()) { code = 400; reason = "Bad Request"; return "{\"error\":\"depot requis\"}"; }
    if (!module->deleteRepository(repo) || (m_alerts && !m_alerts->deleteSite(QStringLiteral("github:") + repo))) {
        code = 500; reason = "Internal Server Error";
        return toJson(QJsonObject{{"error", "suppression impossible"},
                                  {"detail", module->statusJson().value(QStringLiteral("last_error")).toString()}});
    }
    return toJson(QJsonObject{{"deleted", repo}});
}

// Evalue les regles de chaque depot et envoie les NOUVELLES alertes (cle stable : un seul envoi par
// situation). Le premier passage sur un depot est un etat des lieux silencieux.
void HttpServer::evaluateGitHubAlerts() {
    auto* module = m_registry
        ? qobject_cast<GitHubAnalyticsModule*>(m_registry->firstOfType(QStringLiteral("github"))) : nullptr;
    if (!m_alerts || !module) return;
    const QStringList globalTargets = notifyTargets();
    const QJsonObject n = notifySettings();
    for (const QString& name : module->repositoryNames()) {
        auto alerts = github::evaluateAlerts(module->repository(name), QDate::currentDate(), githubAlertConfigFor(name));
        for (sitewatch::Alert& a : alerts)
            if (a.targets.isEmpty()) a.targets = globalTargets;
        const auto pending = m_alerts->record(QStringLiteral("github:") + name, alerts,
                                              n.value(QStringLiteral("min_level")).toString(),
                                              n.value(QStringLiteral("enabled")).toBool());
        for (const auto& p : pending) sendNotification(p);
    }
}

QByteArray HttpServer::landingPage() {
    // Page autonome : ni CDN, ni fichier externe. Le service doit rester
    // consultable sur un reseau local sans acces Internet, et s'installer par
    // simple copie du binaire (aucun dossier de ressources a deployer).
    //
    // Le catalogue d'analyses est lu depuis /analyses : la page ne code en dur
    // aucune analyse, elle sait seulement les METTRE EN FORME. Ajouter une
    // analyse cote serveur la fait apparaitre ici sans toucher a cette page
    // (elle s'affichera avec le rendu generique tant qu'aucun rendu dedie
    // n'est ecrit pour elle).
    return R"HTML(<!doctype html>
<html lang="fr">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<!--theme-head-->
<title>morfAnalytics - Météo</title>
<style>
  * { box-sizing: border-box; }
  body { margin: 0; padding: 2.5rem 1.25rem 5rem; background: var(--bg); color: var(--fg);
         font-family: system-ui, -apple-system, "Segoe UI", sans-serif; line-height: 1.5; }
  .wrap { max-width: 72rem; margin: 0 auto; }
  /* En-tete + filtres collants : les filtres (contexte, boutons) restent
     accessibles quel que soit le defilement, et changer un filtre ne renvoie
     plus en haut de la page. */
  header.top { margin-bottom: 1.4rem; position: sticky; top: 0; z-index: 20;
    background: var(--bg); border-bottom: 1px solid var(--line); padding-bottom: .6rem; }
  h1 { margin: 0 0 .2rem; font-size: 2rem; letter-spacing: -.025em; }
  .version-badge { font-size: .8rem; font-weight: 600; vertical-align: middle;
                   color: var(--accent);
                   background: color-mix(in srgb, var(--accent) 12%, transparent);
                   border: 1px solid color-mix(in srgb, var(--accent) 30%, transparent);
                   border-radius: 999px; padding: .1rem .5rem; margin-left: .4rem; }
  .sub { margin: 0; color: var(--muted); }

  h2.section { font-size: .8rem; text-transform: uppercase; letter-spacing: .08em;
               color: var(--muted); margin: 2.5rem 0 .9rem; font-weight: 600; }

  .grid { display: grid; gap: 1.25rem;
          grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .analysis-row + .analysis-row { margin-top: 1.25rem; }
  .analysis-row .card { height: 100%; }
  .analysis-row.solo { grid-template-columns: minmax(0, 1fr); }
  .card { background: var(--card); border: 1px solid var(--line); border-radius: .75rem;
          padding: 1.35rem 1.5rem; }
  .card h3 { margin: 0 0 1rem; font-size: 1.05rem; font-weight: 650; }
  .card h4 { margin: 1.4rem 0 .65rem; font-size: .95rem; }
  .card h4:first-child { margin-top: 0; }
  .card.wide { grid-column: 1 / -1; }
  .summary { margin: 0 0 2rem; }
  .summary h2 { margin: 0 0 .65rem; font-size: .8rem; text-transform: uppercase;
                letter-spacing: .08em; color: var(--muted); font-weight: 600; }
  .summary .summary-main { font-size: 1.2rem; font-weight: 600; margin: 0 0 .45rem; }
  .summary .summary-lines { margin: 0; color: var(--muted); }
  .summary .summary-lines span + span::before { content: " · "; }
  /* Vue rapide : trois cartes (grandeur, valeur, lecture), lisibles d'un coup d'oeil. */
  .quick { display: grid; grid-template-columns: repeat(auto-fit, minmax(11rem, 1fr)); gap: .8rem; margin: .2rem 0 .8rem; }
  .quick .qcard { border: 1px solid var(--line); border-radius: 10px; padding: .6rem .8rem; }
  .quick .qlabel { display: block; font-size: .78rem; text-transform: uppercase; color: var(--muted); }
  .quick .qval { display: block; font-size: 1.7rem; font-weight: 600; font-variant-numeric: tabular-nums; }
  .quick .qsub { display: block; color: var(--soft); font-size: .9rem; }
  .quick .qgauge { display: block; height: 5px; margin: .3rem 0 .25rem; border-radius: 3px; overflow: hidden;
    background: color-mix(in srgb, var(--line) 70%, transparent); }
  .quick .qgauge i { display: block; height: 100%; background: var(--accent); border-radius: 3px; }
  .summary h2.ins-h { margin-top: 1.6rem; }
  .ins-list { border: 1px solid var(--line); border-radius: 12px; padding: .2rem 1rem; }
  .ins-row { display: flex; gap: .7rem; align-items: flex-start; padding: .55rem .2rem;
    border-bottom: 1px solid var(--line); line-height: 1.4; }
  .ins-row:last-child { border-bottom: 0; }
  .ins-row .ic { flex: none; width: 1.7rem; height: 1.7rem; border-radius: 50%; display: inline-flex;
    align-items: center; justify-content: center; font-size: .85rem; font-weight: 700; color: #fff; background: var(--accent); }
  .ins-row.good .ic { background: var(--ok); } .ins-row.warn .ic { background: var(--warn); }
  .ins-row.bad .ic { background: var(--bad); }
  /* Facteurs observes derriere un niveau du diagnostic (coche = critere rempli). */
  .factors { margin: .8rem 0 0; font-size: .9rem; }
  .factors ul { list-style: none; margin: .25rem 0 0; padding: 0; }
  .factors li.no { color: var(--muted); }
  .measure-event { margin: .9rem 0 0; padding: .6rem .8rem; border-left: 3px solid var(--warn); background: var(--field); border-radius: 0 8px 8px 0; font-size: .9rem; }

  dl { display: grid; grid-template-columns: auto 1fr; gap: .35rem .9rem; margin: 0; }
  dt { color: var(--muted); white-space: nowrap; }
  dd { min-width: 0; margin: 0; text-align: right; font-variant-numeric: tabular-nums;
       white-space: nowrap; }
  dd.wide-value { grid-column: 1 / -1; white-space: normal; }

  .hero { font-size: 2.6rem; font-weight: 600; letter-spacing: -.03em; line-height: 1.1; }
  .hero .unit { font-size: 1.2rem; color: var(--muted); font-weight: 400; }
  .hero-sub { color: var(--muted); margin-top: .15rem; }
  .quote { font-size: 1.15rem; font-weight: 500; }

  .chips { display: flex; flex-wrap: wrap; gap: .4rem; margin-top: .9rem; }
  .chip { background: color-mix(in srgb, var(--accent) 10%, transparent);
          border: 1px solid color-mix(in srgb, var(--accent) 25%, transparent);
          color: var(--fg); border-radius: 999px; padding: .15rem .65rem; font-size: .85rem;
          font-variant-numeric: tabular-nums; }
  .chip b { font-weight: 600; }

  .badge { display: inline-block; border-radius: 999px; padding: .1rem .6rem;
           font-size: .85rem; font-weight: 600; }
  .badge.ok   { background: color-mix(in srgb, var(--ok) 18%, transparent);   color: var(--ok); }
  .badge.warn { background: color-mix(in srgb, var(--warn) 20%, transparent); color: var(--warn); }
  .badge.bad  { background: color-mix(in srgb, var(--bad) 18%, transparent);  color: var(--bad); }
  .badge.ctx-badge { font-size: .72rem; font-weight: 600; vertical-align: middle;
           background: color-mix(in srgb, var(--accent) 16%, transparent);
           color: var(--accent); }
  .ctx-select { font-size: .85rem; display: inline-flex; align-items: center; gap: .3rem; }
  .ctx-select select { font: inherit; padding: .15rem .4rem; }

  .note { font-size: .9rem; color: var(--muted); margin: .9rem 0 0; }
  .warning { font-size: .82rem; margin: .8rem 0 0; padding: .5rem .7rem; border-radius: .4rem;
             background: color-mix(in srgb, var(--warn) 12%, transparent);
             border-left: 3px solid var(--warn); }
  .unavailable { color: var(--muted); font-size: .9rem; }
  .learning { color: var(--muted); font-size: .9rem; }
  .learning p { margin: .55rem 0 0; }
  .progress { height: .45rem; margin-top: .5rem; border-radius: 999px;
              overflow: hidden; background: color-mix(in srgb, var(--muted) 18%, transparent); }
  .progress span { display: block; height: 100%; border-radius: inherit; background: var(--accent); }
  /* Prévu vs observé : en-tête de fiabilité. La MAE (référence) est mise en
     avant ; l'indice sur 100 reste secondaire (couleur atténuée, plus petit). */
  .fc-headline { margin-bottom: .4rem; }
  .fc-headline .fc-mae { margin: .55rem 0 .15rem; font-size: 1.05rem; }
  .fc-headline .fc-index { margin: 0; color: var(--muted); font-size: .92rem; }
  .fc-detail h4 { margin: 1.1rem 0 .35rem; font-size: .95rem; }
  .fc-detail h4:first-child { margin-top: .6rem; }
  details.maintenance { margin-top: 2.5rem; }
  details.maintenance > summary { cursor: pointer; color: var(--muted); font-size: .8rem;
                                  text-transform: uppercase; letter-spacing: .08em; font-weight: 600; }
  details.maintenance[open] > summary { margin-bottom: .9rem; }

  table { width: 100%; border-collapse: collapse; font-size: .92rem; }
  th, td { text-align: right; padding: .55rem .4rem; border-bottom: 1px solid var(--line); }
  th:first-child, td:first-child { text-align: left; }
  th { color: var(--muted); font-weight: 500; font-size: .8rem; }
  tbody tr:last-child td { border-bottom: none; }
  .scroll { overflow-x: auto; }
  details.analysis-detail { margin-top: 1rem; }
  details.analysis-detail > summary { cursor: pointer; color: var(--accent); font-size: .9rem; }
  details.analysis-detail[open] > summary { margin-bottom: .8rem; }
  details.advanced-section { margin-top: 2.75rem; }
  details.advanced-section > summary { cursor: pointer; color: var(--muted); font-size: .8rem;
                                       text-transform: uppercase; letter-spacing: .08em; font-weight: 650; }
  details.advanced-section[open] > summary { margin-bottom: .9rem; }
  details.service-details { margin-top: 2.75rem; }
  details.service-details > summary { cursor: pointer; color: var(--muted); font-size: .8rem;
                                      text-transform: uppercase; letter-spacing: .08em; font-weight: 650; }
  details.service-details[open] > summary { margin-bottom: .9rem; }

  .bars { display: grid; gap: .3rem; margin-top: .3rem; }
  .bar-row { display: grid; grid-template-columns: 4.5rem 1fr auto; gap: .5rem;
             align-items: center; font-size: .85rem; }
  .bar { height: .55rem; border-radius: 999px; background: var(--accent); min-width: 2px; }
  .bar-track { background: color-mix(in srgb, var(--muted) 15%, transparent);
               border-radius: 999px; }

  button { font: inherit; font-size: .88rem; border-radius: .45rem; cursor: pointer;
           padding: .4rem .85rem; border: 1px solid var(--line);
           background: var(--card); color: var(--fg); }
  button:hover { border-color: var(--accent); }
  button:disabled { opacity: .5; cursor: default; }
  button.danger { color: var(--bad);
                  border-color: color-mix(in srgb, var(--bad) 40%, transparent); }
  button.danger:hover { background: color-mix(in srgb, var(--bad) 10%, transparent); }
  .actions { display: flex; flex-wrap: wrap; gap: .5rem; align-items: center;
             margin-top: .6rem; }
  .field { display: flex; flex-direction: column; gap: .2rem; font-size: .82rem;
           color: var(--muted); }
  input[type="datetime-local"], select {
    font: inherit; font-size: .88rem; color: var(--fg); background: var(--bg);
    border: 1px solid var(--line); border-radius: .45rem; padding: .35rem .5rem; }
  .cleanup-result { font-size: .88rem; margin-top: .6rem; }
  .cleanup-result.ok { color: var(--ok); }
  .cleanup-result.err { color: var(--bad); }
  .collect-status { font-size: .82rem; color: var(--muted); }
  .collect-status.ok { color: var(--ok); }
  .collect-status.err { color: var(--bad); }
  .refresh-line { display: flex; align-items: center; gap: .6rem; margin-top: .5rem;
                  font-size: .82rem; color: var(--muted); }

  .anomaly { font-size: 2rem; font-weight: 600; letter-spacing: -.02em; }
  .anomaly.warm { color: var(--warm); }
  .anomaly.cold { color: var(--cold); }

  svg.spark { width: 100%; height: 7rem; display: block; margin-top: .3rem; }
  .spark-grid { stroke: var(--line); stroke-width: .6; }
  .spark-label { fill: var(--muted); font-size: 3px; font-family: inherit; }
  .spark-point { fill: var(--accent); stroke: var(--card); stroke-width: .8; }
  code { background: color-mix(in srgb, var(--muted) 15%, transparent);
         padding: .1rem .35rem; border-radius: .25rem; font-size: .85em; }
  textarea { font: inherit; font-size: .88rem; color: var(--fg); background: var(--bg);
             border: 1px solid var(--line); border-radius: .45rem; padding: .4rem .55rem;
             resize: vertical; min-height: 3.2rem; }
  .obs-fields { display: flex; flex-wrap: wrap; gap: 1rem; }
  .obs-types { display: flex; flex-wrap: wrap; gap: .35rem .9rem; margin-top: .35rem; }
  .obs-types label { display: inline-flex; align-items: center; gap: .35rem; color: var(--fg);
                     font-size: .9rem; }
  .obs-item { border: 1px solid var(--line); border-radius: .6rem; padding: .9rem 1.1rem;
              margin-top: .8rem; }
  .obs-item .obs-when { font-weight: 600; }
  .obs-item .obs-meta { color: var(--muted); font-size: .85rem; margin: .15rem 0 .5rem; }
  .obs-item .obs-text { margin: .3rem 0 .7rem; white-space: pre-wrap; }
  footer { margin-top: 3rem; font-size: .82rem; color: var(--muted); }
  @media (max-width: 42rem) {
    body { padding: 1.5rem 1rem 3rem; }
    .card { padding: 1.15rem; }
    h1 { font-size: 1.7rem; }
    .grid { grid-template-columns: minmax(0, 1fr); }
  }
</style>
</head>
<body>
<div class="wrap">
  <header class="top">
    <!--nav-back-->
    <h1>Analyse de la météo <span id="version-badge" class="version-badge"></span><!--theme-toggle--></h1>
    <p class="sub">Analyses avancées - <span id="hostline">…</span></p>
    <p class="tabs" style="margin:.2rem 0 .6rem">
      <span class="tab on" style="display:inline-block;padding:.25rem .7rem;border:1px solid var(--accent);background:var(--sel);color:var(--sel-ink);border-radius:999px;margin-right:.4rem;font-size:.9rem">Analyses</span>
      <a class="tab" href="/meteohub/graphs" style="display:inline-block;padding:.25rem .7rem;border:1px solid var(--line);color:var(--soft);border-radius:999px;font-size:.9rem;text-decoration:none">Graphiques</a>
    </p>
    <div class="refresh-line">
      <span>Analyses actualisées : <span id="refreshed">…</span></span>
      <label class="ctx-select">Contexte :
        <select id="ctx-override" title="Force le contexte des analyses. Auto = chaque analyse utilise son défaut (météo=extérieur, confort=intérieur).">
          <option value="auto" selected>Auto (défaut de l'analyse)</option>
          <option value="out">Extérieur (OUT)</option>
          <option value="in">Intérieur (IN)</option>
          <option value="both">Les deux (relation)</option>
        </select>
      </label>
      <button id="refresh-btn" type="button" title="Lance une collecte depuis l'appareil (récupère les nouvelles mesures) puis recalcule les analyses.">Collecter et actualiser</button>
      <button id="redraw-btn" type="button" title="Recalcule les analyses sur les données déjà collectées, sans nouvelle collecte.">Rafraîchir l'affichage</button>
      <span id="collect-status" class="collect-status"></span>
    </div>
  </header>

  <section id="summary" class="card summary" hidden aria-live="polite"></section>

  <div id="groups"></div>

  <section id="observations">
    <h2 class="section">Observations météo</h2>
    <div class="card wide">
      <p class="note" style="margin-top:0">Vos observations directes - orage, vent
        fort, grêle, éclaircie… - rattachées à une période. Elles complètent les
        mesures : la station enregistre température, humidité et pression ; le reste,
        c'est vous qui l'avez vu. Elles sont conservées à part des mesures et
        survivent à une purge du cache.</p>

      <form id="obs-form" autocomplete="off">
        <input type="hidden" id="obs-id">
        <div class="obs-fields">
          <label class="field">Début
            <input type="datetime-local" id="obs-start" required></label>
          <label class="field">Fin
            <input type="datetime-local" id="obs-end" required></label>
        </div>
        <div class="field" style="margin-top:.9rem">Types observés
          <div id="obs-types" class="obs-types"></div>
        </div>
        <label class="field" style="margin-top:.9rem">Observation
          <textarea id="obs-desc" rows="3"
            placeholder="Ce que vous avez vu : enchaînement des phases, direction, accalmie…"></textarea></label>
        <div class="actions">
          <button type="submit" id="obs-save">Enregistrer l'observation</button>
          <button type="button" id="obs-cancel" hidden>Annuler la modification</button>
          <span id="obs-msg" class="cleanup-result"></span>
        </div>
      </form>

      <h4>Observations enregistrées</h4>
      <div id="obs-list"><p class="unavailable">…</p></div>
    </div>
  </section>

  <details class="service-details">
    <summary>Service et collecte</summary>
    <div class="grid">
      <div class="card">
        <h3>Service</h3>
        <dl>
          <dt>État</dt><dd id="state">…</dd>
          <dt>Version</dt><dd id="version">…</dd>
          <dt>Machine</dt><dd id="host">…</dd>
        </dl>
      </div>
      <div class="card">
        <h3>Collecte</h3>
        <dl>
          <dt>Source</dt><dd id="source">…</dd>
          <dt>Mesures en cache</dt><dd id="points">…</dd>
          <dt>Période couverte</dt><dd id="period">…</dd>
          <dt>Dernière collecte</dt><dd id="lastsync">…</dd>
        </dl>
        <div id="collecte-warn"></div>
      </div>
    </div>
  </details>

  <details class="maintenance">
    <summary>Maintenance avancée</summary>
    <div class="grid">
    <div class="card">
      <h3>Neutraliser une plage</h3>
      <p class="note" style="margin-top:0">Marque comme manquantes les valeurs d'une
        période (capteur resté en défaut, valeurs douteuses…). Les lignes restent en
        place : rien n'est re-téléchargé depuis l'appareil.</p>
      <div class="actions">
        <label class="field">Du <input type="datetime-local" id="inv-from"></label>
        <label class="field">Au <input type="datetime-local" id="inv-to"></label>
        <label class="field">Canal
          <select id="inv-channel">
            <option value="">tous</option>
            <option value="temp">température</option>
            <option value="hum">humidité</option>
            <option value="pres">pression</option>
          </select>
        </label>
      </div>
      <div class="actions">
        <button id="inv-preview" type="button">Compter</button>
        <button id="inv-apply" type="button" class="danger" hidden>Neutraliser</button>
      </div>
      <div id="inv-result" class="cleanup-result"></div>
    </div>
    <div class="card">
      <h3>Purge totale</h3>
      <p class="note" style="margin-top:0">Vide entièrement le cache local, puis le
        reconstruit au prochain cycle de collecte avec <strong>ce que l'appareil
        contient encore</strong>, et seulement cela. Si l'historique de MeteoHub a été
        vidé, ou sa carte SD changée, les mesures plus anciennes n'existent plus que
        dans ce cache : la purge les efface <strong>définitivement</strong>. Sont aussi
        perdues les neutralisations de plage. Sont conservés : les annotations et les
        points réintégrés (état du service), et les mesures d'origine présentes sur
        l'appareil, jamais touchées.</p>
      <div class="actions">
        <button id="purge-all" type="button" class="danger">Vider le cache</button>
      </div>
      <div id="purge-result" class="cleanup-result"></div>
    </div>
    <div class="card" style="grid-column:1/-1">
      <h3>Points écartés</h3>
      <p class="note" style="margin-top:0">Mesures que la qualification retire des
        analyses (pic isolé, hors bornes, démarrage à froid marqué par MeteoHub, sonde
        hors conditions), sans jamais les
        effacer du cache. Même liste que les croix grises des Graphiques. Un point
        jugé réel se réintègre (réversible) ; les relevés de panne franche
        (pression hors 300-1200&nbsp;hPa) sont, eux, rejetés dès l'import.</p>
      <div class="actions">
        <label class="field">Période
          <select id="susp-hours">
            <option value="24">24 h</option>
            <option value="168" selected>7 jours</option>
            <option value="720">30 jours</option>
          </select>
        </label>
        <label class="field"><input type="checkbox" id="susp-excl"> inclure « sonde hors conditions »</label>
        <button id="susp-list" type="button">Lister</button>
      </div>
      <div id="susp-result" class="cleanup-result"></div>
    </div>
    </div>
  </details>

  <footer>
    État détaillé au format JSON : <code>/status</code>, <code>/modules</code>,
    <code>/analyses</code>, <code>/meteohub/series</code>,
    <code>/meteohub/events</code>, <code>/meteohub/diagnosis</code>, <code>/healthz</code>.
    Les mesures d'origine restent sur MeteoHub, seule source de vérité ;
    ce service travaille sur une copie en lecture seule.
  </footer>
</div>

<script>
const GROUP_LABELS = {
  nowcast: 'Conditions et prévision locale',
  climat: 'Climatologie',
  qualite: 'Qualité des données',
  avancé: 'Analyses approfondies'
};

// Les noms de champs de l'API restent stables pour les integrations, mais ils
// ne doivent jamais devenir des intitulés bruts dans l'interface.
const FIELD_LABELS = {
  days: 'Période analysée', window_days: 'Période analysée',
  heat_threshold: 'Seuil de chaleur', cold_threshold: 'Seuil de froid',
  min_days: 'Durée minimale', threshold: 'Sensibilité de détection',
  max_lag_hours: 'Décalage maximal recherché', channel: 'Mesure analysée',
  total_anomalies: 'Valeurs inhabituelles détectées', residual_std: 'Variations non expliquées',
  ctx: 'Contexte',
  // Confort intérieur (indoor_comfort)
  temperature: 'Température', humidity: 'Humidité', dew_point: 'Point de rosée',
  absolute_humidity: 'Humidité absolue', comfort: 'Confort',
  temperature_zone: 'Zone de température', humidity_zone: "Zone d'humidité",
  mold_risk: 'Risque de moisissure',
  // Comportement thermique du bâtiment (thermal_behaviour)
  indoor_temp: 'Température intérieure', outdoor_temp: 'Température extérieure',
  gap: 'Écart intérieur / extérieur', indoor_amplitude: 'Amplitude intérieure',
  outdoor_amplitude: 'Amplitude extérieure', damping: 'Amortissement',
  correlation: 'Corrélation', lag_hours: 'Décalage (heures)',
  inertia: 'Inertie', window_hours: 'Fenêtre analysée (heures)',
  // Réactivité du bâtiment (indoor_inertia_model)
  gain: 'Gain (°C int. / °C ext.)', offset: 'Apport propre (offset °C)',
  fit_r2: 'Qualité du modèle (R²)', rmse: 'Erreur type (RMSE °C)',
  mae: 'Erreur moyenne (MAE °C)', predicted_indoor: 'Intérieur prédit',
  residual: 'Écart réel / modèle', model_quality: 'Fiabilité du modèle',
  // Prévu vs observé (forecast_vs_observed) : rendu dédié (renderer), ces libellés
  // ne servent que de repli. Les indicateurs détaillés vivent désormais par
  // fenêtre (windows[]) et par type de température (tmin/tmax).
  forecasts_in_cache: 'Prévisions en cache', incomplete_days: 'Jours incomplets'
};

const humanLabel = (key) => FIELD_LABELS[key] || key
  .replace(/_/g, ' ').replace(/\b\w/g, (c) => c.toUpperCase());
const channelLabel = (key) => ({ temp: 'Température', hum: 'Humidité', pres: 'Pression' }[key] || key);
const pairLabel = (pair) => String(pair).split('~').map(channelLabel).join(' et ');

const esc = (s) => String(s).replace(/[&<>"]/g, (c) =>
  ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

const fmtDate = (ts) => (!ts || ts <= 0)
  ? 'jamais' : new Intl.DateTimeFormat('fr-FR', {
    dateStyle: 'medium', timeStyle: 'short'
  }).format(new Date(ts * 1000));
const fmtDay = (iso) => {
  const d = new Date(iso);
  return isNaN(d) ? iso : d.toLocaleDateString('fr-FR');
};
const num = (v, unit) => (v === undefined || v === null)
  ? '-' : `${v}${unit ? ' ' + unit : ''}`;

const riskBadge = (level) => {
  const cls = ['élevé', 'très élevé', 'sec', 'très sec'].includes(level)
    ? 'bad' : (level === 'modéré' ? 'warn' : 'ok');
  return `<span class="badge ${cls}">${esc(level)}</span>`;
};

// Date + heure compacte, sans ambiguite de jour (les fenetres d'analyse
// s'etalent parfois sur plusieurs jours).
const fmtEvent = (ts) => (!ts || ts <= 0) ? '' :
  new Date(ts * 1000).toLocaleString('fr-FR',
    { day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit' });

// Phrases d'evenements temporels (source commune MeteoEvents), injectees dans
// tout bloc qui les porte : changement de tendance, changement de regime,
// dernier croisement Interieur/Exterieur. C'est ce qui fait passer une analyse
// de « voici la valeur » a « voici quand le comportement a change ».
function eventLines(r) {
  let html = '';
  if (r.trend_shift) {
    const s = r.trend_shift;
    html += `<p class="note">Changement de tendance vers ${fmtEvent(s.ts)} :
      ${esc(s.from)} → ${esc(s.to)}.</p>`;
  }
  if (r.regime_shift) {
    const s = r.regime_shift;
    const parts = (s.parts || []).map((p) =>
      `${esc(p.metric_name)} ${esc(p.from)} → ${esc(p.to)}`).join(', ');
    html += `<p class="note">Changement de régime vers ${fmtEvent(s.ts)} : ${parts}.</p>`;
  }
  if (r.last_crossing) {
    const c = r.last_crossing;
    const sense = c.out_rising ? 'passe au-dessus de' : 'repasse sous';
    html += `<p class="note">Dernier croisement vers ${fmtEvent(c.ts)} :
      l'extérieur ${sense} l'intérieur à ${num(c.value, '°C')}.</p>`;
  }
  return html;
}

function notes(r) {
  let html = eventLines(r);
  if (r.warning) html += `<p class="warning">${esc(r.warning)}</p>`;
  if (r.storm_note) html += `<p class="warning">${esc(r.storm_note)}</p>`;
  if (r.note) html += `<p class="note">${esc(r.note)}</p>`;
  return html;
}

function dl(rows) {
  const body = rows.filter((r) => r[1] !== undefined && r[1] !== null)
    .map(([k, v]) => `<dt>${esc(k)}</dt><dd>${v}</dd>`).join('');
  return `<dl>${body}</dl>`;
}

// Une valeur reste a droite de son libelle tant que les deux tiennent sur la
// meme ligne. Sinon, elle prend la ligne suivante et toute la largeur : aucun
// mot n'est coupe, et le libelle ne peut jamais etre recouvert.
function fitDefinitionLists() {
  document.querySelectorAll('dl dd').forEach((value) => {
    value.classList.remove('wide-value');
    if (value.scrollWidth > value.clientWidth + 1)
      value.classList.add('wide-value');
  });
}

// Derniers resultats et etat des collecteurs : la fraicheur des mesures vient de /modules,
// qui arrive independamment des analyses ; chacun des deux rappelle renderSummary().
let LAST = null;
let STATUS = null;

// ---- « À retenir » : constats en phrases simples, points d'attention en premier ----
function buildInsights(r, diag, st) {
  const L = [];
  const add = (lvl, icon, html) => L.push({ lvl, icon, html });
  const now = Date.now() / 1000;
  const f1 = (v) => Number(v).toFixed(1).replace('.', ',');
  const age = (s) => s < 90 ? 'moins de 2 min' : s < 5400 ? Math.round(s / 60) + ' min'
    : s < 172800 ? Math.round(s / 3600) + ' h' : Math.round(s / 86400) + ' j';
  const day = (ts) => new Date(ts * 1000).toLocaleDateString('fr-FR', { day: 'numeric', month: 'short' });

  // 1. Fraicheur : sans mesure recente, tout le reste de la page est perime.
  if (st) [['collector_out', 'extérieure'], ['collector', 'intérieure']].forEach(([k, label]) => {
    const c = st[k];
    if (!c || !c.last_ts) return;
    const a = now - c.last_ts;
    if (a > 3600) add('bad', '!', `<b>Aucune mesure ${label} depuis ${age(a)}</b> : le capteur ne répond peut-être plus (dernière mesure le ${fmtDate(c.last_ts)}).`);
    else if (a > 1800) add('warn', '!', `Dernière mesure ${label} il y a ${age(a)} : la remontée est en retard.`);
    if (c.ok === false) add('warn', '!', `La dernière collecte ${label} a échoué : ${esc(c.error || 'raison inconnue')}.`);
  });

  // 2. Alertes locales (chaleur, air sec, brouillard, gel, pression) et diagnostic.
  const risks = [r.heat_risk, r.dry_air, r.fog_risk, r.frost_risk]
    .filter((x) => x && x.ok !== false && ['modéré', 'élevé', 'très élevé', 'sec', 'très sec'].includes(x.risk));
  risks.forEach((x) => add(['élevé', 'très élevé', 'très sec'].includes(x.risk) ? 'bad' : 'warn', '!',
    `<b>${esc(x.title || 'Condition à surveiller')}</b> : ${esc(x.risk)}.`));
  const pt = r.pressure_trend;
  if (pt && pt.storm_warning) add('bad', '!', '<b>Chute rapide de la pression</b> : dégradation possible dans les heures qui viennent.');
  let diagAlerts = 0;
  if (diag && diag.valid) [['precipitation', 'Précipitations'], ['fog', 'Brouillard'], ['frost', 'Gel']].forEach(([k, t]) => {
    if (diag[k] && diag[k] !== 'none' && DIAG_LEVEL[diag[k]]) {
      diagAlerts++;
      add(diag[k] === 'high' ? 'bad' : 'warn', '!', `<b>${t}</b> : ${DIAG_LEVEL[diag[k]][1].toLowerCase()}.`);
    }
  });
  if (!risks.length && !(pt && pt.storm_warning) && !diagAlerts) add('good', '✓', '<b>Aucune alerte locale</b> détectée.');

  // 3. Ecart a la normale du jour.
  const nm = r.normals;
  if (nm && nm.ok !== false && nm.anomaly !== undefined && nm.anomaly !== null) {
    const a = nm.anomaly, abs = Math.abs(a);
    const txt = abs < 1 ? 'proche de la normale' : `${f1(abs)} °C ${a > 0 ? 'au-dessus' : 'en dessous'} de la normale`;
    add(abs >= 5 ? 'warn' : 'info', abs < 1 ? '=' : a > 0 ? '▲' : '▼',
      `Aujourd’hui : <b>${txt}</b> (${f1(nm.today_temp)} °C pour une normale de ${f1(nm.normal_temp)} °C).` +
      (nm.years < 3 ? ' <span class="muted">Normale calculée sur peu d’années d’historique.</span>' : ''));
  }

  // 4. Confort interieur, avec l'ecart dedans / dehors.
  const ic = r.indoor_comfort;
  if (ic && ic.ok !== false && ic.temperature !== undefined) {
    const notOk = ic.comfort && ic.comfort !== 'confortable';
    const mold = ic.mold_risk && ic.mold_risk !== 'faible';
    const out = r.current && r.current.temperature !== undefined ? r.current.temperature : null;
    const diff = out === null ? null : ic.temperature - out;
    add(notOk || mold ? 'warn' : 'good', notOk || mold ? '!' : '✓',
      `Intérieur : <b>${f1(ic.temperature)} °C</b>` + (ic.humidity !== undefined ? ` et ${Math.round(ic.humidity)} % d’humidité` : '') +
      (ic.comfort ? ` : ${esc(ic.comfort)}` : '') + (mold ? `, risque de moisissure ${esc(ic.mold_risk)}` : '') + '.' +
      (diff !== null && Math.abs(diff) >= 1 ? ` Il fait ${f1(Math.abs(diff))} °C ${diff > 0 ? 'de plus' : 'de moins'} dedans que dehors.` : ''));
  }

  // 5. Fiabilite des previsions des derniers jours.
  const fv = r.forecast_vs_observed, h = fv && fv.ok !== false && fv.headline;
  if (h && h.sufficient && h.mae !== undefined)
    add(h.index < 40 ? 'warn' : 'info', '≈',
      `Les prévisions des ${h.window_days} derniers jours se sont écartées de <b>${f1(h.mae)} °C</b> en moyenne (${esc(String(h.quality || '').toLowerCase())}).`);

  // 6. Records battus recemment (depuis le debut des mesures disponibles).
  const rc = r.records;
  if (rc && rc.ok !== false) {
    const span = rc.from_ts && rc.to_ts ? Math.round((rc.to_ts - rc.from_ts) / 86400) : 0;
    [['temperature', 'max', 'chaleur', '°C'], ['temperature', 'min', 'froid', '°C'],
     ['pressure', 'max', 'pression haute', 'hPa'], ['pressure', 'min', 'pression basse', 'hPa']].forEach(([m, k, label, unit]) => {
      const o = rc[m];
      if (!o || o[k] === undefined || !o[k + '_ts'] || now - o[k + '_ts'] > 3 * 86400) return;
      add('info', '★', `Record de ${label} depuis le début des mesures${span ? ` (${span} jours)` : ''} : <b>${f1(o[k])} ${unit}</b> le ${day(o[k + '_ts'])}`);
    });
  }

  // 7. Qualite des donnees : des jours incomplets faussent les statistiques.
  const dq = r.data_quality;
  if (dq && dq.ok !== false && dq.partial_days > 0) {
    const last = (dq.incomplete || []).slice().sort((a, b) => String(b.date).localeCompare(String(a.date)))[0];
    const lastTs = last ? Date.parse(last.date + 'T12:00:00') / 1000 : 0;
    add(last && now - lastTs < 3 * 86400 ? 'warn' : 'info', '·',
      `${dq.partial_days} journée(s) incomplète(s) sur ${dq.days_seen}` +
      (last ? ` (la plus récente : ${day(lastTs)}, ${Math.round(last.completeness)} % des mesures attendues)` : '') +
      '. Les statistiques de ces jours sont moins fiables.');
  }

  const ord = { bad: 0, warn: 1, good: 2, info: 3 };
  return L.sort((a, b) => ord[a.lvl] - ord[b.lvl]);
}

function renderSummary(results, diag) {
  const summary = document.getElementById('summary');
  const current = results.current;
  if (!current || current.ok === false || current.temperature === undefined) {
    summary.hidden = true;
    return;
  }

  const temp = current.temperature;
  // Le diagnostic (situation interpretee) prime sur le simple seuil de temperature.
  const sit = diag && diag.valid ? DIAG_SITUATION[diag.primary] : null;
  let headline = sit ? sit[0] + '.'
    : temp >= 30 ? 'Conditions très chaudes.'
    : temp >= 25 ? 'Conditions chaudes.'
    : temp <= 0 ? 'Conditions hivernales.' : 'Conditions locales stables.';
  const lines = [];

  const trend = results.temp_trend;
  const pressure = results.pressure_trend;
  // Trois cartes : ce qu'il fait maintenant, avant le pourquoi (tout le reste de la page).
  const fogLvl = diag && diag.valid && diag.fog && diag.fog !== 'none'
    ? 'Brouillard : ' + DIAG_LEVEL[diag.fog][1].toLowerCase() : 'Pas de signe de brouillard';
  const gauge = (pct) => pct === undefined ? ''
    : `<span class="qgauge"><i style="width:${Math.max(2, Math.min(100, pct))}%"></i></span>`;
  const card = (label, value, sub, pct) =>
    `<div class="qcard"><span class="qlabel">${label}</span><span class="qval">${value}</span>` +
    gauge(pct) + `<span class="qsub">${sub}</span></div>`;
  const quick = '<div class="quick">' +
    card('Température', num(temp, '°C'), esc((trend && trend.ok !== false && trend.tendency) || ''), (temp + 10) * 2) +
    (current.humidity !== undefined ? card('Humidité', num(current.humidity, '%'), esc(fogLvl), current.humidity) : '') +
    (current.pressure !== undefined
      ? card('Pression', num(current.pressure, 'hPa'),
             esc((pressure && pressure.ok !== false && pressure.tendency) || ''),
             (current.pressure - 970) * 100 / 80) : '') +
    '</div>';

  const forecast = results.zambretti;
  if (forecast && forecast.ok !== false && forecast.forecast)
    lines.push(esc(forecast.forecast));

  const insights = buildInsights(results, diag, STATUS);
  const insHtml = insights.length
    ? '<h2 class="ins-h">À retenir</h2><div class="ins-list">' + insights.map((x) =>
        `<div class="ins-row ${x.lvl}"><span class="ic">${x.icon}</span><div>${x.html}</div></div>`).join('') + '</div>'
    : '';
  summary.innerHTML = `<h2>En un coup d’œil</h2><p class="summary-main">${headline}</p>` + quick +
    (lines.length ? `<p class="summary-lines">${lines.map((line) => `<span>${line}</span>`).join('')}</p>` : '') + insHtml;
  summary.hidden = false;
}

// Courbe simple, tracee a la main : evite d'embarquer une bibliotheque de
// graphiques pour une seule serie de 24 valeurs. Les bornes et les heures
// donnent une echelle explicite : une courbe seule ne permet pas de juger une
// valeur ni l'amplitude reelle du cycle.
function sparkline(values) {
  const pts = values.map((v, i) => [i, v]).filter(([, v]) => v !== null);
  if (pts.length < 2) return '';
  const ys = pts.map(([, v]) => v);
  const lo = Math.min(...ys), hi = Math.max(...ys);
  const span = (hi - lo) || 1;
  const W = 100, H = 36, left = 16, right = 3, top = 4, bottom = 7;
  const yFor = (v) => H - bottom - ((v - lo) / span) * (H - top - bottom);
  const coords = pts.map(([i, v]) => {
    const x = left + (i / 23) * (W - left - right);
    const y = yFor(v);
    return `${x.toFixed(2)},${y.toFixed(2)}`;
  }).join(' ');
  const peak = pts.reduce((best, point) => point[1] > best[1] ? point : best);
  const low = pts.reduce((best, point) => point[1] < best[1] ? point : best);
  const point = ([i, v]) => `${(left + (i / 23) * (W - left - right)).toFixed(2)},${yFor(v).toFixed(2)}`;
  return `<svg class="spark" viewBox="0 0 ${W} ${H}" preserveAspectRatio="none"
      role="img" aria-label="Cycle journalier moyen, de ${lo.toFixed(1)} à ${hi.toFixed(1)} degrés Celsius">
    <line class="spark-grid" x1="${left}" y1="${top}" x2="${W - right}" y2="${top}"/>
    <line class="spark-grid" x1="${left}" y1="${H - bottom}" x2="${W - right}" y2="${H - bottom}"/>
    <text class="spark-label" x="0" y="${top + 2.5}">${hi.toFixed(1)} °C</text>
    <text class="spark-label" x="0" y="${H - bottom}">${lo.toFixed(1)} °C</text>
    <polyline points="${coords}" fill="none" stroke="var(--accent)"
              stroke-width="1" stroke-linejoin="round" stroke-linecap="round"/>
    <circle class="spark-point" cx="${point(peak).split(',')[0]}" cy="${point(peak).split(',')[1]}" r="1.2"/>
    <circle class="spark-point" cx="${point(low).split(',')[0]}" cy="${point(low).split(',')[1]}" r="1.2"/>
    <text class="spark-label" x="${left}" y="${H - 1}">0 h</text>
    <text class="spark-label" x="${left + (12 / 23) * (W - left - right)}" y="${H - 1}" text-anchor="middle">12 h</text>
    <text class="spark-label" x="${W - right}" y="${H - 1}" text-anchor="end">23 h</text>
  </svg>`;
}

const fmtTime = (ts) => (!ts || ts <= 0) ? ''
  : new Date(ts * 1000).toLocaleTimeString('fr-FR', { hour: '2-digit', minute: '2-digit' });
const signed = (v, unit) => (v === undefined || v === null)
  ? null : `${v > 0 ? '+' : ''}${num(v, unit)}`;

const RENDERERS = {
  current: (r) => {
    let html = `<div class="hero">${num(r.temperature)}<span class="unit"> °C</span></div>`;
    const heroSub = [];
    if (r.humidex !== undefined && r.humidex > r.temperature + 0.4)
      heroSub.push(`ressenti ${num(r.humidex, '°C')}`);
    if (r.ts) heroSub.push(`mesuré à ${fmtTime(r.ts)}`);
    if (heroSub.length)
      html += `<div class="hero-sub">${heroSub.join(' - ')}</div>`;
    const chips = [];
    if (r.humidity !== undefined) chips.push(['Humidité', num(r.humidity, '%')]);
    if (r.dew_point !== undefined) chips.push(['Point de rosée', num(r.dew_point, '°C')]);
    if (r.dew_point_spread !== undefined) chips.push(['Écart rosée', num(r.dew_point_spread, '°C')]);
    if (r.absolute_humidity !== undefined) chips.push(['Humidité absolue', num(r.absolute_humidity, 'g/m³')]);
    if (r.pressure !== undefined) chips.push(['Pression (mer)', num(r.pressure, 'hPa')]);
    html += `<div class="chips">${chips.map(([k, v]) =>
      `<span class="chip">${esc(k)} <b>${v}</b></span>`).join('')}</div>`;
    return html + notes(r);
  },

  heat_risk: (r) => `<div>${riskBadge(r.risk || '-')}</div>` + dl([
    ['Température', num(r.temperature, '°C')],
    ['Humidité', num(r.humidity, '%')],
    ['Humidex', num(r.humidex, '°C')]
  ]) + notes(r),

  dry_air: (r) => `<div>${riskBadge(r.risk || '-')}</div>` + dl([
    ['Température', num(r.temperature, '°C')],
    ['Humidité', num(r.humidity, '%')],
    ['Déficit de vapeur', num(r.vpd_kpa, 'kPa')]
  ]) + notes(r),

  zambretti: (r) => `<div class="quote">${esc(r.forecast || '-')}</div>` +
    `<div class="chips">
       <span class="chip">Pression <b>${num(r.pressure, 'hPa')}</b></span>
       <span class="chip">3 h <b>${r.delta_3h > 0 ? '+' : ''}${num(r.delta_3h, 'hPa')}</b></span>
       <span class="chip">${esc(r.tendency || '')}</span>
     </div>` + notes(r),

  pressure_trend: (r) => dl([
    ['Pression (niveau mer)', num(r.pressure, 'hPa')],
    ['Variation 1 h', signed(r.delta_1h, 'hPa')],
    ['Variation 3 h', signed(r.delta_3h, 'hPa')],
    ['Tendance', esc(r.tendency || '')],
    ['Alerte orage', r.storm_warning === undefined ? null :
      (r.storm_warning ? '<span class="badge bad">oui</span>' : '<span class="badge ok">non</span>')]
  ]) + notes(r),

  temp_trend: (r) => dl([
    ['Température', num(r.temperature, '°C')],
    ['Variation 1 h', signed(r.delta_1h, '°C')],
    ['Variation 3 h', signed(r.delta_3h, '°C')],
    ['Écart avec hier même heure', signed(r.delta_24h, '°C')],
    ['Tendance', esc(r.tendency || '')]
  ]) + notes(r),

  fog_risk: (r) => `<div>${riskBadge(r.risk || '-')}</div>` + dl([
    ['Écart au point de rosée', num(r.dew_point_spread, '°C')],
    ['Évolution sur 2 h', r.spread_trend_2h === undefined ? null :
      `${r.spread_trend_2h > 0 ? '+' : ''}${num(r.spread_trend_2h, '°C')}`]
  ]) + notes(r),

  frost_risk: (r) => `<div>${riskBadge(r.risk || '-')}</div>` + dl([
    ['Température actuelle', num(r.temperature, '°C')],
    ['Refroidissement', num(r.cooling_per_hour, '°C/h')],
    ['Minimum projeté', r.projected_min === undefined ? null : num(r.projected_min, '°C')],
    ['Heures avant l\'aube', r.hours_to_dawn === undefined || r.hours_to_dawn <= 0
      ? null : num(r.hours_to_dawn, 'h')],
    ['Point de rosée', r.dew_point === undefined ? null : num(r.dew_point, '°C')]
  ]) + notes(r),

  normals: (r) => {
    let html = '';
    if (r.anomaly !== undefined) {
      const cls = r.anomaly >= 0 ? 'warm' : 'cold';
      html += `<div class="anomaly ${cls}">${r.anomaly > 0 ? '+' : ''}${r.anomaly} °C</div>
               <div class="hero-sub">par rapport à la normale du jour</div>`;
    }
    html += dl([
      ["Normale du jour", num(r.normal_temp, '°C')],
      ["Aujourd'hui", r.today_temp === undefined ? null : num(r.today_temp, '°C')],
      ['Plage observée', `${num(r.normal_min)} - ${num(r.normal_max, '°C')}`],
      ['Journées prises en compte', r.sample_days],
      ['Années couvertes', r.years]
    ]);
    return html + notes(r);
  },

  degree_days: (r) => {
    let html = dl([
      ['Degrés-jours de chauffage', `<b>${num(r.heating_degree_days)}</b>`],
      ['Degrés-jours de climatisation', `<b>${num(r.cooling_degree_days)}</b>`],
      ['Bases', `${num(r.heating_base, '°C')} / ${num(r.cooling_base, '°C')}`],
      ['Journées comptées', r.days_counted]
    ]);
    const months = r.heating_by_month || {};
    const keys = Object.keys(months).sort();
    if (keys.length) {
      const max = Math.max(...keys.map((k) => months[k])) || 1;
      html += `<div class="bars">` + keys.map((k) => {
        const pct = Math.max(1, (months[k] / max) * 100);
        return `<div class="bar-row"><span>${esc(k)}</span>
          <span class="bar-track"><span class="bar" style="width:${pct.toFixed(1)}%"></span></span>
          <span>${months[k]}</span></div>`;
      }).join('') + `</div>`;
    }
    return html + notes(r);
  },

  diurnal_amplitude: (r) => dl([
    ['Amplitude moyenne', `<b>${num(r.mean_amplitude, '°C')}</b>`],
    ['Plus forte amplitude', `${num(r.max_amplitude, '°C')} <span class="unavailable">(${fmtDay(r.max_date)})</span>`],
    ['Plus faible amplitude', `${num(r.min_amplitude, '°C')} <span class="unavailable">(${fmtDay(r.min_date)})</span>`],
    ['Journées retenues', r.days_counted]
  ]) + notes(r),

  records: (r) => {
    const rows = [
      ['Température', r.temperature, '°C'],
      ['Humidité', r.humidity, '%'],
      ['Pression', r.pressure, 'hPa']
    ].filter(([, v]) => v);
    if (!rows.length) return '<p class="unavailable">Aucun record disponible.</p>';
    const period = (r.from_ts && r.to_ts)
      ? `<p class="note">Sur l'ensemble de l'historique : du ${fmtDate(r.from_ts)}
         au ${fmtDate(r.to_ts)}.</p>` : '';
    return `<div class="scroll"><table>
      <thead><tr><th>Grandeur</th><th>Minimum</th><th>Maximum</th></tr></thead>
      <tbody>` + rows.map(([label, v, unit]) =>
        `<tr><td>${esc(label)}</td>
         <td>${num(v.min, unit)}<br><span class="unavailable">${fmtDate(v.min_ts)}</span></td>
         <td>${num(v.max, unit)}<br><span class="unavailable">${fmtDate(v.max_ts)}</span></td></tr>`
      ).join('') + `</tbody></table></div>` + period + notes(r);
  },

  streaks: (r) => {
    const rows = [
      ['Jours de gel', r.frost_days],
      ['Journées chaudes (> 25 °C)', r.hot_days],
      ['Fortes chaleurs (> 30 °C)', r.very_hot_days],
      ['Nuits tropicales (> 20 °C)', r.tropical_nights]
    ].filter(([, v]) => v);
    return `<div class="scroll"><table>
      <thead><tr><th></th><th>Jours</th><th>Série la plus longue</th></tr></thead>
      <tbody>` + rows.map(([label, v]) =>
        `<tr><td>${esc(label)}</td><td>${v.days}</td><td>${v.longest_streak}</td></tr>`
      ).join('') + `</tbody></table></div>` +
      `<p class="note">${esc(r.thresholds || '')} Sur ${r.days_counted} journées.</p>`;
  },

  daily_cycle: (r) => {
    const h = (n) => `${String(n).padStart(2, '0')} h`;
    return sparkline(r.hourly_mean || []) + dl([
      ['Heure la plus chaude', `${h(r.warmest_hour)} - ${num(r.warmest_temp, '°C')}`],
      ['Heure la plus fraîche', `${h(r.coldest_hour)} - ${num(r.coldest_temp, '°C')}`],
      ['Amplitude moyenne', num(r.amplitude, '°C')],
      ['Fenêtre', `${r.days_counted} jours`]
    ]) + notes(r);
  },

  // Prévu vs observé : la MAE en °C est l'indicateur de référence (mise en avant),
  // l'indice sur 100 n'en est qu'une relecture (secondaire). On regroupe par
  // catégories (période, T° max, T° min, qualité) et on montre l'évolution de la
  // fiabilité par fenêtre, sans jamais afficher d'indice sur trop peu de jours.
  forecast_vs_observed: (r) => {
    const h = r.headline || {};
    const windows = r.windows || [];
    const fmtC = (v) => (v === undefined || v === null) ? '-' : `${v} °C`;
    const qualityClass = (q) => q === 'Fiabilité élevée' ? 'ok'
      : q === 'Fiabilité correcte' ? 'ok'
      : q === 'Fiabilité variable' ? 'warn'
      : q === 'Fiabilité faible' ? 'bad' : 'warn';

    // En-tête : qualité + erreur moyenne (référence) + indice (secondaire).
    let head;
    if (h.sufficient) {
      const n = h.evaluated || 0;
      head = `<div class="fc-headline">
        <span class="badge ${qualityClass(h.quality)}">${esc(h.quality)}</span>
        <p class="fc-mae">Erreur moyenne : <b>${num(h.mae, '°C')}</b></p>
        <p class="fc-index">Fiabilité historique estimée : ${h.index}/100</p>
        <p class="note">Analyse basée sur ${n} journée${n > 1 ? 's' : ''} complète${n > 1 ? 's' : ''}
          (fenêtre de ${h.window_days} jours). L'indice est calculé à partir des écarts entre les
          prévisions archivées et les observations réelles ; il ne constitue pas une garantie pour
          les prévisions futures.</p>
      </div>`;
    } else {
      const n = h.evaluated || 0;
      head = `<div class="fc-headline"><span class="badge warn">Données insuffisantes</span>
        <p class="note">Données insuffisantes pour calculer un indice de fiabilité${
          n ? ` (${n} journée${n > 1 ? 's' : ''} comparée${n > 1 ? 's' : ''}, il en faut au moins 3)` : ''}.</p></div>`;
    }

    // Détail groupé de la fenêtre de référence : T° max puis T° min.
    const ref = windows.find((w) => w.days_requested === h.window_days);
    let detail = '';
    if (ref) {
      const period = dl([
        ['Jours comparés', ref.evaluated],
        ['Période', (ref.date_from && ref.date_to)
          ? `du ${fmtDay(ref.date_from)} au ${fmtDay(ref.date_to)}` : null],
        ['Couverture', ref.coverage_pct !== undefined ? `${ref.coverage_pct} %` : null]
      ]);
      const tempTable = (t, label) => {
        if (!t || t.mae === undefined) return '';
        return `<h4>${label}</h4>` + dl([
          ['Prévision moyenne', fmtC(t.forecast_mean)],
          ['Observation moyenne', fmtC(t.observed_mean)],
          ['Biais moyen (obs − prévu)', signed(t.bias, '°C')],
          ['Erreur absolue moyenne (MAE)', fmtC(t.mae)]
        ]);
      };
      detail = `<div class="fc-detail"><h4>Période analysée</h4>${period}` +
        tempTable(ref.tmax, 'Température maximale') +
        tempTable(ref.tmin, 'Température minimale') + `</div>`;
    }

    // Évolution de la fiabilité : une ligne par fenêtre (3/7/14/30 jours).
    const evoRows = windows.map((w) => {
      const ov = w.overall || {};
      const mae = ov.mae === undefined ? '-' : num(ov.mae, '°C');
      const idx = ov.index === undefined ? '-' : `${ov.index}/100`;
      const used = w.evaluated === 0 ? 'aucune donnée'
        : `${w.evaluated} j${w.coverage_pct !== undefined ? ` (${w.coverage_pct} %)` : ''}`;
      return `<tr><td>${w.days_requested} jours</td><td>${mae}</td><td>${idx}</td>
        <td>${esc(ov.quality || '-')}</td><td>${used}</td></tr>`;
    }).join('');
    const evo = `<details class="analysis-detail" open><summary>Évolution de la fiabilité</summary>
      <div class="scroll"><table>
        <thead><tr><th>Fenêtre</th><th>Erreur (MAE)</th><th>Indice</th><th>Lecture</th><th>Jours utilisés</th></tr></thead>
        <tbody>${evoRows}</tbody></table></div>
      <p class="note">L'erreur moyenne (MAE) en °C est la référence ; l'indice sur 100 n'en est
        qu'une relecture. Une comparaison entre fenêtres reste descriptive : un faible nombre de
        jours ne permet pas de conclure à une tendance.</p></details>`;

    // Dernier jour comparé (repère concret, détail dépliable).
    let last = '';
    if (r.last_day) {
      const k = String(r.last_day);
      const iso = `${k.slice(0, 4)}-${k.slice(4, 6)}-${k.slice(6, 8)}`;
      last = `<details class="analysis-detail"><summary>Dernier jour comparé</summary>` + dl([
        ['Date', fmtDay(iso)],
        ['Prévu (min / max)', `${fmtC(r.last_forecast_min)} / ${fmtC(r.last_forecast_max)}`],
        ['Observé (min / max)', `${fmtC(r.last_observed_min)} / ${fmtC(r.last_observed_max)}`]
      ]) + (r.last_forecast_desc ? `<p class="note">Prévision annoncée : ${esc(r.last_forecast_desc)}</p>` : '') +
        `</details>`;
    }

    return head + detail + evo + last + notes(r);
  },

  data_quality: (r) => {
    let html = dl([
      ['Journées observées', r.days_seen],
      ['Journées complètes', `<span class="badge ok">${r.complete_days}</span>`],
      ['Journées partielles', r.partial_days
        ? `<span class="badge warn">${r.partial_days}</span>` : '0']
    ]);
    const gaps = r.incomplete || [];
    if (gaps.length) {
      html += `<div class="scroll"><table>
        <thead><tr><th>Date</th><th>Mesures</th><th>Complétude</th></tr></thead><tbody>` +
        gaps.map((g) => `<tr><td>${fmtDay(g.date)}</td><td>${g.measures}</td>
          <td>${g.completeness} %</td></tr>`).join('') +
        `</tbody></table></div>`;
    }
    return html + notes(r);
  },

  anomalies: (r) => {
    const channels = r.channels || {};
    const sections = Object.entries(channels).map(([key, values]) => {
      const listed = values.anomalies || [];
      const rows = listed.length ? `<details class="analysis-detail"><summary>Voir quelques relevés concernés</summary><div class="scroll"><table>
        <thead><tr><th>Jour</th><th>Valeur</th><th>Constat</th></tr></thead>
        <tbody>${listed.slice(0, 5).map((a) => `<tr><td>${fmtDay(new Date(a.ts * 1000).toISOString())}</td>
          <td>${num(a.value, key === 'temp' ? '°C' : key === 'hum' ? '%' : 'hPa')}</td>
          <td>${a.direction === 'haut' ? 'plus élevée' : 'plus basse'} que d'habitude</td></tr>`).join('')}</tbody>
        </table></div></details>` : '<p class="note">Aucune valeur inhabituellement éloignée des mesures habituelles.</p>';
      return `<h4>${esc(channelLabel(key))}</h4>` + dl([
        ['Mesures étudiées', values.count], ['Valeurs inhabituelles', values.anomalies_count]
      ]) + rows + (values.note ? `<p class="note">${esc(values.note)}</p>` : '');
    }).join('');
    return `<p class="note">Sur les ${r.window_days} derniers jours, cette analyse repère les relevés vraiment éloignés des valeurs habituelles. Les détails sont volontairement regroupés pour garder une vue utile.</p>` + sections;
  },

  correlations: (r) => {
    const rows = (r.pairs || []).map((p) => {
      const delay = p.best_lag_hours;
      const timing = delay > 0 ? `la seconde mesure suit environ ${delay} h après`
        : delay < 0 ? `la première mesure suit environ ${Math.abs(delay)} h après`
        : 'les deux mesures évoluent au même moment';
      return `<tr><td>${esc(pairLabel(p.pair))}</td><td>${p.best_r}</td><td>${timing}</td></tr>`;
    }).join('');
    return `<p class="note">Comparaison des ${r.window_days} derniers jours, avec une recherche de décalage jusqu'à ${r.max_lag_hours} h. Une corrélation décrit un lien observé, pas une cause.</p>` +
      `<div class="scroll"><table><thead><tr><th>Mesures comparées</th><th>Lien observé</th><th>Décalage le plus net</th></tr></thead><tbody>${rows}</tbody></table></div>`;
  },

  episodes: (r) => {
    const episodes = r.episodes || [];
    const rows = episodes.length ? `<div class="scroll"><table>
      <thead><tr><th>Épisode</th><th>Du</th><th>Au</th><th>Durée</th><th>Température la plus marquée</th></tr></thead>
      <tbody>${episodes.map((e) => `<tr><td>${e.type === 'canicule' ? 'Période de forte chaleur' : 'Période de froid'}</td>
        <td>${fmtDay(e.start)}</td><td>${fmtDay(e.end)}</td><td>${e.days} jours</td><td>${num(e.extreme, '°C')}</td></tr>`).join('')}</tbody>
      </table></div>` : '<p class="note">Aucun épisode répondant à ces critères sur la période analysée.</p>';
    return `<p class="note">Recherche sur les ${r.window_days} derniers jours.</p>` + rows +
      `<details class="analysis-detail"><summary>Critères d'identification</summary>` + dl([
        ['Chaleur marquée', `${num(r.heat_threshold, '°C')} au maximum de la journée`],
        ['Froid marqué', `${num(r.cold_threshold, '°C')} au minimum de la journée`],
        ['Durée retenue', `${r.min_days} jours consécutifs`]
      ]) + `<p class="note">Une période est retenue lorsque le seuil est atteint chaque jour pendant la durée indiquée.</p></details>`;
  },

  decomposition: (r) => {
    const unit = r.channel === 'temp' ? '°C' : r.channel === 'hum' ? '%' : 'hPa';
    const trend = r.trend || {}, seasonal = r.seasonal || {}, strength = r.strength || {};
    return dl([
      ['Mesure analysée', channelLabel(r.channel)], ['Période analysée', `${r.window_days} jours`],
      ['Évolution de fond', trend.change === undefined ? null : num(trend.change, unit)],
      ['Variation habituelle au cours d’une journée', num(seasonal.amplitude, unit)]
    ]) + `<p class="note">Cette lecture sépare l'évolution progressive de la mesure de son rythme habituel sur 24 h.</p>` +
      `<details class="analysis-detail"><summary>Indicateurs complémentaires</summary>` + dl([
        ['Évolution moyenne par jour', trend.slope_per_day === undefined ? null : num(trend.slope_per_day, `${unit}/jour`)],
        ['Part expliquée par la tendance', strength.trend === undefined ? null : `${Math.round(strength.trend * 100)} %`],
        ['Part expliquée par le cycle quotidien', strength.seasonal === undefined ? null : `${Math.round(strength.seasonal * 100)} %`]
      ]) + `</details>`;
  }
};

// Rendu de secours : une analyse ajoutee cote serveur s'affiche lisiblement
// meme si aucun rendu dedie n'a encore ete ecrit pour elle.
function renderGeneric(r) {
  const skip = new Set(['ok', 'id', 'title', 'group', 'ts', 'note', 'warning']);
  const rows = Object.entries(r).filter(([k, v]) =>
    !skip.has(k) && (typeof v === 'number' || typeof v === 'string' || typeof v === 'boolean'));
  return dl(rows.map(([k, v]) => [humanLabel(k), esc(v)])) + notes(r);
}

function renderCard(meta, result) {
  let body;
  if (!result || result.ok === false) {
    const reason = (result && result.reason) || 'indisponible';
    if (result && result.required_span_s) {
      const need = Math.max(1, Math.ceil(result.required_span_s / 86400));
      const have = Math.min(need, Math.max(0, Math.floor((result.span_s || 0) / 86400)));
      const remaining = Math.max(0, need - have);
      const percent = Math.round((have / need) * 100);
      body = `<div class="learning"><span class="badge warn">En apprentissage</span>` +
        `<p>${have} / ${need} jours de mesures collectés</p>` +
        `<div class="progress" aria-label="Progression : ${percent} %"><span style="width:${percent}%"></span></div>` +
        `<p>Encore ${remaining} jour${remaining > 1 ? 's' : ''} avant les premières statistiques.</p></div>`;
    } else {
      body = `<p class="unavailable">${esc(reason)}</p>`;
    }
  } else {
    const renderer = RENDERERS[meta.id] || renderGeneric;
    try { body = renderer(result); }
    catch (e) { body = renderGeneric(result); }
  }
  // Badge de contexte : provenance de l'analyse (extérieur / intérieur / les
  // deux). On prend le contexte EFFECTIF renvoyé par le serveur si présent,
  // sinon le défaut du catalogue.
  const c = (result && result.ctx) || meta.ctx;
  const ctxLabel = c === 'out' ? 'Extérieur' : c === 'in' ? 'Intérieur'
                 : c === 'both' ? 'Int + Ext' : '';
  const ctxBadge = ctxLabel ? ` <span class="badge ctx-badge">${ctxLabel}</span>` : '';
  return `<div class="card">
      <h3>${esc(meta.title)}${ctxBadge}</h3>${body}</div>`;
}

function renderRow(ids, catalogById, resultsById) {
  const cards = ids.map((id) => {
    const meta = catalogById[id];
    return meta ? renderCard(meta, resultsById[id]) : '';
  }).filter(Boolean);
  if (!cards.length) return '';
  return `<div class="grid analysis-row${cards.length === 1 ? ' solo' : ''}">${cards.join('')}</div>`;
}

function renderSection(title, rows, catalogById, resultsById) {
  const body = rows.map((ids) => renderRow(ids, catalogById, resultsById)).join('');
  return body ? `${title ? `<h2 class="section">${esc(title)}</h2>` : ''}${body}` : '';
}

// --- Diagnostic météorologique ----------------------------------------------
// Interprétation (MeteoDiagnosis) des analyses déjà calculées : situation,
// niveaux qualitatifs, convergence des signaux, et le détail chiffré replié
// sous « Pourquoi cette analyse ? ». Jamais de probabilité de pluie.
const DIAG_SITUATION = {
  stable: ['Atmosphère stable', 'Aucune évolution marquée du point de rosée, de la pression ni de la température.'],
  saturation: ['Air proche de la saturation', 'L’écart entre la température et le point de rosée est très faible.'],
  humidification: ['Humidification progressive', 'L’air devient plus humide : le point de rosée et l’humidité absolue augmentent.'],
  dessechement: ['Assèchement de l’air', 'Le point de rosée et l’humidité absolue diminuent.'],
  degradation: ['Dégradation progressive', 'La pression baisse alors que l’air se rapproche de la saturation.'],
  amelioration: ['Amélioration progressive', 'La pression monte alors que l’air s’éloigne de la saturation.'],
  refroidissement: ['Refroidissement', 'La température baisse ; une hausse d’humidité relative peut n’en être que la conséquence.'],
  inhabituelle: ['Évolution inhabituelle', 'Plusieurs grandeurs s’écartent nettement de ce qui est habituel à cette heure.'],
  rechauffement: ['Réchauffement', 'La température monte sensiblement.']
};
const DIAG_LEVEL = {
  none: ['⚪', 'Aucun signe'], low: ['🟡', 'Conditions peu favorables'],
  moderate: ['🟠', 'Conditions favorables'], high: ['🔴', 'Conditions très favorables']
};
const DIAG_AIR = { none: ['⚪', 'Pas de signe'], possible: ['🟡', 'Possible'], probable: ['🟠', 'Probable'] };

function renderDiagnosis(d, ev) {
  if (!d || !d.valid) return '';
  const sit = DIAG_SITUATION[d.primary] || [d.primary, ''];
  const lvl = (map, k, title) => {
    const m = map[k] || map.none;
    return `<div><strong>${title}</strong><br>${m[0]} ${m[1]}</div>`;
  };
  const arrows = (d.signals || []).filter((x) => x.measured).map((x) => {
    const ar = x.direction > 0 ? '↑' : x.direction < 0 ? '↓' : '→';
    return `<span class="badge">${esc(x.label)} ${ar}</span>`;
  }).join(' ');
  const others = (d.situations || []).slice(1).map((k) => (DIAG_SITUATION[k] || [k])[0]);
  // Facteurs observes (coche = critere rempli) pour chaque niveau actif : le
  // diagnostic reste falsifiable, sans score de confiance non calibre.
  const fac = (title, level, list) => (level && level !== 'none' && list && list.length)
    ? `<div class="factors"><strong>${title} : facteurs observés</strong><ul>` +
      list.map((f) => `<li class="${f.met ? 'yes' : 'no'}">${f.met ? '✓' : '✗'} ${esc(f.label)}</li>`).join('') +
      '</ul></div>' : '';
  const fx = d.factors || {};
  // Constat de mesure (pas de meteo interpretee) : variation brutale locale recente.
  const sud = ((ev && ev.sudden_changes) || []).slice(-1)[0];
  const sg = (v, dec) => (v > 0 ? '+' : '') + v.toFixed(dec).replace('.', ',');
  const hhmm = (t) => new Date(t * 1000).toLocaleTimeString('fr-FR', { hour: '2-digit', minute: '2-digit' });
  const measure = sud
    ? `<div class="measure-event"><strong>Qualité de mesure</strong> : variation brutale locale à ${hhmm(sud.ts)}, ` +
      `en ${Math.max(1, Math.round((sud.ts - sud.start_ts) / 60))} min : température ${sg(sud.d_temp, 1)} °C, ` +
      `humidité ${sg(sud.d_hum, 1)} %, pression ${sg(sud.d_pres, 1)} hPa.<br>` +
      `<span class="muted">Cause indéterminée : ${esc((sud.causes || []).join(', '))}. ` +
      `<a href="/meteohub/graphs">Voir le graphique</a>.</span></div>` : '';
  return `<h2 class="section">Diagnostic météorologique</h2>
    <div class="card" id="diag-card">
      <h3>${esc(sit[0])}</h3>
      <p>${esc(sit[1])}</p>
      ${others.length ? `<p class="muted">Aussi : ${esc(others.join(', '))}.</p>` : ''}
      <p>${arrows}</p>
      <p><strong>Convergence</strong> : ${d.signals_agree} signaux concordants sur ${d.signals_total}.</p>
      <div style="display:flex;gap:1.5rem;flex-wrap:wrap">
        ${lvl(DIAG_LEVEL, d.precipitation, 'Précipitations')}
        ${lvl(DIAG_LEVEL, d.fog, 'Brouillard')}
        ${lvl(DIAG_LEVEL, d.frost, 'Gel')}
        ${lvl(DIAG_AIR, d.air_mass_change, 'Changement des caractéristiques de l’air')}
      </div>
      ${fac('Précipitations', d.precipitation, fx.precipitation)}
      ${fac('Brouillard', d.fog, fx.fog)}
      ${fac('Gel', d.frost, fx.frost)}
      ${measure}
      <details><summary>Pourquoi cette analyse ?</summary>
        <ul>${(d.why || []).map((w) => `<li>${esc(w)}</li>`).join('')}</ul>
        <p class="muted">${d.adaptive ? 'Seuils établis sur l’historique observé ici à cette heure.' : 'Historique insuffisant : seuils fixes.'}
        Diagnostic qualitatif : ce n’est pas une prévision.</p>
      </details>
    </div>`;
}

async function loadAnalyses() {
  const container = document.getElementById('groups');
  let catalog;
  try {
    catalog = (await fetch('/analyses').then((r) => r.json())).analyses || [];
  } catch (e) {
    container.innerHTML = '<p class="unavailable">Catalogue d\'analyses injoignable.</p>';
    return;
  }
  if (!catalog.length) {
    container.innerHTML = '<p class="unavailable">Aucune analyse enregistrée.</p>';
    return;
  }

  // Surcharge de contexte (sélecteur global) : "auto" laisse chaque analyse sur
  // son défaut intrinsèque ; sinon on force ctx pour toutes les requêtes.
  const ctxSel = document.getElementById('ctx-override');
  const ctxOverride = ctxSel ? ctxSel.value : 'auto';

  // Les analyses sont demandees en parallele : chacune est independante et
  // travaille sur le meme cache en lecture seule.
  const diagPromise = fetch('/meteohub/diagnosis').then((r) => r.json()).catch(() => null);
  const eventsPromise = fetch('/meteohub/events?hours=6').then((r) => r.json()).catch(() => null);
  const results = await Promise.all(catalog.map((meta) => {
    const req = { type: meta.id };
    if (ctxOverride && ctxOverride !== 'auto') req.ctx = ctxOverride;
    return fetch('/analyze', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(req)
    }).then((r) => r.json()).catch(() => null);
  }));

  const byId = {};
  const catalogById = {};
  catalog.forEach((meta, i) => {
    byId[meta.id] = results[i];
    catalogById[meta.id] = meta;
  });

  // L'affichage suit une lecture naturelle : ce qui se passe maintenant,
  // ce qui s'est passe, puis les outils de diagnostic. Des rangees explicites
  // evitent qu'une carte haute laisse des vides au milieu de la page.
  const layout = [
    ['Situation actuelle', [
      ['current']
    ]],
    ['Conditions locales', [
      ['zambretti', 'temp_trend'], ['pressure_trend', 'heat_risk'],
      ['dry_air', 'fog_risk'], ['frost_risk']
    ]],
    ['Historique et repères', [
      ['normals', 'daily_cycle'], ['streaks', 'diurnal_amplitude'],
      ['degree_days'], ['records'], ['data_quality']
    ]]
  ];
  const displayed = new Set(layout.flatMap(([, rows]) => rows.flat()));
  const diag = await diagPromise;
  const diagHtml = renderDiagnosis(diag, await eventsPromise);
  const main = layout.map(([title, rows], i) =>
    renderSection(title, rows, catalogById, byId) + (i === 0 ? diagHtml : '')).join('');
  const advancedIds = ['episodes', 'anomalies', 'correlations', 'decomposition'];
  advancedIds.forEach((id) => displayed.add(id));
  const advanced = renderSection('', [
    ['episodes', 'anomalies'], ['correlations', 'decomposition']
  ], catalogById, byId);
  const remaining = catalog.filter((meta) => !displayed.has(meta.id));
  const extra = remaining.length ? renderSection('Autres analyses',
    remaining.map((meta) => [meta.id]), catalogById, byId) : '';
  container.innerHTML = main + (advanced
    ? `<details class="advanced-section"><summary>Analyses approfondies et diagnostic</summary>${advanced}</details>`
    : '') + extra;
  LAST = { byId, diag };
  renderSummary(byId, diag);
  requestAnimationFrame(fitDefinitionLists);
  document.getElementById('refreshed').textContent =
    new Date().toLocaleTimeString('fr-FR', { hour: '2-digit', minute: '2-digit' });
}

async function loadStatus() {
  try {
    const [status, modules] = await Promise.all([
      fetch('/status').then((r) => r.json()),
      fetch('/modules').then((r) => r.json())
    ]);
    document.getElementById('state').textContent = status.state || '?';
    document.getElementById('version').textContent = status.version || '?';
    document.getElementById('version-badge').textContent = status.version ? 'v' + status.version : '';
    document.getElementById('host').textContent = status.host || '?';
    document.getElementById('hostline').textContent = status.host || '';

    const mods = modules.modules || [];
    STATUS = mods.map((m) => m.status).find((x) => x && x.collector) || null;
    if (LAST) renderSummary(LAST.byId, LAST.diag);
    const col = mods.map((m) => m.status && m.status.collector).find((c) => c);
    const warn = document.getElementById('collecte-warn');

    // Retour vers la station, en plus du retour vers morfAnalytics (bandeau
    // commun). MeteoHub ouvre ce service dans le MEME onglet pour eviter d'en
    // accumuler : sans ce lien, seul le bouton « precedent » ramenait a la
    // station. L'adresse est celle de la source collectee.
    if (col && col.source) mfaSetAppBack(col.source, 'MeteoHub');
    if (col) {
      document.getElementById('source').textContent = col.source || '?';
      document.getElementById('points').textContent =
        (col.cached_points || 0).toLocaleString('fr-FR');
      document.getElementById('period').textContent = col.first_ts
        ? `${fmtDate(col.first_ts)} → ${fmtDate(col.last_ts)}` : 'aucune donnée';
      document.getElementById('lastsync').textContent = fmtDate(col.last_sync_ts);
      warn.innerHTML = (col.ok === false)
        ? `<p class="warning">Dernière collecte en échec : ${esc(col.error || 'raison inconnue')}</p>`
        : '';
    } else {
      document.getElementById('source').textContent = 'aucun collecteur configuré';
      ['points', 'period', 'lastsync'].forEach((id) =>
        document.getElementById(id).textContent = '-');
      warn.innerHTML = `<p class="warning">Aucune source configurée : renseigner
        <code>source_url</code> dans le module <code>analytics</code> de la
        configuration, sans quoi aucune mesure n'est collectée et les analyses
        restent vides.</p>`;
    }
  } catch (e) {
    document.getElementById('state').textContent = 'service injoignable';
  }
}

// --- Gestion du cache -------------------------------------------------------
// Ces actions ne touchent QUE la copie locale : les mesures d'origine restent
// sur l'appareil, seule source de vérité. La purge exige une double
// confirmation ; les neutralisations passent d'abord par un comptage.
async function cleanup(payload) {
  const resp = await fetch('/data/cleanup', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(payload)
  });
  return resp.json();
}

function showResult(id, r, okText) {
  const el = document.getElementById(id);
  el.className = 'cleanup-result ' + (r && r.ok ? 'ok' : 'err');
  el.textContent = (r && r.ok) ? okText : `Échec : ${(r && r.error) || 'service injoignable'}`;
}

// Points écartés : relit /meteohub/series (même qualification que les
// Graphiques et les analyses) pour chaque source et grandeur, puis fusionne en
// une seule liste chronologique. Rien n'est recalculé ici : la page ne fait que
// montrer ce que le service a déjà décidé.
// Réintégrer un point le retire de la qualification (état du service, jamais le
// cache) ; « Écarter à nouveau » annule. Une période « sonde hors conditions » se
// corrige par son annotation, pas point par point : pas de bouton pour elle.
const SUSP_CTX = { out: 'Extérieur', in: 'Intérieur' };
const SUSP_MET = { temp: ['Température', '°C'], hum: ['Humidité', '%'], pres: ['Pression', 'hPa'] };
const suspDate = (ts) => new Date(ts * 1000).toLocaleString('fr-FR');

document.getElementById('susp-result').addEventListener('click', async (e) => {
  const b = e.target.closest('button[data-act]');
  if (!b) return;
  b.disabled = true;
  const r = await cleanup({ action: b.dataset.act, ctx: b.dataset.ctx,
    channel: b.dataset.ch, ts: Number(b.dataset.ts) }).catch(() => null);
  if (!r || !r.ok) { b.disabled = false; alert(`Échec : ${(r && r.error) || 'service injoignable'}`); return; }
  listSuspects();
  loadAnalyses();
});

document.getElementById('susp-list').addEventListener('click', () => listSuspects());

async function listSuspects() {
  const el = document.getElementById('susp-result');
  const hours = document.getElementById('susp-hours').value;
  const withExcl = document.getElementById('susp-excl').checked;
  const CTX = SUSP_CTX, MET = SUSP_MET;
  const WHY = { pic: 'pic isolé', bornes: 'hors bornes', exclusion: 'sonde hors conditions',
                demarrage: 'démarrage à froid' };
  el.className = 'cleanup-result';
  el.textContent = 'Recherche…';
  const jobs = [];
  for (const c of Object.keys(CTX)) for (const m of Object.keys(MET))
    jobs.push(fetch(`/meteohub/series?ctx=${c}&metric=${m}&hours=${hours}`)
      .then(r => r.json()).then(j => ({ c, m, s: j.suspects || [] })).catch(() => null));
  const kept = await cleanup({ action: 'list_kept' }).catch(() => null);
  const res = await Promise.all(jobs);
  if (!kept || res.some(r => r === null)) { el.className = 'cleanup-result err'; el.textContent = 'Service injoignable.'; return; }
  const btn = (act, c, m, ts, label) =>
    `<button type="button" data-act="${act}" data-ctx="${c}" data-ch="${m}" data-ts="${ts}">${label}</button>`;
  const keptRows = (kept.points || []).sort((a, b) => b[2] - a[2]).map(([c, m, ts]) =>
    `<tr><td>${suspDate(ts)}</td><td>${CTX[c] || esc(c)}</td><td>${(MET[m] || [esc(m)])[0]}</td>
     <td>${btn('unkeep_point', c, m, ts, 'Écarter à nouveau')}</td></tr>`).join('');
  const keptHtml = keptRows ? `<h4>Points réintégrés (${kept.points.length})</h4>
    <div class="scroll"><table><thead><tr><th>Date</th><th>Source</th><th>Grandeur</th><th></th></tr></thead>
    <tbody>${keptRows}</tbody></table></div>` : '';
  // Une même ligne peut revenir plusieurs fois (doublons de cache) : on dédoublonne.
  const seen = new Set();
  const rows = [];
  let capped = false;
  for (const { c, m, s } of res) {
    if (s.length >= 500) capped = true; // borne côté service
    for (const [ts, v, why] of s) {
      if (why === 'exclusion' && !withExcl) continue;
      const k = `${ts}|${c}|${m}`;
      if (seen.has(k)) continue;
      seen.add(k);
      rows.push({ ts, c, m, v, why });
    }
  }
  rows.sort((a, b) => b.ts - a.ts);
  if (!rows.length) { el.innerHTML = '<p>Aucun point écarté sur la période.</p>' + keptHtml; return; }
  const body = rows.map(r => `<tr><td>${suspDate(r.ts)}</td>
    <td>${CTX[r.c]}</td><td>${MET[r.m][0]}</td><td>${r.v} ${MET[r.m][1]}</td>
    <td>${WHY[r.why] || esc(r.why)}</td>
    <td>${r.why === 'exclusion' ? '' : btn('keep_point', r.c, r.m, r.ts, 'Réintégrer')}</td></tr>`).join('');
  el.innerHTML = `<p>${rows.length} point(s) écarté(s)${capped
      ? ' - liste tronquée (500 par grandeur au plus), réduire la période' : ''}.</p>
    <div class="scroll"><table><thead><tr><th>Date</th><th>Source</th><th>Grandeur</th>
    <th>Valeur d'origine</th><th>Motif</th><th></th></tr></thead><tbody>${body}</tbody></table></div>`
    + keptHtml;
}

function invalidatePayload(dryRun) {
  const from = document.getElementById('inv-from').value;
  const to   = document.getElementById('inv-to').value;
  if (!from || !to) return null;
  const payload = {
    action: 'invalidate_range',
    from_ts: Math.floor(new Date(from).getTime() / 1000),
    to_ts:   Math.floor(new Date(to).getTime() / 1000),
    dry_run: dryRun
  };
  const channel = document.getElementById('inv-channel').value;
  if (channel) payload.channels = [channel];
  return payload;
}

document.getElementById('inv-preview').addEventListener('click', async () => {
  const payload = invalidatePayload(true);
  const el = document.getElementById('inv-result');
  if (!payload) {
    el.className = 'cleanup-result err';
    el.textContent = 'Renseigner les deux dates.';
    return;
  }
  const r = await cleanup(payload).catch(() => null);
  if (!r || !r.ok) { showResult('inv-result', r, ''); return; }
  el.className = 'cleanup-result';
  el.textContent = `${r.affected.toLocaleString('fr-FR')} mesure(s) concernée(s).`;
  document.getElementById('inv-apply').hidden = (r.affected === 0);
});

document.getElementById('inv-apply').addEventListener('click', async () => {
  const payload = invalidatePayload(false);
  if (!payload) return;
  if (!confirm('Neutraliser ces mesures dans le cache ? Les valeurs resteront '
    + 'intactes sur l\'appareil.')) return;
  const r = await cleanup(payload).catch(() => null);
  showResult('inv-result', r,
    r && r.ok ? `${r.affected.toLocaleString('fr-FR')} mesure(s) neutralisée(s).` : '');
  if (r && r.ok) {
    document.getElementById('inv-apply').hidden = true;
    loadAnalyses();
  }
});

document.getElementById('purge-all').addEventListener('click', async () => {
  if (!confirm('Vider entièrement le cache local ? Il sera reconstruit UNIQUEMENT '
    + 'avec ce que l\'appareil contient encore : les mesures absentes de MeteoHub '
    + '(historique vidé, carte changée) seront perdues définitivement.')) return;
  if (!confirm('Confirmer la purge totale du cache (irréversible) ?')) return;
  const r = await cleanup({ action: 'purge_all' }).catch(() => null);
  showResult('purge-result', r,
    r && r.ok ? 'Cache vidé. Reconstruction au prochain cycle de collecte, depuis ce '
      + 'que contient l\'appareil.' : '');
  if (r && r.ok) { loadStatus(); loadAnalyses(); }
});

// « Collecter et actualiser » : déclenche une VRAIE collecte depuis l'appareil
// (pull), puis recalcule les analyses. La collecte est asynchrone : on recharge
// une première fois tout de suite, puis une seconde fois après un court délai
// pour afficher les mesures qui viennent d'arriver.
document.getElementById('refresh-btn').addEventListener('click', async () => {
  const btn = document.getElementById('refresh-btn');
  const status = document.getElementById('collect-status');
  btn.disabled = true;
  if (status) { status.className = 'collect-status'; status.textContent = 'Collecte en cours…'; }
  const r = await cleanup({ action: 'collect_now' }).catch(() => null);
  loadStatus();
  loadAnalyses();
  if (status) {
    status.className = 'collect-status ' + (r && r.ok ? 'ok' : 'err');
    status.textContent = (r && r.ok) ? 'Collecte lancée.' : 'Collecte indisponible.';
  }
  // Deuxième rafraîchissement après l'arrivée des mesures (collecte asynchrone).
  setTimeout(() => { loadStatus(); loadAnalyses(); btn.disabled = false; }, 2500);
});

// « Rafraîchir l'affichage » : recalcule seulement, sans collecte (ancien
// comportement du bouton Actualiser, désormais explicite).
document.getElementById('redraw-btn').addEventListener('click', () => {
  loadStatus();
  loadAnalyses();
});

// Changer le contexte global relance les analyses avec la surcharge choisie.
const ctxOverrideEl = document.getElementById('ctx-override');
if (ctxOverrideEl) ctxOverrideEl.addEventListener('change', () => loadAnalyses());

// --- Observations météo (annotations humaines) ------------------------------
// Données ORIGINALES de l'utilisateur, distinctes des mesures. La station relève
// temp/hum/pres ; le vent, la grêle, les éclairs, l'accalmie sont observés, pas
// mesurés. On les saisit ici et le service les conserve à part du cache.
const TYPE_LABELS = {
  orage: 'Orage', pluie: 'Pluie', vent_fort: 'Vent fort', grele: 'Grêle',
  neige: 'Neige', brouillard: 'Brouillard', gel: 'Gel',
  sonde_hors_conditions: 'Sonde hors conditions (mesures écartées)', autre: 'Autre'
};
const typeLabel = (t) => TYPE_LABELS[t] || t.replace(/_/g, ' ')
  .replace(/\b\w/g, (c) => c.toUpperCase());

let obsById = {};          // id -> annotation, pour repeupler le formulaire à l'édition
let obsTypesReady = false; // les cases à cocher ne se rendent qu'une fois

// datetime-local (heure LOCALE saisie) -> secondes Unix, et l'inverse. Les bornes
// sont stockées en secondes Unix, comme l'axe de temps des mesures : le
// rapprochement futur mesures/observation se fera sans conversion.
const inputToEpoch = (v) => {
  const ms = new Date(v).getTime();
  return isNaN(ms) ? null : Math.floor(ms / 1000);
};
const epochToInput = (ts) => {
  const d = new Date(ts * 1000);
  const p = (n) => String(n).padStart(2, '0');
  return `${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())}`
       + `T${p(d.getHours())}:${p(d.getMinutes())}`;
};

function renderTypeChoices(known) {
  const box = document.getElementById('obs-types');
  box.innerHTML = known.map((t) =>
    `<label><input type="checkbox" value="${esc(t)}"> ${esc(typeLabel(t))}</label>`).join('');
  obsTypesReady = true;
}

function selectedTypes() {
  return [...document.querySelectorAll('#obs-types input:checked')].map((c) => c.value);
}

function resetObsForm() {
  document.getElementById('obs-id').value = '';
  document.getElementById('obs-start').value = '';
  document.getElementById('obs-end').value = '';
  document.getElementById('obs-desc').value = '';
  document.querySelectorAll('#obs-types input:checked').forEach((c) => (c.checked = false));
  document.getElementById('obs-cancel').hidden = true;
  document.getElementById('obs-save').textContent = "Enregistrer l'observation";
  document.getElementById('obs-msg').textContent = '';
}

function renderObsList(items) {
  const list = document.getElementById('obs-list');
  if (!items.length) {
    list.innerHTML = '<p class="unavailable">Aucune observation enregistrée pour le moment.</p>';
    return;
  }
  list.innerHTML = items.map((a) => {
    const chips = (a.types || []).map((t) =>
      `<span class="chip">${esc(typeLabel(t))}</span>`).join(' ');
    const desc = a.description
      ? `<div class="obs-text">${esc(a.description)}</div>` : '';
    return `<div class="obs-item">
      <div class="obs-when">${esc(fmtDate(a.start))} &rarr; ${esc(fmtDate(a.end))}</div>
      <div class="chips">${chips}</div>
      ${desc}
      <div class="actions">
        <button type="button" data-edit="${esc(a.id)}">Modifier</button>
        <button type="button" class="danger" data-del="${esc(a.id)}">Supprimer</button>
      </div>
    </div>`;
  }).join('');
}

async function loadObservations() {
  try {
    const data = await fetch('/meteohub/annotations').then((r) => r.json());
    if (!obsTypesReady) renderTypeChoices(data.known_types || []);
    const items = data.annotations || [];
    obsById = {};
    items.forEach((a) => (obsById[a.id] = a));
    renderObsList(items);
  } catch (e) {
    document.getElementById('obs-list').innerHTML =
      '<p class="unavailable">Observations momentanément indisponibles.</p>';
  }
}

function editObservation(id) {
  const a = obsById[id];
  if (!a) return;
  document.getElementById('obs-id').value = a.id;
  document.getElementById('obs-start').value = epochToInput(a.start);
  document.getElementById('obs-end').value = epochToInput(a.end);
  document.getElementById('obs-desc').value = a.description || '';
  const wanted = new Set(a.types || []);
  document.querySelectorAll('#obs-types input').forEach((c) => (c.checked = wanted.has(c.value)));
  document.getElementById('obs-cancel').hidden = false;
  document.getElementById('obs-save').textContent = 'Enregistrer les modifications';
  document.getElementById('obs-msg').textContent = '';
  document.getElementById('observations').scrollIntoView({ behavior: 'smooth', block: 'start' });
}

async function deleteObservation(id) {
  if (!confirm('Supprimer cette observation ?')) return;
  const msg = document.getElementById('obs-msg');
  try {
    const r = await fetch('/meteohub/annotations/delete', {
      method: 'POST', headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ id })
    }).then((res) => res.json());
    if (r && r.ok) { resetObsForm(); loadObservations(); }
    else { msg.className = 'cleanup-result err'; msg.textContent = `Échec : ${(r && r.error) || 'inconnu'}`; }
  } catch (e) {
    msg.className = 'cleanup-result err'; msg.textContent = 'Service injoignable.';
  }
}

document.getElementById('obs-form').addEventListener('submit', async (ev) => {
  ev.preventDefault();
  const msg = document.getElementById('obs-msg');
  const start = inputToEpoch(document.getElementById('obs-start').value);
  const end = inputToEpoch(document.getElementById('obs-end').value);
  const types = selectedTypes();
  // Validation côté client (miroir de celle du service) : un message immédiat vaut
  // mieux qu'un aller-retour réseau pour une erreur de saisie évidente.
  if (start === null || end === null) {
    msg.className = 'cleanup-result err'; msg.textContent = 'Renseigner un début et une fin.'; return;
  }
  if (end < start) {
    msg.className = 'cleanup-result err'; msg.textContent = 'La fin précède le début.'; return;
  }
  if (!types.length) {
    msg.className = 'cleanup-result err'; msg.textContent = 'Cocher au moins un type.'; return;
  }
  const payload = {
    start, end, types,
    description: document.getElementById('obs-desc').value
  };
  const id = document.getElementById('obs-id').value;
  if (id) payload.id = id;
  try {
    const r = await fetch('/meteohub/annotations', {
      method: 'POST', headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(payload)
    }).then((res) => res.json());
    if (r && r.id) {
      resetObsForm();
      msg.className = 'cleanup-result ok';
      msg.textContent = id ? 'Observation mise à jour.' : 'Observation enregistrée.';
      loadObservations();
    } else {
      msg.className = 'cleanup-result err';
      msg.textContent = `Échec : ${(r && r.error) || 'inconnu'}`;
    }
  } catch (e) {
    msg.className = 'cleanup-result err'; msg.textContent = 'Service injoignable.';
  }
});

document.getElementById('obs-cancel').addEventListener('click', resetObsForm);
document.getElementById('obs-list').addEventListener('click', (ev) => {
  const edit = ev.target.closest('[data-edit]');
  const del = ev.target.closest('[data-del]');
  if (edit) editObservation(edit.getAttribute('data-edit'));
  else if (del) deleteObservation(del.getAttribute('data-del'));
});

let fitTimer;
window.addEventListener('resize', () => {
  clearTimeout(fitTimer);
  fitTimer = setTimeout(fitDefinitionLists, 100);
});

loadStatus();
loadAnalyses();
loadObservations();
setInterval(loadStatus, 15000);
setInterval(loadAnalyses, 120000);
</script>
</body>
</html>)HTML";
}

QByteArray HttpServer::buildStatusJson() const {
    QJsonObject o;
    o["app"]      = m_config.appName;
    o["host"]     = QHostInfo::localHostName();
    o["version"]  = morfanalytics::version();
    o["proto"]    = QString::fromLatin1(morfanalytics::kProtocol);
    o["state"]    = m_registry ? m_registry->state() : QStringLiteral("ok");
    o["uptime_s"] = static_cast<double>(m_uptime.isValid() ? m_uptime.elapsed() / 1000 : 0);
    o["ts"]       = static_cast<double>(QDateTime::currentSecsSinceEpoch());
    QJsonObject metrics = m_registry ? m_registry->metrics() : QJsonObject{};
    // SiteWatch : de quoi voir depuis morfMonitor qu'il est muet ou que des alertes n'arrivent pas.
    if (m_alerts) {
        qint64 maxLag = 0;
        for (const QJsonObject& r : m_siteWatchReports) {
            const QDate up = QDate::fromString(r.value(QStringLiteral("source_up_to")).toString(), Qt::ISODate);
            if (up.isValid()) maxLag = std::max<qint64>(maxLag, up.daysTo(QDate::currentDate()));
        }
        metrics["sitewatch_sites"] = m_siteWatchReports.size();
        metrics["sitewatch_max_lag_days"] = static_cast<double>(maxLag);
        metrics["sitewatch_alerts_24h"] = m_alerts->createdSince(QDateTime::currentSecsSinceEpoch() - 86400);
        metrics["sitewatch_alert_delivery_backlog"] = m_alerts->failedCount();
    }
    o["metrics"]  = metrics;

    // Activite EN COURS (contrat generique `activity/1`) : optionnelle, absente
    // quand rien ne tourne. Lue en temps reel par morfMonitor.
    if (m_registry) {
        const QJsonObject activity = m_registry->activity();
        if (!activity.isEmpty())
            o["activity"] = activity;
    }

    // Detail annonce (interface web + API). morfAnalytics sert son PROPRE
    // /status plutot que le StatusServer de morfBeacon ; il appelle donc le
    // MEME point unique (fillAnnouncedDetail + describeService) pour que son
    // /status et son heartbeat ne puissent pas diverger.
    morfbeacon::PresenceConfig self;
    fillAnnouncedDetail(self);
    const QJsonObject detail = morfbeacon::describeService(self, port());
    for (auto it = detail.constBegin(); it != detail.constEnd(); ++it)
        o[it.key()] = it.value();

    return toJson(o);
}

void HttpServer::reply(QTcpSocket* sock, int code, const QByteArray& reason, const QByteArray& body,
                       const QByteArray& contentType) {
    QByteArray resp;
    resp += "HTTP/1.1 " + QByteArray::number(code) + " " + reason + "\r\n";
    resp += "Content-Type: " + contentType + "\r\n";
    resp += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    // Pas d'Access-Control-Allow-Origin : aucun client navigateur cross-origin dans le
    // parc (les pages sont servies par ce service lui-meme), et `*` ouvrait les ecritures.
    resp += "Connection: close\r\n\r\n";
    resp += body;
    sock->write(resp);
    sock->flush();
    // Fermeture ASYNCHRONE, jamais bloquante : Qt draine le tampon restant en
    // arriere-plan (ClosingState) puis ferme (disconnected -> deleteLater). L'ancienne
    // boucle waitForBytesWritten(2000) bloquait le thread principal le temps qu'un
    // client lent absorbe une grosse reponse (la page Photo, /monitor/data...) ; sur un
    // lien reseau degrade ce blocage affamait le QTimer du heartbeat morfBeacon (meme
    // event-loop), faisant « disparaitre » le service du parc alors qu'il tournait.
    sock->disconnectFromHost();
    // Garde-fou anti-accumulation : un client mort laisserait la socket en ClosingState.
    // On la coupe apres 10 s (large pour un client vivant). `sock` en objet-contexte :
    // socket deja detruite => timer annule, pas de pointeur pendouillant.
    QTimer::singleShot(10000, sock, [sock]() {
        if (sock->state() != QAbstractSocket::UnconnectedState)
            sock->abort();
    });
}

} // namespace morfanalytics

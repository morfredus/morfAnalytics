/*
 * morfAnalytics
 * Copyright (C) 2026 morfredus
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Tirage de repli GitHub ASYNCHRONE : (1) un faux collecteur local fournit un objet,
 * il est importe ; (2) pendant qu'un collecteur lent ne repond pas, la boucle
 * d'evenements continue de tourner (avant : boucle imbriquee, service fige).
 */

#include <cstdio>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>

#include "morfanalytics/GitHubAnalyticsModule.h"

using namespace morfanalytics;

static int failures = 0;
static void check(bool cond, const char* msg) {
    std::printf(cond ? "ok  : %s\n" : "FAIL: %s\n", msg);
    if (!cond) ++failures;
}

static QByteArray snapshot() {
    const QJsonObject o{
        {"contract", "github-traffic/1"}, {"collected_at", "2026-12-08T10:00:00Z"},
        {"owner", "morfredus"}, {"repository", "demo"}, {"full_name", "morfredus/demo"},
        {"partial", false},
        {"period", QJsonObject{{"kind", "github_rolling_14d"}, {"days", 14},
                               {"from", "2026-11-25"}, {"to", "2026-12-08"}}},
        {"diagnostics", QJsonArray{}},
        {"data", QJsonObject{
            {"repository", QJsonObject{{"stargazers_count", 3}, {"forks_count", 0}, {"watchers_count", 3}}},
            {"views", QJsonObject{{"count", 5}, {"uniques", 2}, {"views", QJsonArray{QJsonObject{
                {"timestamp", "2026-12-07T00:00:00Z"}, {"count", 5}, {"uniques", 2}}}}}},
            {"clones", QJsonObject{{"count", 0}, {"uniques", 0}, {"clones", QJsonArray{}}}},
            {"popular_paths", QJsonArray{}}, {"referrers", QJsonArray{}}, {"releases", QJsonArray{}}}}};
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

// Faux collecteur : repond aux 3 routes ; `silent` = accepte la connexion mais ne repond jamais.
struct FakeCollector {
    QTcpServer server;
    bool silent = false;
    QList<QTcpSocket*> held;
    explicit FakeCollector(bool s) : silent(s) {
        server.listen(QHostAddress::LocalHost, 0);
        QObject::connect(&server, &QTcpServer::newConnection, [this] {
            while (QTcpSocket* c = server.nextPendingConnection()) {
                if (silent) { held << c; continue; }
                QObject::connect(c, &QTcpSocket::readyRead, c, [c] {
                    const QByteArray req = c->readAll();
                    QByteArray body;
                    if (req.startsWith("GET /sources/")) body = R"({"objects":[{"object_id":"o1","consumed":false}]})";
                    else if (req.startsWith("GET /sources")) body = R"({"sources":[{"source_id":"s1","connector":"github-traffic"}]})";
                    else if (req.startsWith("GET /objects/")) body = snapshot();
                    c->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                             + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                    c->disconnectFromHost();
                });
            }
        });
    }
    QString url() const { return QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()); }
};

static void runFor(int ms) {
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    {
        QTemporaryDir dir;
        FakeCollector fake(false);
        GitHubAnalyticsModule m("gh", {fake.url()}, dir.filePath("gh.sqlite"), 100, 45454, false);
        check(m.start(), "demarrage");
        runFor(1500);
        check(m.repositoryNames().contains("morfredus/demo"), "objet importe depuis le faux collecteur");
        m.stop();
    }
    {
        QTemporaryDir dir;
        FakeCollector fake(true);   // injoignable : ne repond jamais (timeout 8 s)
        GitHubAnalyticsModule m("gh", {fake.url()}, dir.filePath("gh.sqlite"), 100, 45454, false);
        m.start();
        int ticks = 0;
        QTimer heartbeat;
        QObject::connect(&heartbeat, &QTimer::timeout, [&] { ++ticks; });
        heartbeat.start(50);
        QElapsedTimer t; t.start();
        runFor(1500);   // le tirage attend la reponse pendant tout ce temps
        check(ticks >= 20, "la boucle d'evenements reste reactive pendant un collecteur muet");
        m.stop();   // doit couper la requete en vol sans planter
        runFor(100);
        check(t.elapsed() < 4000, "arret propre sans attendre le timeout");
    }
    std::printf(failures ? "%d echec(s)\n" : "tout est ok\n", failures);
    return failures ? 1 : 0;
}

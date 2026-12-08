/*
 * morfAnalytics
 * Copyright (C) 2026 morfredus
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Test des agregats horaires de MonitorStore : les resultats lus via les agregats
 * doivent etre IDENTIQUES a ceux calcules sur le brut (moyennes, maximums, nombre de
 * releves, trous), et la purge ne doit jamais retirer une heure non agregee.
 */

#include <cmath>
#include <cstdio>

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>

#include "morfanalytics/data/MonitorStore.h"

using namespace morfanalytics;

static int failures = 0;
static void check(bool cond, const char* msg) {
    std::printf(cond ? "ok  : %s\n" : "FAIL: %s\n", msg);
    if (!cond) ++failures;
}
static bool same(const QJsonValue& a, const QJsonValue& b) {
    if (a.isNull() || b.isNull()) return a.isNull() && b.isNull();
    return std::fabs(a.toDouble() - b.toDouble()) < 1e-9;
}
static bool sameArrays(const QJsonArray& a, const QJsonArray& b) {
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); ++i) {
        const QJsonObject x = a[i].toObject(), y = b[i].toObject();
        if (x.keys() != y.keys()) return false;
        for (const QString& k : x.keys())
            if (!same(x[k], y[k])) return false;
    }
    return true;
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    MonitorStore st(dir.filePath("monitor.sqlite"));
    check(st.open(), "ouverture");

    const qint64 t0 = 1700000000 / 3600 * 3600;   // debut d'heure
    const int hours = 72;
    const int mid = st.upsertMachine("m1", "m1", "Pi", t0);
    for (qint64 ts = t0; ts < t0 + hours * 3600; ts += 60) {
        MachineSample m;
        m.cpuPercent = double((ts / 60) % 97);
        m.memPercent = 40 + double((ts / 60) % 7);
        if ((ts / 60) % 5 != 0) m.tempCpu = 50 + double((ts / 60) % 13);   // trous temp
        st.insertMachineSample(mid, ts, m);
        QVector<ServiceSample> svc;
        svc.append({"a", double((ts / 60) % 31), double(1000 + ts % 500), qQNaN()});
        if ((ts / 3600) % 2 == 0) svc.append({"b", qQNaN(), 2000.0, qQNaN()});   // CPU jamais mesure
        st.insertServiceSamples(mid, ts, svc);
    }

    const qint64 from = t0 + 1800, to = t0 + hours * 3600 - 1800;   // bords en milieu d'heure
    const QJsonArray rawSvc = st.serviceStats(mid, from, to);
    const QJsonObject rawSer = st.machineSeries(mid, t0, t0 + hours * 3600, 20);   // bucket >= 3600
    check(rawSvc.size() == 2, "deux services en brut");
    check(st.rolledTo() == 0, "rien agrege au depart");

    // Purge interdite tant que rien n'est agrege.
    check(st.purgeSamplesBefore(t0 + 24 * 3600) == 0, "purge refusee sans agregat");

    const qint64 now = t0 + hours * 3600 + 600;
    while (st.rollupStep(now, 10)) {}
    check(st.rolledTo() == t0 + hours * 3600, "agregation jusqu'a l'heure revolue");
    check(!st.rollupStep(now, 10), "rien a refaire ensuite");

    const QJsonArray aggSvc = st.serviceStats(mid, from, to);
    check(sameArrays(rawSvc, aggSvc), "serviceStats agrege == brut");
    const QJsonObject aggSer = st.machineSeries(mid, t0, t0 + hours * 3600, 20);
    check(sameArrays(QJsonArray{rawSer}, QJsonArray{aggSer}), "machineSeries agregee == brute");

    // Apres purge du brut ancien, la fenetre longue reste lisible via les agregats.
    check(st.purgeSamplesBefore(t0 + 48 * 3600) > 0, "purge du brut agrege");
    const QJsonObject afterSer = st.machineSeries(mid, t0, t0 + hours * 3600, 20);
    check(sameArrays(QJsonArray{rawSer}, QJsonArray{afterSer}), "serie intacte apres purge");

    std::printf(failures ? "%d echec(s)\n" : "tout est ok\n", failures);
    return failures ? 1 : 0;
}

/*
 * morfAnalytics
 * Copyright (C) 2026 morfredus
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "morfanalytics/data/MonitorStore.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QFileInfo>
#include <QDir>
#include <QMap>
#include <QUuid>
#include <QVector>
#include <QDateTime>
#include <QJsonDocument>

#include <algorithm>
#include <cmath>
#include <utility>

namespace morfanalytics {

namespace {
// NaN => NULL en base : l'invariant « absence != zéro » passe par le type NULL
// de SQLite, jamais par une valeur sentinelle.
QVariant orNull(double v) {
    return std::isnan(v) ? QVariant() : QVariant(v);
}
// Lecture inverse : une colonne NULL redevient un JSON null (jamais 0).
QJsonValue numOrNull(const QVariant& v) {
    return v.isNull() ? QJsonValue(QJsonValue::Null) : QJsonValue(v.toDouble());
}
} // namespace

MonitorStore::MonitorStore(QString dbPath) : m_dbPath(std::move(dbPath)) {
    m_connectionName = QStringLiteral("morfanalytics-monitor-%1")
                           .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
}

MonitorStore::~MonitorStore() { close(); }

bool MonitorStore::isOpen() const { return m_db.isValid() && m_db.isOpen(); }

bool MonitorStore::open() {
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        m_lastError = QStringLiteral("pilote QSQLITE indisponible");
        return false;
    }
    QDir().mkpath(QFileInfo(m_dbPath).absolutePath());

    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_db.setDatabaseName(m_dbPath);
    if (!m_db.open()) {
        m_lastError = m_db.lastError().text();
        return false;
    }

    QSqlQuery q(m_db);
    q.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    q.exec(QStringLiteral("PRAGMA synchronous=NORMAL"));

    // Registre des machines : la clé est un identifiant stable (hostname pour
    // l'instant, idéalement l'instance morfBeacon plus tard) pour que l'historique
    // reste associé à la bonne machine même après un redémarrage ou un changement d'IP.
    const bool okMachine = q.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS machine ("
        " id INTEGER PRIMARY KEY,"
        " key TEXT UNIQUE NOT NULL,"
        " hostname TEXT,"
        " model TEXT,"
        " first_seen INTEGER,"
        " last_seen INTEGER)"));

    // Table LARGE machine : une ligne par (machine, ts). Colonnes NULL-ables.
    const bool okSM = q.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS sample_machine ("
        " machine_id INTEGER NOT NULL,"
        " ts INTEGER NOT NULL,"
        " cpu_percent REAL, load1 REAL, mem_percent REAL, mem_used REAL,"
        " mem_total REAL, swap_percent REAL, temp_cpu REAL, disk_percent REAL,"
        " uptime_s REAL, services_active REAL,"
        " PRIMARY KEY (machine_id, ts))"));

    // Table par service : une ligne par (machine, ts, service).
    const bool okSS = q.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS sample_service ("
        " machine_id INTEGER NOT NULL,"
        " ts INTEGER NOT NULL,"
        " service TEXT NOT NULL,"
        " cpu_percent REAL, mem_bytes REAL, tasks REAL,"
        " PRIMARY KEY (machine_id, ts, service))"));

    // Ancien index (machine, service, ts) : aucune requete ne l'utilise (serviceStats
    // parcourt la cle primaire par plage de temps) et il alourdissait chaque insertion
    // (~9 lignes toutes les 15 s par machine) et la base. Supprime.
    q.exec(QStringLiteral("DROP INDEX IF EXISTS idx_ss_svc"));

    // Agregats horaires (voir rollupStep). Une ligne par heure revolue.
    const bool okRoll =
        q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS sample_machine_hour ("
            " machine_id INTEGER NOT NULL, hour_ts INTEGER NOT NULL, n INTEGER NOT NULL,"
            " cpu_sum REAL, cpu_n INTEGER, cpu_max REAL,"
            " mem_sum REAL, mem_n INTEGER,"
            " temp_sum REAL, temp_n INTEGER, temp_max REAL,"
            " load_sum REAL, load_n INTEGER,"
            " PRIMARY KEY (machine_id, hour_ts)) WITHOUT ROWID"))
        && q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS sample_service_hour ("
            " machine_id INTEGER NOT NULL, hour_ts INTEGER NOT NULL, service TEXT NOT NULL,"
            " n INTEGER NOT NULL,"
            " cpu_sum REAL, cpu_n INTEGER, cpu_max REAL,"
            " mem_sum REAL, mem_n INTEGER, mem_max REAL,"
            " PRIMARY KEY (machine_id, hour_ts, service)) WITHOUT ROWID"))
        && q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS rollup_meta ("
            " key TEXT PRIMARY KEY, value INTEGER NOT NULL)"));

    // Table des activités (compilations, indexations…), INDÉPENDANTE des samples :
    // la mémoire remarquable survit à la purge du brut. Signalées par le composant
    // qui les connaît (jamais devinées).
    const bool okAct = q.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS activity ("
        " id INTEGER PRIMARY KEY,"
        " type TEXT NOT NULL,"
        " project TEXT,"
        " machine TEXT,"
        " start_ts INTEGER,"
        " end_ts INTEGER,"
        " duration_s INTEGER,"
        " status TEXT,"
        " metadata TEXT)"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_activity_time "
                          "ON activity (machine, start_ts)"));

    if (!okMachine || !okSM || !okSS || !okAct || !okRoll) {
        m_lastError = q.lastError().text();
        return false;
    }
    return true;
}

void MonitorStore::close() {
    if (m_db.isOpen())
        m_db.close();
    m_db = QSqlDatabase();
    if (!m_connectionName.isEmpty() && QSqlDatabase::contains(m_connectionName))
        QSqlDatabase::removeDatabase(m_connectionName);
}

int MonitorStore::machineIdForKey(const QString& key) const {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT id FROM machine WHERE key = ?"));
    q.addBindValue(key);
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return -1;
}

qint64 MonitorStore::forgetMachine(const QString& key) {
    const int mid = machineIdForKey(key);
    if (mid < 0)
        return -1;   // machine inconnue : rien à oublier

    // Le hostname sert de clé aux activités (elles sont signalées par nom d'hôte,
    // pas par id interne). Ici key == hostname (voir upsertMachine côté collecte).
    // UNE transaction : un oubli à moitié fait (relevés effacés mais machine encore
    // au registre, ou l'inverse) laisserait une base incohérente. Au premier échec,
    // rollback complet et code -2 (distinct de -1, machine inconnue).
    if (!m_db.transaction()) {
        m_lastError = m_db.lastError().text();
        return -2;
    }
    qint64 removed = 0;
    auto del = [&](const QString& sql, const QVariant& bind) {
        QSqlQuery q(m_db);
        q.prepare(sql);
        q.addBindValue(bind);
        if (!q.exec()) {
            m_lastError = q.lastError().text();
            return false;
        }
        const int n = q.numRowsAffected();
        if (n > 0) removed += n;
        return true;
    };
    const bool ok =
        del(QStringLiteral("DELETE FROM sample_machine WHERE machine_id = ?"), mid)
        && del(QStringLiteral("DELETE FROM sample_service WHERE machine_id = ?"), mid)
        && del(QStringLiteral("DELETE FROM sample_machine_hour WHERE machine_id = ?"), mid)
        && del(QStringLiteral("DELETE FROM sample_service_hour WHERE machine_id = ?"), mid)
        && del(QStringLiteral("DELETE FROM activity WHERE machine = ?"), key)
        && del(QStringLiteral("DELETE FROM machine WHERE id = ?"), mid);
    if (!ok || !m_db.commit()) {
        if (ok) m_lastError = m_db.lastError().text();
        m_db.rollback();
        return -2;
    }
    return removed;
}

int MonitorStore::upsertMachine(const QString& key, const QString& hostname,
                                const QString& model, qint64 ts) {
    QSqlQuery q(m_db);
    // INSERT OR IGNORE puis UPDATE : idempotent, et rafraîchit hostname/model/last_seen.
    q.prepare(QStringLiteral(
        "INSERT INTO machine (key, hostname, model, first_seen, last_seen) "
        "VALUES (?, ?, ?, ?, ?) "
        "ON CONFLICT(key) DO UPDATE SET hostname=excluded.hostname, "
        "model=excluded.model, last_seen=excluded.last_seen"));
    q.addBindValue(key);
    q.addBindValue(hostname);
    q.addBindValue(model);
    q.addBindValue(static_cast<qlonglong>(ts));
    q.addBindValue(static_cast<qlonglong>(ts));
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return -1;
    }
    return machineIdForKey(key);
}

bool MonitorStore::insertMachineSample(int machineId, qint64 ts, const MachineSample& s) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO sample_machine "
        "(machine_id, ts, cpu_percent, load1, mem_percent, mem_used, mem_total, "
        " swap_percent, temp_cpu, disk_percent, uptime_s, services_active) "
        "VALUES (?,?,?,?,?,?,?,?,?,?,?,?)"));
    q.addBindValue(machineId);
    q.addBindValue(static_cast<qlonglong>(ts));
    q.addBindValue(orNull(s.cpuPercent));
    q.addBindValue(orNull(s.load1));
    q.addBindValue(orNull(s.memPercent));
    q.addBindValue(orNull(s.memUsed));
    q.addBindValue(orNull(s.memTotal));
    q.addBindValue(orNull(s.swapPercent));
    q.addBindValue(orNull(s.tempCpu));
    q.addBindValue(orNull(s.diskPercent));
    q.addBindValue(orNull(s.uptimeS));
    q.addBindValue(orNull(s.servicesActive));
    if (!q.exec()) { m_lastError = q.lastError().text(); return false; }
    return true;
}

bool MonitorStore::insertServiceSamples(int machineId, qint64 ts,
                                        const QVector<ServiceSample>& list) {
    if (list.isEmpty())
        return true;
    // Un lot dans UNE transaction : bien plus rapide que N commits séparés.
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO sample_service "
        "(machine_id, ts, service, cpu_percent, mem_bytes, tasks) VALUES (?,?,?,?,?,?)"));
    for (const ServiceSample& s : list) {
        q.addBindValue(machineId);
        q.addBindValue(static_cast<qlonglong>(ts));
        q.addBindValue(s.service);
        q.addBindValue(orNull(s.cpuPercent));
        q.addBindValue(orNull(s.memBytes));
        q.addBindValue(orNull(s.tasks));
        if (!q.exec()) {
            m_lastError = q.lastError().text();
            m_db.rollback();
            return false;
        }
    }
    m_db.commit();
    return true;
}

QJsonArray MonitorStore::machines() const {
    QJsonArray arr;
    QSqlQuery q(m_db);
    if (!q.exec(QStringLiteral(
            "SELECT key, hostname, model, first_seen, last_seen FROM machine "
            "ORDER BY hostname, key")))
        return arr;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    while (q.next()) {
        const qint64 lastSeen = q.value(4).toLongLong();
        arr.append(QJsonObject{
            {"key",       q.value(0).toString()},
            {"hostname",  q.value(1).toString()},
            {"model",     q.value(2).toString()},
            {"first_seen", static_cast<double>(q.value(3).toLongLong())},
            {"last_seen",  static_cast<double>(lastSeen)},
            // « en ligne » = vu il y a moins de 2 minutes (au moins un relevé récent).
            {"online",    (now - lastSeen) < 120},
        });
    }
    return arr;
}

QJsonObject MonitorStore::latestMachine(int machineId) const {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT ts, cpu_percent, load1, mem_percent, mem_used, mem_total, "
        "swap_percent, temp_cpu, disk_percent, uptime_s, services_active "
        "FROM sample_machine WHERE machine_id = ? ORDER BY ts DESC LIMIT 1"));
    q.addBindValue(machineId);
    if (!q.exec() || !q.next())
        return {};
    return QJsonObject{
        {"ts",              static_cast<double>(q.value(0).toLongLong())},
        {"cpu_percent",     numOrNull(q.value(1))},
        {"load1",           numOrNull(q.value(2))},
        {"mem_percent",     numOrNull(q.value(3))},
        {"mem_used",        numOrNull(q.value(4))},
        {"mem_total",       numOrNull(q.value(5))},
        {"swap_percent",    numOrNull(q.value(6))},
        {"temp_cpu",        numOrNull(q.value(7))},
        {"disk_percent",    numOrNull(q.value(8))},
        {"uptime_s",        numOrNull(q.value(9))},
        {"services_active", numOrNull(q.value(10))},
    };
}

namespace {
// Cumul d'un bucket / d'un service : sommes + comptes + max, fusionnables entre la
// partie « agregats horaires » et la partie « brut recent » d'une meme fenetre.
struct Acc {
    double  sum[5] = {0, 0, 0, 0, 0};   // cpu, mem, temp, load (+ reserve)
    qint64  cnt[5] = {0, 0, 0, 0, 0};
    double  mx[3]  = {0, 0, 0};          // cpu, temp, mem
    bool    hasMx[3] = {false, false, false};
    qint64  n = 0;
};
void foldMax(Acc& a, int i, const QVariant& v) {
    if (v.isNull()) return;
    const double d = v.toDouble();
    if (!a.hasMx[i] || d > a.mx[i]) { a.mx[i] = d; a.hasMx[i] = true; }
}
QJsonValue avgOrNull(double sum, qint64 n) {
    return n > 0 ? QJsonValue(sum / static_cast<double>(n)) : QJsonValue(QJsonValue::Null);
}
} // namespace

QJsonObject MonitorStore::machineSeries(int machineId, qint64 from, qint64 to,
                                        int maxPoints) const {
    if (maxPoints < 1) maxPoints = 1;
    // Bucket = période / points visés, borné à 1 s minimum. Choisi côté serveur :
    // la granularité suit la fenêtre demandée, le navigateur ne reçoit que des buckets.
    qint64 span = to - from;
    if (span < 1) span = 1;
    qint64 bucket = span / maxPoints;
    if (bucket < 1) bucket = 1;

    // Au-dela d'une heure par point, le brut n'apporte rien : on lit les agregats
    // horaires (arrondis a l'heure) et le brut seulement pour l'heure en cours.
    // Moyenne = somme/compte et max se recombinent exactement : memes valeurs que le brut.
    if (bucket >= 3600)
        bucket = (bucket + 3599) / 3600 * 3600;
    const bool useRollup = bucket >= 3600;
    const qint64 rolled = useRollup ? rolledTo() : 0;

    QMap<qint64, Acc> buckets;   // trie par bucket
    QSqlQuery q(m_db);
    auto bindRange = [&](qint64 a, qint64 b) {
        q.addBindValue(static_cast<qlonglong>(bucket));
        q.addBindValue(static_cast<qlonglong>(bucket));
        q.addBindValue(machineId);
        q.addBindValue(static_cast<qlonglong>(a));
        q.addBindValue(static_cast<qlonglong>(b));
    };
    // Partie agregats : heures entieres [fromH, rolled) ; le brut prend le reste.
    qint64 rawFrom = from;
    if (useRollup) {
        const qint64 fromH = from / 3600 * 3600;
        const qint64 endH = std::min<qint64>(rolled, (to / 3600 + 1) * 3600);
        if (endH > fromH) {
            q.prepare(QStringLiteral(
                "SELECT (hour_ts/?)*? AS b, SUM(cpu_sum), SUM(cpu_n), MAX(cpu_max), "
                " SUM(mem_sum), SUM(mem_n), SUM(temp_sum), SUM(temp_n), MAX(temp_max), "
                " SUM(load_sum), SUM(load_n) "
                "FROM sample_machine_hour WHERE machine_id=? AND hour_ts>=? AND hour_ts<? "
                "GROUP BY b"));
            bindRange(fromH, endH);
            if (q.exec()) {
                while (q.next()) {
                    Acc& a = buckets[q.value(0).toLongLong()];
                    a.sum[0] += q.value(1).toDouble(); a.cnt[0] += q.value(2).toLongLong();
                    foldMax(a, 0, q.value(3));
                    a.sum[1] += q.value(4).toDouble(); a.cnt[1] += q.value(5).toLongLong();
                    a.sum[2] += q.value(6).toDouble(); a.cnt[2] += q.value(7).toLongLong();
                    foldMax(a, 1, q.value(8));
                    a.sum[3] += q.value(9).toDouble(); a.cnt[3] += q.value(10).toLongLong();
                }
            }
            rawFrom = endH;
        }
    }
    // Partie brute : toute la fenetre (petite fenetre) ou seulement la queue recente.
    if (rawFrom <= to) {
        q.prepare(QStringLiteral(
            "SELECT (ts/?)*? AS b, "
            " SUM(cpu_percent), COUNT(cpu_percent), MAX(cpu_percent), "
            " SUM(mem_percent), COUNT(mem_percent), "
            " SUM(temp_cpu), COUNT(temp_cpu), MAX(temp_cpu), "
            " SUM(load1), COUNT(load1) "
            "FROM sample_machine WHERE machine_id=? AND ts>=? AND ts<=? GROUP BY b"));
        bindRange(rawFrom, to);
        if (q.exec()) {
            while (q.next()) {
                Acc& a = buckets[q.value(0).toLongLong()];
                a.sum[0] += q.value(1).toDouble(); a.cnt[0] += q.value(2).toLongLong();
                foldMax(a, 0, q.value(3));
                a.sum[1] += q.value(4).toDouble(); a.cnt[1] += q.value(5).toLongLong();
                a.sum[2] += q.value(6).toDouble(); a.cnt[2] += q.value(7).toLongLong();
                foldMax(a, 1, q.value(8));
                a.sum[3] += q.value(9).toDouble(); a.cnt[3] += q.value(10).toLongLong();
            }
        }
    }

    // AVG/MAX ignorent les NULL : un bucket sans mesure d'une métrique ressort null
    // (compte 0) et devient un trou dans la série, pas un zéro.
    QJsonArray ts, cpu, cpuMax, mem, temp, tempMax, load;
    for (auto it = buckets.constBegin(); it != buckets.constEnd(); ++it) {
        const Acc& a = it.value();
        ts.append(static_cast<double>(it.key()));
        cpu.append(avgOrNull(a.sum[0], a.cnt[0]));
        cpuMax.append(a.hasMx[0] ? QJsonValue(a.mx[0]) : QJsonValue(QJsonValue::Null));
        mem.append(avgOrNull(a.sum[1], a.cnt[1]));
        temp.append(avgOrNull(a.sum[2], a.cnt[2]));
        tempMax.append(a.hasMx[1] ? QJsonValue(a.mx[1]) : QJsonValue(QJsonValue::Null));
        load.append(avgOrNull(a.sum[3], a.cnt[3]));
    }
    return QJsonObject{
        {"bucket_s", static_cast<double>(bucket)},
        {"ts", ts},
        {"cpu", cpu}, {"cpu_max", cpuMax},
        {"mem", mem},
        {"temp", temp}, {"temp_max", tempMax},
        {"load", load},
    };
}

QJsonArray MonitorStore::serviceStats(int machineId, qint64 from, qint64 to) const {
    // Fenetre >= 6 h : heures entieres lues dans les agregats, brut seulement pour les
    // deux bords partiels (< 2 h au total). Sur 90 j : ~20 000 lignes au lieu de 4,7 M.
    QMap<QString, Acc> by;
    QSqlQuery q(m_db);
    auto foldRaw = [&](qint64 a, qint64 b) {   // brut sur [a, b[
        if (b <= a) return;
        q.prepare(QStringLiteral(
            "SELECT service, SUM(cpu_percent), COUNT(cpu_percent), MAX(cpu_percent), "
            " SUM(mem_bytes), COUNT(mem_bytes), MAX(mem_bytes), COUNT(*) "
            "FROM sample_service WHERE machine_id=? AND ts>=? AND ts<? GROUP BY service"));
        q.addBindValue(machineId);
        q.addBindValue(static_cast<qlonglong>(a));
        q.addBindValue(static_cast<qlonglong>(b));
        if (!q.exec()) return;
        while (q.next()) {
            Acc& x = by[q.value(0).toString()];
            x.sum[0] += q.value(1).toDouble(); x.cnt[0] += q.value(2).toLongLong();
            foldMax(x, 0, q.value(3));
            x.sum[1] += q.value(4).toDouble(); x.cnt[1] += q.value(5).toLongLong();
            foldMax(x, 2, q.value(6));
            x.n += q.value(7).toLongLong();
        }
    };
    const qint64 end = to + 1;   // [from, to] inclusif -> [from, end[
    const qint64 A = (from + 3599) / 3600 * 3600;
    const qint64 B = std::min<qint64>(end / 3600 * 3600, rolledTo());
    if (end - from >= 6 * 3600 && B > A) {
        foldRaw(from, A);
        q.prepare(QStringLiteral(
            "SELECT service, SUM(cpu_sum), SUM(cpu_n), MAX(cpu_max), "
            " SUM(mem_sum), SUM(mem_n), MAX(mem_max), SUM(n) "
            "FROM sample_service_hour WHERE machine_id=? AND hour_ts>=? AND hour_ts<? "
            "GROUP BY service"));
        q.addBindValue(machineId);
        q.addBindValue(static_cast<qlonglong>(A));
        q.addBindValue(static_cast<qlonglong>(B));
        if (q.exec()) {
            while (q.next()) {
                Acc& x = by[q.value(0).toString()];
                x.sum[0] += q.value(1).toDouble(); x.cnt[0] += q.value(2).toLongLong();
                foldMax(x, 0, q.value(3));
                x.sum[1] += q.value(4).toDouble(); x.cnt[1] += q.value(5).toLongLong();
                foldMax(x, 2, q.value(6));
                x.n += q.value(7).toLongLong();
            }
        }
        foldRaw(B, end);
    } else {
        foldRaw(from, end);
    }

    // Tri par CPU moyen décroissant (« qui a le plus consommé » en tête), services
    // sans mesure CPU en fin de liste, puis par nom : meme ordre que l'ancien ORDER BY.
    struct Row { QString name; const Acc* a; };
    QVector<Row> rows;
    for (auto it = by.constBegin(); it != by.constEnd(); ++it)
        rows.append({it.key(), &it.value()});
    std::sort(rows.begin(), rows.end(), [](const Row& l, const Row& r) {
        const bool ln = l.a->cnt[0] == 0, rn = r.a->cnt[0] == 0;
        if (ln != rn) return rn;   // mesure presente d'abord
        if (!ln) {
            const double la = l.a->sum[0] / l.a->cnt[0], ra = r.a->sum[0] / r.a->cnt[0];
            if (la != ra) return la > ra;
        }
        return l.name < r.name;
    });
    QJsonArray arr;
    for (const Row& r : rows) {
        const Acc& x = *r.a;
        arr.append(QJsonObject{
            {"service", r.name},
            {"cpu_avg", avgOrNull(x.sum[0], x.cnt[0])},
            {"cpu_max", x.hasMx[0] ? QJsonValue(x.mx[0]) : QJsonValue(QJsonValue::Null)},
            {"mem_avg", avgOrNull(x.sum[1], x.cnt[1])},
            {"mem_max", x.hasMx[2] ? QJsonValue(x.mx[2]) : QJsonValue(QJsonValue::Null)},
            {"samples", static_cast<double>(x.n)},
        });
    }
    return arr;
}

qint64 MonitorStore::rolledTo() const {
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT value FROM rollup_meta WHERE key='rolled_to'")) && q.next())
        return q.value(0).toLongLong();
    return 0;
}

bool MonitorStore::rollupStep(qint64 nowSec, int maxHours) {
    if (!isOpen() || maxHours < 1) return false;
    const qint64 target = nowSec / 3600 * 3600;   // seule une heure REVOLUE est figee
    QSqlQuery q(m_db);
    QVector<int> ids;
    if (q.exec(QStringLiteral("SELECT id FROM machine")))
        while (q.next()) ids.append(q.value(0).toInt());

    qint64 start = rolledTo();
    if (start == 0) {
        // Premier passage : on part du plus ancien releve (par machine, via la cle
        // primaire : MIN(ts) global lirait toute la table).
        qint64 oldest = 0;
        for (int id : ids) {
            q.prepare(QStringLiteral("SELECT MIN(ts) FROM sample_machine WHERE machine_id=?"));
            q.addBindValue(id);
            if (q.exec() && q.next() && !q.value(0).isNull()) {
                const qint64 m = q.value(0).toLongLong();
                if (oldest == 0 || m < oldest) oldest = m;
            }
        }
        if (oldest == 0) return false;   // aucun releve : rien a agreger
        start = oldest / 3600 * 3600;
    }
    if (start >= target) return false;
    const qint64 end = std::min<qint64>(target, start + static_cast<qint64>(maxHours) * 3600);

    if (!m_db.transaction()) return false;
    bool ok = true;
    for (int id : ids) {
        // Par machine : la plage de temps s'appuie alors sur la cle primaire
        // (machine_id, ts[, service]) au lieu de balayer toute la table.
        q.prepare(QStringLiteral(
            "INSERT OR REPLACE INTO sample_machine_hour "
            "(machine_id, hour_ts, n, cpu_sum, cpu_n, cpu_max, mem_sum, mem_n, "
            " temp_sum, temp_n, temp_max, load_sum, load_n) "
            "SELECT machine_id, (ts/3600)*3600, COUNT(*), "
            " SUM(cpu_percent), COUNT(cpu_percent), MAX(cpu_percent), "
            " SUM(mem_percent), COUNT(mem_percent), "
            " SUM(temp_cpu), COUNT(temp_cpu), MAX(temp_cpu), "
            " SUM(load1), COUNT(load1) "
            "FROM sample_machine WHERE machine_id=? AND ts>=? AND ts<? "
            "GROUP BY machine_id, ts/3600"));
        q.addBindValue(id);
        q.addBindValue(static_cast<qlonglong>(start));
        q.addBindValue(static_cast<qlonglong>(end));
        ok = q.exec();
        if (!ok) break;
        q.prepare(QStringLiteral(
            "INSERT OR REPLACE INTO sample_service_hour "
            "(machine_id, hour_ts, service, n, cpu_sum, cpu_n, cpu_max, mem_sum, mem_n, mem_max) "
            "SELECT machine_id, (ts/3600)*3600, service, COUNT(*), "
            " SUM(cpu_percent), COUNT(cpu_percent), MAX(cpu_percent), "
            " SUM(mem_bytes), COUNT(mem_bytes), MAX(mem_bytes) "
            "FROM sample_service WHERE machine_id=? AND ts>=? AND ts<? "
            "GROUP BY machine_id, ts/3600, service"));
        q.addBindValue(id);
        q.addBindValue(static_cast<qlonglong>(start));
        q.addBindValue(static_cast<qlonglong>(end));
        ok = q.exec();
        if (!ok) break;
    }
    if (ok) {
        q.prepare(QStringLiteral("INSERT OR REPLACE INTO rollup_meta(key, value) VALUES('rolled_to', ?)"));
        q.addBindValue(static_cast<qlonglong>(end));
        ok = q.exec();
    }
    if (!ok) {
        m_lastError = q.lastError().text();
        m_db.rollback();
        return false;
    }
    return m_db.commit();
}


qint64 MonitorStore::purgeSamplesBefore(qint64 cutoffTs) {
    // Jamais au-dela de ce qui est deja agrege : sinon des heures disparaitraient de
    // l'historique sans laisser d'agregat.
    const qint64 cutoff = std::min(cutoffTs, rolledTo());
    if (cutoff <= 0)
        return 0;
    QSqlQuery q(m_db);
    QVector<int> ids;
    if (q.exec(QStringLiteral("SELECT id FROM machine")))
        while (q.next()) ids.append(q.value(0).toInt());
    qint64 total = 0;
    // Par machine : `ts < ?` seul ne peut pas utiliser la cle primaire (machine_id,
    // ts, ...) et balayait les 4,7 M lignes ; avec machine_id=? c'est une plage de cle.
    for (int id : ids) {
        for (const char* table : {"sample_machine", "sample_service"}) {
            q.prepare(QStringLiteral("DELETE FROM %1 WHERE machine_id=? AND ts<?")
                          .arg(QLatin1String(table)));
            q.addBindValue(id);
            q.addBindValue(static_cast<qlonglong>(cutoff));
            if (!q.exec()) {
                m_lastError = q.lastError().text();
                return -1;
            }
            total += q.numRowsAffected();
        }
    }
    return total;
}

qint64 MonitorStore::insertActivity(const QString& type, const QString& project,
                                    const QString& machine, qint64 startTs, qint64 endTs,
                                    const QString& status, const QJsonObject& metadata) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO activity (type, project, machine, start_ts, end_ts, duration_s, status, metadata) "
        "VALUES (?,?,?,?,?,?,?,?)"));
    q.addBindValue(type);
    q.addBindValue(project.isEmpty() ? QVariant() : QVariant(project));
    q.addBindValue(machine.isEmpty() ? QVariant() : QVariant(machine));
    q.addBindValue(static_cast<qlonglong>(startTs));
    q.addBindValue(static_cast<qlonglong>(endTs));
    q.addBindValue(static_cast<qlonglong>(endTs >= startTs ? endTs - startTs : 0));
    q.addBindValue(status.isEmpty() ? QVariant() : QVariant(status));
    q.addBindValue(metadata.isEmpty() ? QVariant()
                                      : QVariant(QString::fromUtf8(QJsonDocument(metadata).toJson(QJsonDocument::Compact))));
    if (!q.exec()) { m_lastError = q.lastError().text(); return -1; }
    return q.lastInsertId().toLongLong();
}

QJsonObject MonitorStore::windowStats(int machineId, qint64 from, qint64 to) const {
    if (to < from)
        std::swap(from, to);
    // Les relevés n'arrivent qu'à chaque poll (souvent 15-30 s). On n'élargit
    // que d'un relevé : 90 s attribuait le CPU d'autre chose à un no-op d'1 s.
    constexpr qint64 kMinWindowS = 20;
    if ((to - from) < kMinWindowS) {
        const qint64 mid = from + (to - from) / 2;
        from = mid - kMinWindowS / 2;
        to   = mid + kMinWindowS / 2;
    }
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT AVG(cpu_percent), MAX(cpu_percent), AVG(temp_cpu), MAX(temp_cpu), "
        " AVG(mem_percent), MAX(mem_percent), MAX(load1), COUNT(*) "
        "FROM sample_machine WHERE machine_id=? AND ts>=? AND ts<=?"));
    q.addBindValue(machineId);
    q.addBindValue(static_cast<qlonglong>(from));
    q.addBindValue(static_cast<qlonglong>(to));
    if (!q.exec() || !q.next())
        return {};
    return QJsonObject{
        {"cpu_avg",  numOrNull(q.value(0))}, {"cpu_max",  numOrNull(q.value(1))},
        {"temp_avg", numOrNull(q.value(2))}, {"temp_max", numOrNull(q.value(3))},
        {"mem_avg",  numOrNull(q.value(4))}, {"mem_max",  numOrNull(q.value(5))},
        {"load_max", numOrNull(q.value(6))},
        {"samples",  static_cast<double>(q.value(7).toLongLong())},
    };
}

QJsonObject MonitorStore::buildStats(const QString& machine, qint64 from, qint64 to) const {
    QJsonArray projects;
    QSqlQuery q(m_db);
    // Filtre machine optionnel : chaîne vide => toutes machines.
    const QString machineClause = machine.isEmpty() ? QString()
                                                    : QStringLiteral(" AND machine=?");
    // Durées sur les builds RÉUSSIS uniquement (CASE => NULL sinon, ignoré par AVG/MIN/MAX).
    q.prepare(QStringLiteral(
        "SELECT project, COUNT(*), "
        " SUM(CASE WHEN status='success' THEN 1 ELSE 0 END), "
        " SUM(CASE WHEN status='failed'  THEN 1 ELSE 0 END), "
        " SUM(CASE WHEN status='success' THEN duration_s END), "
        " AVG(CASE WHEN status='success' THEN duration_s END), "
        " MIN(CASE WHEN status='success' THEN duration_s END), "
        " MAX(CASE WHEN status='success' THEN duration_s END) "
        "FROM activity WHERE type='compile' AND start_ts>=? AND start_ts<=?") + machineClause +
        QStringLiteral(" GROUP BY project ORDER BY SUM(CASE WHEN status='success' THEN duration_s END) DESC"));
    q.addBindValue(static_cast<qlonglong>(from));
    q.addBindValue(static_cast<qlonglong>(to));
    if (!machine.isEmpty()) q.addBindValue(machine);

    qint64 totalCount = 0, totalSucc = 0, totalFail = 0, totalDur = 0;
    if (q.exec()) {
        while (q.next()) {
            const qint64 c = q.value(1).toLongLong();
            const qint64 s = q.value(2).toLongLong();
            const qint64 f = q.value(3).toLongLong();
            totalCount += c; totalSucc += s; totalFail += f;
            totalDur += q.value(4).toLongLong();
            projects.append(QJsonObject{
                {"project", q.value(0).toString().isEmpty() ? QStringLiteral("(inconnu)") : q.value(0).toString()},
                {"count", static_cast<double>(c)},
                {"success", static_cast<double>(s)},
                {"failed", static_cast<double>(f)},
                {"total_duration_s", numOrNull(q.value(4))},
                {"avg_duration_s", numOrNull(q.value(5))},
                {"min_duration_s", numOrNull(q.value(6))},
                {"max_duration_s", numOrNull(q.value(7))},
            });
        }
    }
    return QJsonObject{
        {"projects", projects},
        {"total", QJsonObject{
            {"count", static_cast<double>(totalCount)},
            {"success", static_cast<double>(totalSucc)},
            {"failed", static_cast<double>(totalFail)},
            {"total_duration_s", static_cast<double>(totalDur)}}},
    };
}

QJsonArray MonitorStore::recentActivities(const QString& machine, qint64 from, qint64 to,
                                          int limit) const {
    QJsonArray arr;
    if (limit < 1) limit = 20;
    QSqlQuery q(m_db);
    const QString machineClause = machine.isEmpty() ? QString()
                                                    : QStringLiteral(" AND machine=?");
    q.prepare(QStringLiteral(
        "SELECT id, type, project, machine, start_ts, end_ts, duration_s, status, metadata "
        "FROM activity WHERE end_ts>=? AND start_ts<=?") + machineClause +
        QStringLiteral(" ORDER BY start_ts DESC LIMIT ?"));
    q.addBindValue(static_cast<qlonglong>(from));
    q.addBindValue(static_cast<qlonglong>(to));
    if (!machine.isEmpty()) q.addBindValue(machine);
    q.addBindValue(limit);
    if (!q.exec())
        return arr;
    while (q.next()) {
        const QString mkey = q.value(3).toString();
        const qint64 st = q.value(4).toLongLong();
        const qint64 en = q.value(5).toLongLong();
        QJsonObject a{
            {"id", static_cast<double>(q.value(0).toLongLong())},
            {"type", q.value(1).toString()},
            {"project", q.value(2).toString()},
            {"machine", mkey},
            {"start_ts", static_cast<double>(st)},
            {"end_ts", static_cast<double>(en)},
            {"duration_s", static_cast<double>(q.value(6).toLongLong())},
            {"status", q.value(7).toString()},
        };
        const QString meta = q.value(8).toString();
        if (!meta.isEmpty())
            a["metadata"] = QJsonDocument::fromJson(meta.toUtf8()).object();
        // Coût système réel de l'activité : stats sur sa fenêtre exacte.
        int mid = machineIdForKey(mkey);
        // Les activités portent un hostname (socket.gethostname) ; les relevés
        // aussi. Une casse différente ne doit pas laisser CPU/temp vides.
        if (mid < 0 && !mkey.isEmpty()) {
            QSqlQuery qh(m_db);
            qh.prepare(QStringLiteral("SELECT id FROM machine WHERE lower(key)=lower(?)"));
            qh.addBindValue(mkey);
            if (qh.exec() && qh.next())
                mid = qh.value(0).toInt();
        }
        if (mid >= 0)
            a["window"] = windowStats(mid, st, en);
        arr.append(a);
    }
    return arr;
}

} // namespace morfanalytics

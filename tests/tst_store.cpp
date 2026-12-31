// Store across upgrades and downgrades: databases from before the migration chain, a newer build's database,
// a corrupt file, and an upgrade -> downgrade -> upgrade round trip that keeps every span
#include "store.h"

#include "update/sqlite_migrator.h"
#include "update/sqlops_sqlite3.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>
#include <sqlite3.h>

using namespace tokei;
namespace upd = hxui::update;

namespace {

// what every build before the chain ran on each start
const char *kLegacySchema = R"sql(
CREATE TABLE IF NOT EXISTS spans(id INTEGER PRIMARY KEY, start_ms INTEGER NOT NULL, end_ms INTEGER NOT NULL,
  class TEXT NOT NULL DEFAULT '', res_name TEXT NOT NULL DEFAULT '', desktop TEXT NOT NULL DEFAULT '',
  title TEXT NOT NULL DEFAULT '', pid INTEGER NOT NULL DEFAULT 0, exe TEXT NOT NULL DEFAULT '',
  cmdline TEXT NOT NULL DEFAULT '', fg TEXT NOT NULL DEFAULT '', category TEXT NOT NULL DEFAULT '',
  site TEXT NOT NULL DEFAULT '', site_kind TEXT NOT NULL DEFAULT '', site_src TEXT NOT NULL DEFAULT '',
  private INTEGER NOT NULL DEFAULT 0);
CREATE INDEX IF NOT EXISTS spans_start ON spans(start_ms);
CREATE INDEX IF NOT EXISTS spans_end ON spans(end_ms);
)sql";

struct Db {
    sqlite3 *h = nullptr;
    explicit Db(const QString &path) { sqlite3_open(path.toUtf8().constData(), &h); }
    ~Db() { sqlite3_close(h); }
    bool exec(const char *sql) { return sqlite3_exec(h, sql, nullptr, nullptr, nullptr) == SQLITE_OK; }
    qint64 scalar(const char *sql) { return upd::sqlOps(h).scalar(QString::fromUtf8(sql)).value_or(-1); }
};

Span span(qint64 start, const char *cls)
{
    Span s;
    s.startMs = start;
    s.endMs = start + 1000;
    s.cls = QString::fromUtf8(cls);
    s.category = QStringLiteral("dev");
    return s;
}

QByteArray bytes(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// the next build's chain as it would ship: step 2 only adds a column (expand)
QList<upd::Migration> v2Chain()
{
    return {{1, {QStringLiteral("SELECT 1")}, {}},
            {2, {QStringLiteral("ALTER TABLE spans ADD COLUMN project TEXT NOT NULL DEFAULT ''")}, {}}};
}

} // namespace

class TestStore : public QObject {
    Q_OBJECT

private slots:
    void freshDatabaseGetsTheChainVersion()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("tokei.db"));
        Store s;
        QVERIFY2(s.open(path), qPrintable(s.error()));
        QVERIFY(!s.readOnly());
        QVERIFY(s.insert({span(1000, "kitty")}));
        QCOMPARE(Db(path).scalar("PRAGMA user_version"), qint64(Store::schemaVersion()));
        QVERIFY(!QFile::exists(upd::sqliteSnapshotPath(path, 1))); // nothing to keep yet
    }

    void legacyDatabaseIsTheBaselineAndUntouched()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("tokei.db"));
        {
            Db db(path);
            QVERIFY(db.exec(kLegacySchema));
            QVERIFY(db.exec("PRAGMA user_version = 1"));
            QVERIFY(db.exec("INSERT INTO spans(start_ms, end_ms, class) VALUES(5, 6, 'old')"));
        }
        Store s;
        QVERIFY2(s.open(path), qPrintable(s.error()));
        QVERIFY(!s.readOnly());
        QCOMPARE(s.count(), qint64(1));
        QCOMPARE(s.query(0, 10).first().cls, QStringLiteral("old"));
        QVERIFY(!QFile::exists(upd::sqliteSnapshotPath(path, 1))); // already v1: no migration, no snapshot
    }

    void unversionedDatabaseIsSnapshottedThenAdopted()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("tokei.db"));
        {
            Db db(path);
            QVERIFY(db.exec(kLegacySchema));
            QVERIFY(db.exec("INSERT INTO spans(start_ms, end_ms, class) VALUES(5, 6, 'old')"));
        }
        Store s;
        QVERIFY2(s.open(path), qPrintable(s.error()));
        QCOMPARE(s.count(), qint64(1));
        QVERIFY(QFile::exists(upd::sqliteSnapshotPath(path, 1)));
        QCOMPARE(Db(path).scalar("PRAGMA user_version"), qint64(1));
    }

    void newerDatabaseOpensReadOnlyAndStaysAsItWas()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("tokei.db"));
        {
            Store s;
            QVERIFY(s.open(path));
            QVERIFY(s.insert({span(1000, "kitty")}));
        }
        {
            Db db(path);
            QVERIFY(upd::migrateSqlite(path, upd::sqlOps(db.h), v2Chain()).status
                    == upd::MigrationResult::Status::Migrated);
            QVERIFY(db.exec("UPDATE spans SET project = 'tokei'"));
            QVERIFY(db.exec("PRAGMA wal_checkpoint(TRUNCATE)"));
        }
        const QByteArray before = bytes(path);
        Store s;
        QVERIFY2(s.open(path), qPrintable(s.error()));
        QVERIFY(s.readOnly());
        QVERIFY(s.notice().contains(QStringLiteral("newer")));
        QCOMPARE(s.query(0, 5000).size(), 1);
        QVERIFY(!s.insert({span(9000, "firefox")}));
        QVERIFY(!s.update(s.query(0, 5000)));
        QVERIFY(!s.remove({1}));
        QCOMPARE(s.count(), qint64(1));
        QCOMPARE(bytes(path), before);
        QCOMPARE(Db(path).scalar("PRAGMA user_version"), qint64(2));
    }

    void upgradeDowngradeUpgradeKeepsEverySpan()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("tokei.db"));
        { // this build records
            Store s;
            QVERIFY(s.open(path));
            QVERIFY(s.insert({span(1000, "kitty"), span(3000, "firefox")}));
        }
        { // upgrade: the next build migrates (snapshot first) and fills its new column
            Db db(path);
            const auto r = upd::migrateSqlite(path, upd::sqlOps(db.h), v2Chain());
            QCOMPARE(r.status, upd::MigrationResult::Status::Migrated);
            QVERIFY(QFile::exists(r.snapshot));
            QVERIFY(db.exec("INSERT INTO spans(start_ms, end_ms, class, project) VALUES(5000, 6000, 'code', 'tokei')"));
        }
        { // downgrade: this build again, reads all three, writes nothing, leaves the version alone
            Store s;
            QVERIFY(s.open(path));
            QVERIFY(s.readOnly());
            QCOMPARE(s.query(0, 10000).size(), 3);
            QVERIFY(!s.insert({span(7000, "lost")}));
        }
        QCOMPARE(Db(path).scalar("PRAGMA user_version"), qint64(2));
        { // upgrade again: nothing to migrate, the new column's data is still there
            Db db(path);
            QCOMPARE(upd::migrateSqlite(path, upd::sqlOps(db.h), v2Chain()).status,
                     upd::MigrationResult::Status::UpToDate);
            QCOMPARE(db.scalar("SELECT count(*) FROM spans"), qint64(3));
            QCOMPARE(db.scalar("SELECT count(*) FROM spans WHERE project = 'tokei'"), qint64(1));
        }
    }

    void corruptFileIsRefusedNotOverwritten()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("tokei.db"));
        const QByteArray junk(8192, 'x');
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(junk);
        }
        Store s;
        QVERIFY(!s.open(path));
        QVERIFY(!s.isOpen());
        QVERIFY(!s.error().isEmpty());
        QCOMPARE(bytes(path), junk);
    }
};

QTEST_GUILESS_MAIN(TestStore)
#include "tst_store.moc"

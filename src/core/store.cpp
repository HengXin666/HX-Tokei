#include "store.h"

#include "update/sqlops_sqlite3.h"

#include <QDir>
#include <QFileInfo>
#include <sqlite3.h>

namespace tokei {

namespace {

// user_version migration chain (HX-UI-Qt migrateSqlite): append a step for every schema change, never edit one.
// Databases from before the chain already carry user_version 1 and this table, so step 1 is their baseline and
// stays IF NOT EXISTS. Dropping or renaming takes two releases (wiki/shared/upgrade-contract.md, rule 4).
const QList<hxui::update::Migration> kChain{
    {1,
     {QStringLiteral("CREATE TABLE IF NOT EXISTS spans("
                     "id INTEGER PRIMARY KEY, start_ms INTEGER NOT NULL, end_ms INTEGER NOT NULL, "
                     "class TEXT NOT NULL DEFAULT '', res_name TEXT NOT NULL DEFAULT '', desktop TEXT NOT NULL DEFAULT '', "
                     "title TEXT NOT NULL DEFAULT '', pid INTEGER NOT NULL DEFAULT 0, exe TEXT NOT NULL DEFAULT '', "
                     "cmdline TEXT NOT NULL DEFAULT '', fg TEXT NOT NULL DEFAULT '', category TEXT NOT NULL DEFAULT '', "
                     "site TEXT NOT NULL DEFAULT '', site_kind TEXT NOT NULL DEFAULT '', site_src TEXT NOT NULL DEFAULT '', "
                     "private INTEGER NOT NULL DEFAULT 0)"),
      QStringLiteral("CREATE INDEX IF NOT EXISTS spans_start ON spans(start_ms)"),
      QStringLiteral("CREATE INDEX IF NOT EXISTS spans_end ON spans(end_ms)")},
     {}},
};

const char *kColumns = "id, start_ms, end_ms, class, res_name, desktop, title, pid, exe, cmdline, fg, "
                       "category, site, site_kind, site_src, private";

class Stmt {
public:
    Stmt(sqlite3 *db, const char *sql) { sqlite3_prepare_v2(db, sql, -1, &m_stmt, nullptr); }
    ~Stmt() { sqlite3_finalize(m_stmt); }
    bool ok() const { return m_stmt != nullptr; }
    void text(int i, const QString &v)
    {
        const QByteArray b = v.toUtf8();
        sqlite3_bind_text(m_stmt, i, b.constData(), int(b.size()), SQLITE_TRANSIENT);
    }
    void int64(int i, qint64 v) { sqlite3_bind_int64(m_stmt, i, v); }
    int step() { return sqlite3_step(m_stmt); }
    void reset() { sqlite3_reset(m_stmt); sqlite3_clear_bindings(m_stmt); }
    QString col(int i) const
    {
        return QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(m_stmt, i)),
                                 sqlite3_column_bytes(m_stmt, i));
    }
    qint64 colInt(int i) const { return sqlite3_column_int64(m_stmt, i); }

private:
    sqlite3_stmt *m_stmt = nullptr;
};

} // namespace

Store::~Store()
{
    if (m_db)
        sqlite3_close(m_db);
}

bool Store::exec(const char *sql)
{
    char *err = nullptr;
    if (sqlite3_exec(m_db, sql, nullptr, nullptr, &err) == SQLITE_OK)
        return true;
    m_error = QString::fromUtf8(err ? err : "sqlite error");
    sqlite3_free(err);
    return false;
}

int Store::schemaVersion() { return int(kChain.size()); }

bool Store::open(const QString &path)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (sqlite3_open_v2(path.toUtf8().constData(), &m_db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        sqlite3_close(m_db);
        m_db = nullptr;
        return false;
    }
    if (!exec("PRAGMA busy_timeout=2000;"))
        return false;
    const auto r = hxui::update::migrateSqlite(path, hxui::update::sqlOps(m_db), kChain);
    using Status = hxui::update::MigrationResult::Status;
    if (r.status == Status::Failed) {
        m_error = r.error;
        sqlite3_close(m_db);
        m_db = nullptr;
        return false;
    }
    if (r.status == Status::Newer) {
        // a newer build's data: read it, never write it (no WAL switch either, that writes the header)
        m_readOnly = true;
        m_notice = r.error;
        return exec("PRAGMA query_only=ON;");
    }
    return exec("PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL;");
}

bool Store::refuseWrite() const
{
    if (!m_readOnly)
        return false;
    m_error = m_notice;
    return true;
}

bool Store::insert(const QList<Span> &spans)
{
    if (refuseWrite())
        return false;
    if (!m_db || spans.isEmpty())
        return m_db != nullptr;
    exec("BEGIN");
    Stmt st(m_db, "INSERT INTO spans(start_ms, end_ms, class, res_name, desktop, title, pid, exe, cmdline, fg, "
                  "category, site, site_kind, site_src, private) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)");
    bool ok = st.ok();
    for (const Span &s : spans) {
        if (!ok)
            break;
        st.int64(1, s.startMs);
        st.int64(2, s.endMs);
        const QString *texts[] = {&s.cls, &s.name, &s.desktop, &s.title};
        for (int i = 0; i < 4; ++i)
            st.text(3 + i, *texts[i]);
        st.int64(7, s.pid);
        st.text(8, s.exe);
        st.text(9, s.cmdline);
        st.text(10, s.fg);
        st.text(11, s.category);
        st.text(12, s.site);
        st.text(13, s.siteKind);
        st.text(14, s.siteSrc);
        st.int64(15, s.isPrivate ? 1 : 0);
        ok = st.step() == SQLITE_DONE;
        st.reset();
    }
    if (!ok)
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    exec(ok ? "COMMIT" : "ROLLBACK");
    return ok;
}

bool Store::update(const QList<Span> &spans)
{
    if (!m_db || refuseWrite())
        return false;
    exec("BEGIN");
    Stmt st(m_db, "UPDATE spans SET category=?, site=?, site_kind=?, site_src=?, class=?, res_name=?, desktop=?, "
                  "title=?, exe=?, cmdline=?, fg=?, pid=?, private=? WHERE id=?");
    bool ok = st.ok();
    for (const Span &s : spans) {
        if (!ok)
            break;
        const QString *texts[] = {&s.category, &s.site,  &s.siteKind, &s.siteSrc, &s.cls, &s.name,
                                  &s.desktop,  &s.title, &s.exe,      &s.cmdline, &s.fg};
        for (int i = 0; i < 11; ++i)
            st.text(1 + i, *texts[i]);
        st.int64(12, s.pid);
        st.int64(13, s.isPrivate ? 1 : 0);
        st.int64(14, s.id);
        ok = st.step() == SQLITE_DONE;
        st.reset();
    }
    exec(ok ? "COMMIT" : "ROLLBACK");
    return ok;
}

bool Store::remove(const QList<qint64> &ids)
{
    if (!m_db || refuseWrite())
        return false;
    Stmt st(m_db, "DELETE FROM spans WHERE id=?");
    for (qint64 id : ids) {
        st.int64(1, id);
        st.step();
        st.reset();
    }
    return true;
}

QList<Span> Store::query(qint64 fromMs, qint64 toMs) const
{
    QList<Span> out;
    if (!m_db)
        return out;
    const QByteArray sql = QByteArray("SELECT ") + kColumns
        + " FROM spans WHERE end_ms > ? AND start_ms < ? ORDER BY start_ms";
    Stmt st(m_db, sql.constData());
    st.int64(1, fromMs);
    st.int64(2, toMs);
    while (st.step() == SQLITE_ROW) {
        Span s;
        s.id = st.colInt(0);
        s.startMs = st.colInt(1);
        s.endMs = st.colInt(2);
        s.cls = st.col(3);
        s.name = st.col(4);
        s.desktop = st.col(5);
        s.title = st.col(6);
        s.pid = st.colInt(7);
        s.exe = st.col(8);
        s.cmdline = st.col(9);
        s.fg = st.col(10);
        s.category = st.col(11);
        s.site = st.col(12);
        s.siteKind = st.col(13);
        s.siteSrc = st.col(14);
        s.isPrivate = st.colInt(15) != 0;
        out << s;
    }
    return out;
}

qint64 Store::count() const
{
    if (!m_db)
        return 0;
    Stmt st(m_db, "SELECT count(*) FROM spans");
    return st.step() == SQLITE_ROW ? st.colInt(0) : 0;
}

} // namespace tokei

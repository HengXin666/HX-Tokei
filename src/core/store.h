// SQLite span table (WAL); writes come in batches, one transaction per flush. The schema is versioned in
// user_version and migrated by HX-UI-Qt's migrateSqlite (snapshot <db>.pre-v<N> first); a database written by a
// newer build opens read-only.
#pragma once

#include "types.h"

#include <QList>
#include <QString>

struct sqlite3;

namespace tokei {

class Store {
public:
    Store() = default;
    ~Store();
    Store(const Store &) = delete;
    Store &operator=(const Store &) = delete;

    static int schemaVersion(); // user_version this build writes

    bool open(const QString &path); // false when it cannot be opened or a migration step failed
    bool isOpen() const { return m_db != nullptr; }
    bool readOnly() const { return m_readOnly; } // newer schema than this build: queries work, writes are refused
    QString notice() const { return m_notice; }  // why it is read-only
    QString error() const { return m_error; }

    bool insert(const QList<Span> &spans);
    bool update(const QList<Span> &spans); // category, site and privacy fields by id
    bool remove(const QList<qint64> &ids);
    QList<Span> query(qint64 fromMs, qint64 toMs) const; // spans overlapping [from, to)
    qint64 count() const;

private:
    bool exec(const char *sql);
    bool refuseWrite() const;
    sqlite3 *m_db = nullptr;
    bool m_readOnly = false;
    QString m_notice;
    mutable QString m_error;
};

} // namespace tokei

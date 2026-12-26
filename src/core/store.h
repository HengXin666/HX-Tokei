// SQLite span table (WAL); writes come in batches, one transaction per flush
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

    bool open(const QString &path, bool readOnly = false);
    bool isOpen() const { return m_db != nullptr; }
    QString error() const { return m_error; }

    bool insert(const QList<Span> &spans);
    bool update(const QList<Span> &spans); // category, site and privacy fields by id
    bool remove(const QList<qint64> &ids);
    QList<Span> query(qint64 fromMs, qint64 toMs) const; // spans overlapping [from, to)
    qint64 count() const;

private:
    bool exec(const char *sql);
    bool migrate();
    sqlite3 *m_db = nullptr;
    mutable QString m_error;
};

} // namespace tokei

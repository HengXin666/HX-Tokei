// /proc reads: window process snapshot and the foreground job of a terminal window
#pragma once

#include "types.h"

#include <QList>
#include <QStringList>
#include <optional>

namespace tokei {

struct ProcStat {
    qint64 pid = 0;
    qint64 ppid = 0;
    qint64 pgrp = 0;
    qint64 tty = 0;
    qint64 tpgid = 0;
    quint64 start = 0;
    QString comm;
};

class ProcReader {
public:
    explicit ProcReader(QString root = QStringLiteral("/proc")) : m_root(std::move(root)) {}

    std::optional<ProcStat> stat(qint64 pid) const;
    QStringList cmdline(qint64 pid) const;
    QString exe(qint64 pid) const;
    QList<qint64> children(qint64 pid) const;

    ProcSnap snapshot(qint64 pid) const;
    // newest foreground job under the terminal; the caption breaks ties between tabs
    ProcSnap terminal(qint64 pid, const QString &caption) const;

    static QString label(const QStringList &argv); // claude, codex, nvim, "node server" -> server
    static QString shortCmdline(const QStringList &argv);
    static std::optional<ProcStat> parseStat(const QByteArray &text);

private:
    QString path(qint64 pid, const char *leaf) const;
    QString m_root;
};

} // namespace tokei

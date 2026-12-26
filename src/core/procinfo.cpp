#include "procinfo.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

namespace tokei {

static QByteArray readSmall(const QString &file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.read(64 * 1024);
}

QString ProcReader::path(qint64 pid, const char *leaf) const
{
    return QStringLiteral("%1/%2/%3").arg(m_root).arg(pid).arg(QLatin1String(leaf));
}

std::optional<ProcStat> ProcReader::parseStat(const QByteArray &text)
{
    const int open = text.indexOf('(');
    const int close = text.lastIndexOf(')');
    if (open < 0 || close < open)
        return std::nullopt;
    const QList<QByteArray> f = text.mid(close + 2).simplified().split(' ');
    if (f.size() < 20)
        return std::nullopt;
    ProcStat s;
    s.pid = text.left(open).trimmed().toLongLong();
    s.comm = QString::fromUtf8(text.mid(open + 1, close - open - 1));
    s.ppid = f[1].toLongLong();
    s.pgrp = f[2].toLongLong();
    s.tty = f[4].toLongLong();
    s.tpgid = f[5].toLongLong();
    s.start = f[19].toULongLong();
    return s;
}

std::optional<ProcStat> ProcReader::stat(qint64 pid) const
{
    return parseStat(readSmall(path(pid, "stat")));
}

QStringList ProcReader::cmdline(qint64 pid) const
{
    QByteArray raw = readSmall(path(pid, "cmdline"));
    if (raw.endsWith('\0'))
        raw.chop(1);
    QStringList out;
    for (const QByteArray &part : raw.split('\0'))
        out << QString::fromUtf8(part);
    if (out.size() == 1 && out.first().isEmpty())
        return {};
    return out;
}

QString ProcReader::exe(qint64 pid) const
{
    return QFileInfo(path(pid, "exe")).symLinkTarget();
}

QList<qint64> ProcReader::children(qint64 pid) const
{
    QList<qint64> out;
    const QDir tasks(path(pid, "task"));
    for (const QString &tid : tasks.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QByteArray raw = readSmall(tasks.filePath(tid + QStringLiteral("/children")));
        for (const QByteArray &c : raw.simplified().split(' ')) {
            if (!c.isEmpty())
                out << c.toLongLong();
        }
    }
    return out;
}

QString ProcReader::shortCmdline(const QStringList &argv)
{
    // argv[0] and at most three arguments: enough to name a tool, short of tokens passed further down
    return argv.mid(0, 4).join(QLatin1Char(' ')).left(200);
}

ProcSnap ProcReader::snapshot(qint64 pid) const
{
    if (pid <= 0)
        return {};
    return {exe(pid), shortCmdline(cmdline(pid)), QString()};
}

static bool isShell(const QString &label)
{
    static const QSet<QString> shells{QStringLiteral("bash"), QStringLiteral("zsh"), QStringLiteral("fish"),
                                      QStringLiteral("sh"),   QStringLiteral("dash"), QStringLiteral("nu"),
                                      QStringLiteral("xonsh"), QStringLiteral("tmux"), QStringLiteral("screen")};
    return shells.contains(label);
}

ProcSnap ProcReader::terminal(qint64 pid, const QString &caption) const
{
    ProcSnap best = snapshot(pid);
    if (pid <= 0)
        return best;
    struct Cand { qint64 pid; quint64 start; int score; QStringList argv; };
    QList<Cand> cands;
    QList<QPair<qint64, int>> queue{{pid, 0}};
    QSet<qint64> seen;
    while (!queue.isEmpty()) {
        const auto [cur, depth] = queue.takeFirst();
        if (seen.contains(cur) || depth > 5 || seen.size() > 256)
            continue;
        seen.insert(cur);
        const auto st = stat(cur);
        if (st && st->tty != 0 && st->tpgid == st->pid) {
            const QStringList argv = cmdline(cur);
            const QString lab = label(argv);
            const int score = (!lab.isEmpty() && caption.contains(lab, Qt::CaseInsensitive) ? 2 : 0)
                + (isShell(lab) ? 0 : 1);
            cands.append({cur, st->start, score, argv});
        }
        for (qint64 child : children(cur))
            queue.append({child, depth + 1});
    }
    const Cand *pick = nullptr;
    for (const Cand &c : cands) {
        if (!pick || c.score > pick->score || (c.score == pick->score && c.start > pick->start))
            pick = &c;
    }
    if (pick) {
        best.fg = label(pick->argv);
        best.cmdline = shortCmdline(pick->argv);
        best.exe = exe(pick->pid);
    }
    return best;
}

static QString packageName(const QString &script)
{
    const QStringList parts = script.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    const int nm = int(parts.lastIndexOf(QStringLiteral("node_modules")));
    if (nm >= 0 && nm + 1 < parts.size()) {
        const QString pkg = parts[nm + 1].startsWith(QLatin1Char('@')) && nm + 2 < parts.size() ? parts[nm + 2]
                                                                                                : parts[nm + 1];
        return pkg;
    }
    return parts.size() >= 2 ? parts[parts.size() - 2] : QString();
}

QString ProcReader::label(const QStringList &argv)
{
    if (argv.isEmpty())
        return {};
    static const QSet<QString> interpreters{
        QStringLiteral("node"), QStringLiteral("nodejs"), QStringLiteral("bun"),  QStringLiteral("deno"),
        QStringLiteral("python"), QStringLiteral("python3"), QStringLiteral("uv"), QStringLiteral("uvx"),
        QStringLiteral("npx"), QStringLiteral("pnpm"), QStringLiteral("ruby"), QStringLiteral("perl")};
    QString base = argv.first().section(QLatin1Char('/'), -1);
    if (base.startsWith(QLatin1String("python3.")))
        base = QStringLiteral("python3");
    if (!interpreters.contains(base))
        return base;
    for (int i = 1; i < argv.size(); ++i) {
        const QString &a = argv[i];
        if (a.startsWith(QLatin1Char('-')) || a == QLatin1String("run") || a == QLatin1String("exec"))
            continue;
        QString name = a.section(QLatin1Char('/'), -1);
        name.remove(QRegularExpression(QStringLiteral("\\.(m?js|cjs|ts|py)$")));
        static const QSet<QString> generic{QStringLiteral("cli"), QStringLiteral("index"), QStringLiteral("main"),
                                           QStringLiteral("bin"), QStringLiteral("__main__")};
        if (generic.contains(name))
            name = packageName(a);
        if (name == QLatin1String("claude-code"))
            name = QStringLiteral("claude");
        return name.isEmpty() ? base : name;
    }
    return base;
}

} // namespace tokei

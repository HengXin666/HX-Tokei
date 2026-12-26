// Terminal foreground job resolution over a fake /proc tree
#include "procinfo.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace tokei;

class ProcTest : public QObject {
    Q_OBJECT
    QTemporaryDir m_root;

    // stat fields after "(comm)": state ppid pgrp session tty tpgid ... starttime is the 20th
    void proc(qint64 pid, qint64 ppid, qint64 pgrp, qint64 tty, qint64 tpgid, quint64 start, const QStringList &argv,
              const QList<qint64> &children = {})
    {
        const QString dir = m_root.filePath(QString::number(pid));
        QDir().mkpath(dir + QStringLiteral("/task/") + QString::number(pid));
        QFile stat(dir + QStringLiteral("/stat"));
        QVERIFY(stat.open(QIODevice::WriteOnly));
        QStringList rest(13, QStringLiteral("0"));
        stat.write(QStringLiteral("%1 (%2) S %3 %4 %4 %5 %6 %7 %8\n")
                       .arg(pid).arg(argv.first().section(QLatin1Char('/'), -1)).arg(ppid).arg(pgrp).arg(tty).arg(tpgid)
                       .arg(rest.join(QLatin1Char(' '))).arg(start).toUtf8());
        QFile cmd(dir + QStringLiteral("/cmdline"));
        QVERIFY(cmd.open(QIODevice::WriteOnly));
        cmd.write(argv.join(QChar(0)).toUtf8() + QByteArray(1, '\0'));
        QFile ch(dir + QStringLiteral("/task/") + QString::number(pid) + QStringLiteral("/children"));
        QVERIFY(ch.open(QIODevice::WriteOnly));
        QStringList ids;
        for (qint64 c : children)
            ids << QString::number(c);
        ch.write(ids.join(QLatin1Char(' ')).toUtf8());
    }

private slots:
    void initTestCase()
    {
        // konsole 100 with two tabs: shell 200 at a prompt (tty 34817), shell 300 running claude 310 (tty 34818)
        proc(100, 1, 100, 0, -1, 1000, {QStringLiteral("/usr/bin/konsole")}, {200, 300});
        proc(200, 100, 200, 34817, 200, 2000, {QStringLiteral("/bin/bash")});
        proc(300, 100, 300, 34818, 310, 3000, {QStringLiteral("/bin/zsh")}, {310});
        proc(310, 300, 310, 34818, 310, 4000, {QStringLiteral("node"), QStringLiteral("/usr/lib/node_modules/@anthropic-ai/claude-code/cli.js")}, {320});
        proc(320, 310, 310, 34818, 310, 5000, {QStringLiteral("/bin/bash"), QStringLiteral("-c"), QStringLiteral("make")});
    }

    void parseStatWithSpacesInComm()
    {
        const auto s = ProcReader::parseStat("42 (Web Content (x)) S 1 42 42 34817 42 0 0 0 0 0 0 0 0 0 0 0 0 0 777");
        QVERIFY(s);
        QCOMPARE(s->comm, QStringLiteral("Web Content (x)"));
        QCOMPARE(s->ppid, 1);
        QCOMPARE(s->tpgid, 42);
        QCOMPARE(s->start, 777u);
    }

    void labels()
    {
        QCOMPARE(ProcReader::label({QStringLiteral("/usr/bin/claude")}), QStringLiteral("claude"));
        QCOMPARE(ProcReader::label({QStringLiteral("node"), QStringLiteral("/usr/lib/node_modules/@anthropic-ai/claude-code/cli.js")}),
                 QStringLiteral("claude"));
        QCOMPARE(ProcReader::label({QStringLiteral("node"), QStringLiteral("/usr/lib/node_modules/@openai/codex/bin/codex.js")}),
                 QStringLiteral("codex"));
        QCOMPARE(ProcReader::label({QStringLiteral("python3.13"), QStringLiteral("-m"), QStringLiteral("aider")}), QStringLiteral("aider"));
        QCOMPARE(ProcReader::label({QStringLiteral("nvim"), QStringLiteral("a.cpp")}), QStringLiteral("nvim"));
    }

    void foregroundPrefersAgentMatchingCaption()
    {
        const ProcReader r(m_root.path());
        const ProcSnap snap = r.terminal(100, QStringLiteral("✳ claude: 修测试"));
        QCOMPARE(snap.fg, QStringLiteral("claude"));
        QVERIFY(snap.cmdline.contains(QStringLiteral("claude-code")));
    }

    void foregroundFallsBackToNewestNonShell()
    {
        const ProcReader r(m_root.path());
        QCOMPARE(r.terminal(100, QStringLiteral("~ : something")).fg, QStringLiteral("claude"));
        QCOMPARE(r.terminal(200, QStringLiteral("~ : bash")).fg, QStringLiteral("bash"));
    }

    void missingPidIsHarmless()
    {
        const ProcReader r(m_root.path());
        const ProcSnap snap = r.terminal(999, QString());
        QVERIFY(snap.fg.isEmpty());
        QVERIFY(r.snapshot(0).cmdline.isEmpty());
    }
};

QTEST_GUILESS_MAIN(ProcTest)
#include "tst_procinfo.moc"

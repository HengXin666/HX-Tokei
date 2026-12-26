// Heartbeat planning: 2 minute cadence, category mapping, VS Code and private spans skipped, cli arguments
#include "test_util.h"
#include "wakatime.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace tokei;
using namespace tokei::test;

class WakaTest : public QObject {
    Q_OBJECT
    RuleSet m_rules = defaultRules();
    WakaConfig m_cfg;

    Span classified(const char *cls, const char *title, const char *from, const char *to, const char *fg = "")
    {
        static const Classifier c = classifier();
        Span s = span(cls, title, from, to);
        s.fg = QString::fromUtf8(fg);
        c.classify(s, nullptr);
        return s;
    }

private slots:
    void missingConfigSkipsGracefully()
    {
        QTemporaryDir home;
        QTemporaryDir bin;
        const QString cli = bin.path() + QStringLiteral("/wakatime-cli");
        QFile f(cli);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("#!/bin/sh\n");
        f.close();
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("WAKATIME_HOME", home.path().toUtf8());
        qunsetenv("WAKATIME_API_KEY");
        WakaConfig cfg;
        cfg.cli = cli;
        QString why;
        QVERIFY(!wakaUsable(wakaStatus(cfg), &why));
        QVERIFY(why.endsWith(QStringLiteral(".wakatime.cfg missing")));
        QFile c(home.path() + QStringLiteral("/.wakatime.cfg"));
        QVERIFY(c.open(QIODevice::WriteOnly));
        c.write("[settings]\napi_key = waka_x\n");
        c.close();
        QVERIFY(wakaUsable(wakaStatus(cfg), &why));
        cfg.cli = bin.path() + QStringLiteral("/nope");
        QVERIFY(!wakaUsable(wakaStatus(cfg), &why));
        qunsetenv("WAKATIME_HOME");
    }

    void cadence()
    {
        const Span s = classified("org.kde.konsole", "✳ x", "2026-12-26T10:00:00", "2026-12-26T10:09:00", "claude");
        const QList<Heartbeat> beats = planHeartbeats(s, m_rules, m_cfg);
        QCOMPARE(beats.size(), 6); // 0, 2, 4, 6, 8 minutes and the end
        for (int i = 1; i < beats.size() - 1; ++i)
            QCOMPARE(beats[i].time - beats[i - 1].time, 120.0);
        QCOMPARE(beats.last().time, double(s.endMs) / 1000.0);
        QCOMPARE(beats.first().category, QStringLiteral("ai coding"));
        QCOMPARE(beats.first().entity, QStringLiteral("claude"));
        for (int i = 1; i < beats.size(); ++i)
            QVERIFY(beats[i].time - beats[i - 1].time < 15 * 60); // joined into one WakaTime duration
    }

    void mapping()
    {
        QCOMPARE(wakaCategory(classified("jetbrains-clion", "x", "2026-12-26T10:00:00", "2026-12-26T10:10:00"), m_rules),
                 QStringLiteral("coding"));
        QCOMPARE(wakaCategory(classified("libreoffice-writer", "a.docx", "2026-12-26T10:00:00", "2026-12-26T10:10:00"), m_rules),
                 QStringLiteral("writing docs"));
        Span gh = classified("firefox", "hx/tokei · GitHub — Mozilla Firefox", "2026-12-26T10:00:00", "2026-12-26T10:10:00");
        QCOMPARE(wakaCategory(gh, m_rules), QStringLiteral("researching"));
        QCOMPARE(wakaEntity(gh, m_rules), QStringLiteral("github.com"));
        Span bili = classified("firefox", "x_哔哩哔哩_bilibili — Mozilla Firefox", "2026-12-26T10:00:00", "2026-12-26T10:10:00");
        QVERIFY(wakaCategory(bili, m_rules).isEmpty());
        QVERIFY(wakaCategory(classified("wechat", "微信", "2026-12-26T10:00:00", "2026-12-26T10:10:00"), m_rules).isEmpty());
    }

    void vscodeSkipped()
    {
        const Span code = classified("code", "a.cpp - X - Visual Studio Code", "2026-12-26T10:00:00", "2026-12-26T11:00:00");
        QCOMPARE(code.category, QStringLiteral("编码"));
        QVERIFY(planHeartbeats(code, m_rules, m_cfg).isEmpty());
        const Span chat = classified("code", "Chat - X - Visual Studio Code", "2026-12-26T10:00:00", "2026-12-26T11:00:00");
        QCOMPARE(chat.category, QStringLiteral("AI 协作"));
        QVERIFY(planHeartbeats(chat, m_rules, m_cfg).isEmpty());
    }

    void shortAndPrivateSkipped()
    {
        QVERIFY(planHeartbeats(classified("org.kde.konsole", "x", "2026-12-26T10:00:00", "2026-12-26T10:00:20", "claude"),
                               m_rules, m_cfg).isEmpty());
        Span p = classified("org.kde.konsole", "x", "2026-12-26T10:00:00", "2026-12-26T10:30:00", "claude");
        p.isPrivate = true;
        QVERIFY(planHeartbeats(p, m_rules, m_cfg).isEmpty());
    }

    void cliArguments()
    {
        const Span s = classified("org.kde.konsole", "x", "2026-12-26T10:00:00", "2026-12-26T10:03:00", "codex");
        const QList<Heartbeat> beats = planHeartbeats(s, m_rules, m_cfg);
        const QStringList args = wakaArgs(beats);
        QCOMPARE(args.mid(0, 8), (QStringList{QStringLiteral("--entity"), QStringLiteral("codex"), QStringLiteral("--entity-type"),
                                             QStringLiteral("app"), QStringLiteral("--category"), QStringLiteral("ai coding"),
                                             QStringLiteral("--plugin"), kWakaPlugin}));
        QCOMPARE(args.last(), QStringLiteral("--extra-heartbeats"));
        const QJsonArray extra = QJsonDocument::fromJson(wakaExtraJson(beats)).array();
        QCOMPARE(extra.size(), beats.size() - 1);
        QCOMPARE(extra[0].toObject().value(QStringLiteral("type")).toString(), QStringLiteral("app"));
        QVERIFY(kWakaPlugin.startsWith(QStringLiteral("hx-tokei/")));
    }
};

QTEST_GUILESS_MAIN(WakaTest)
#include "tst_wakatime.moc"

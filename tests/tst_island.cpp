// Island Cards() JSON against HX-Island docs/contract.md
#include "island_cards.h"
#include "test_util.h"

#include <QFile>
#include <QJsonArray>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QtTest>

using namespace tokei;
using namespace tokei::test;

// An executable file at dir/rel, parents created
static QString executable(const QTemporaryDir &dir, const QString &rel)
{
    const QString path = dir.filePath(rel);
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write("#!/bin/sh\n");
    f.close();
    f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
    return path;
}

// HOME pointed at dir, nothing else set: the daemon's environment under systemd with no AppImage runtime
static QProcessEnvironment homeOnly(const QTemporaryDir &dir)
{
    QProcessEnvironment env;
    env.insert(QStringLiteral("HOME"), dir.path());
    return env;
}

// What HX-Island runs: QProcess::splitCommand, first word the program
static QStringList launched(const QString &openApp) { return QProcess::splitCommand(openApp); }

class IslandTest : public QObject {
    Q_OBJECT

private slots:
    void statCard()
    {
        QList<Span> today{span("konsole", "", "2026-12-26T09:00:00", "2026-12-26T12:10:00", "AI 协作"),
                          span("code", "", "2026-12-26T13:00:00", "2026-12-26T14:30:00", "编码"),
                          span("wechat", "", "2026-12-26T14:30:00", "2026-12-26T14:50:00", "聊天"),
                          span("mpv", "", "2026-12-26T15:00:00", "2026-12-26T15:10:00", "视频")};
        Span bili = span("firefox", "", "2026-12-26T20:00:00", "2026-12-26T21:20:00", "视频");
        bili.site = QStringLiteral("bilibili.com");
        today << bili;
        const QJsonArray cards = islandCards(today, 15, QStringLiteral("konsole --hold -e \"/x/hx-tokei\" today"));
        QCOMPARE(cards.size(), 1);
        const QJsonObject c = cards[0].toObject();
        QCOMPARE(c.value(QStringLiteral("id")).toString(), QStringLiteral("today"));
        QCOMPARE(c.value(QStringLiteral("kind")).toString(), QStringLiteral("stat"));
        QCOMPARE(c.value(QStringLiteral("title")).toString(), QStringLiteral("今日"));
        QCOMPARE(c.value(QStringLiteral("value")).toString(), QStringLiteral("6 小时 30 分"));
        QCOMPARE(c.value(QStringLiteral("subtitle")).toString(),
                 QStringLiteral("AI 协作 3 小时 10 分 · 编码 1 小时 30 分 · 视频 1 小时 30 分 · B 站 1 小时 20 分"));
        QCOMPARE(c.value(QStringLiteral("progress")).toDouble(), 190.0 / 390.0);
        QCOMPARE(c.value(QStringLiteral("urgency")).toInt(), 0);
        QCOMPARE(c.value(QStringLiteral("openApp")).toString(), QStringLiteral("konsole --hold -e \"/x/hx-tokei\" today"));
        QVERIFY(c.value(QStringLiteral("updatedAt")).toInteger() > 0);
    }

    void shortBilibiliNotShown()
    {
        Span bili = span("firefox", "", "2026-12-26T20:00:00", "2026-12-26T20:10:00", "视频");
        bili.site = QStringLiteral("bilibili.com");
        QVERIFY(!islandSubtitle({bili}, 15).contains(QStringLiteral("B 站")));
    }

    void emptyDay()
    {
        const QJsonObject c = islandCards({}, 15, QString())[0].toObject();
        QCOMPARE(c.value(QStringLiteral("value")).toString(), QStringLiteral("0 分"));
        QCOMPARE(c.value(QStringLiteral("progress")).toDouble(), -1.0);
        QCOMPARE(c.value(QStringLiteral("subtitle")).toString(), QStringLiteral("还没有记录"));
    }

    // run through FUSE: the AppImage itself, its AppRun hands "today" to the CLI
    void openAppPrefersAppImage()
    {
        QTemporaryDir dir;
        const QString image = executable(dir, QStringLiteral("My Apps/HX \"Tokei\".AppImage"));
        executable(dir, QStringLiteral("mount/AppRun"));
        executable(dir, QStringLiteral("bin/hx-tokei"));
        QProcessEnvironment env = homeOnly(dir);
        env.insert(QStringLiteral("APPIMAGE"), image);
        env.insert(QStringLiteral("APPDIR"), dir.filePath(QStringLiteral("mount")));
        QCOMPARE(launched(openAppCommand(env, dir.filePath(QStringLiteral("bin")))),
                 (QStringList{QStringLiteral("konsole"), QStringLiteral("--hold"), QStringLiteral("-e"), image,
                              QStringLiteral("today")}));
    }

    void openAppUsesAppDirAppRun()
    {
        QTemporaryDir dir;
        const QString appRun = executable(dir, QStringLiteral("mount dir/AppRun"));
        executable(dir, QStringLiteral("bin/hx-tokei"));
        QProcessEnvironment env = homeOnly(dir);
        env.insert(QStringLiteral("APPDIR"), dir.filePath(QStringLiteral("mount dir")));
        QCOMPARE(launched(openAppCommand(env, dir.filePath(QStringLiteral("bin")))),
                 (QStringList{QStringLiteral("konsole"), QStringLiteral("--hold"), QStringLiteral("-e"), appRun,
                              QStringLiteral("today")}));
    }

    // neither variable: the extracted AppImage (#10) or a native install, the CLI beside the daemon
    void openAppUsesCliBesideDaemon()
    {
        QTemporaryDir dir;
        const QString cli = executable(dir, QStringLiteral("app/usr/bin/hx-tokei"));
        QCOMPARE(launched(openAppCommand(homeOnly(dir), dir.filePath(QStringLiteral("app/usr/bin")))),
                 (QStringList{QStringLiteral("konsole"), QStringLiteral("--hold"), QStringLiteral("-e"), cli,
                              QStringLiteral("today")}));
    }

    // nothing found anywhere: still an absolute path, the AppImage install-appimage.sh puts in ~/Apps
    void openAppFallsBackToInstallPath()
    {
        QTemporaryDir dir;
        const QStringList args = launched(openAppCommand(homeOnly(dir), dir.filePath(QStringLiteral("nowhere"))));
        QCOMPARE(args.value(3), dir.filePath(QStringLiteral("Apps/HX-Tokei.AppImage")));
    }
};

QTEST_GUILESS_MAIN(IslandTest)
#include "tst_island.moc"

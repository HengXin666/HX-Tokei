// Island Cards() JSON against HX-Island docs/contract.md
#include "island_cards.h"
#include "test_util.h"

#include <QJsonArray>
#include <QtTest>

using namespace tokei;
using namespace tokei::test;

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
        const QJsonArray cards = islandCards(today, 15);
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
        const QJsonObject c = islandCards({}, 15)[0].toObject();
        QCOMPARE(c.value(QStringLiteral("value")).toString(), QStringLiteral("0 分"));
        QCOMPARE(c.value(QStringLiteral("progress")).toDouble(), -1.0);
        QCOMPARE(c.value(QStringLiteral("subtitle")).toString(), QStringLiteral("还没有记录"));
    }
};

QTEST_GUILESS_MAIN(IslandTest)
#include "tst_island.moc"

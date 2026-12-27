// Day aggregation across midnight in Asia/Shanghai, sites top list and store round trip with reclassify
#include "aggregate.h"
#include "report.h"
#include "store.h"
#include "test_util.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace tokei;
using namespace tokei::test;

class AggregateTest : public QObject {
    Q_OBJECT

    static Span site(const char *key, const char *kind, const char *from, const char *to)
    {
        Span s = span("firefox", "", from, to, "浏览");
        s.site = QString::fromUtf8(key);
        s.siteKind = QString::fromUtf8(kind);
        return s;
    }

private slots:
    void midnightSplit()
    {
        const QList<Span> spans{span("konsole", "", "2026-12-25T23:20:00", "2026-12-26T00:40:00", "AI 协作"),
                                span("code", "", "2026-12-26T09:00:00", "2026-12-26T10:00:00", "编码")};
        const QTimeZone tz = shanghai();
        QCOMPARE(totalMs(clip(spans, dayRange(QDate(2026, 12, 25), tz))), 40 * 60000);
        QCOMPARE(totalMs(clip(spans, dayRange(QDate(2026, 12, 26), tz))), 100 * 60000);
        const QList<Bucket> days = perDay(spans, QDate(2026, 12, 24), QDate(2026, 12, 26), tz);
        QCOMPARE(days.size(), 3);
        QCOMPARE(days[0].ms, 0);
        QCOMPARE(days[1].ms, 40 * 60000);
        QCOMPARE(days[2].ms, 100 * 60000);
        QVERIFY(days[2].label.contains(QStringLiteral("周六")));
    }

    void dayBoundaryIsLocalNotUtc()
    {
        // 07:30 Shanghai is 23:30 UTC the day before; it belongs to the local day
        const QList<Span> spans{span("code", "", "2026-12-26T07:30:00", "2026-12-26T08:30:00", "编码")};
        QCOMPARE(totalMs(clip(spans, dayRange(QDate(2026, 12, 26), shanghai()))), 60 * 60000);
        QCOMPARE(totalMs(clip(spans, dayRange(QDate(2026, 12, 25), shanghai()))), 0);
    }

    void categoryGrouping()
    {
        const QList<Span> spans{span("a", "", "2026-12-26T09:00:00", "2026-12-26T10:00:00", "编码"),
                                span("b", "", "2026-12-26T10:00:00", "2026-12-26T12:00:00", "AI 协作"),
                                span("c", "", "2026-12-26T12:00:00", "2026-12-26T12:30:00", "编码")};
        const QList<Bucket> g = groupBy(spans, [](const Span &s) { return s.category; });
        QCOMPARE(g[0].key, QStringLiteral("AI 协作"));
        QCOMPARE(g[1].ms, 90 * 60000);
        QCOMPARE(aiShare(spans), 120.0 / 210.0);
    }

    void topEntriesMixAppsAndSites()
    {
        QList<Span> spans{span("code", "", "2026-12-26T09:00:00", "2026-12-26T10:00:00", "编码"),
                          span("konsole", "", "2026-12-26T10:00:00", "2026-12-26T10:10:00", "AI 协作"),
                          site("bilibili.com", "video", "2026-12-26T11:00:00", "2026-12-26T11:20:00"),
                          site("bilibili.com", "live", "2026-12-26T12:00:00", "2026-12-26T12:10:00"),
                          span("mpv", "", "2026-12-26T13:00:00", "2026-12-26T13:15:00", "视频")};
        Span hidden = span("keepassxc", "", "2026-12-26T14:00:00", "2026-12-26T14:30:00", "系统");
        hidden.isPrivate = true;
        spans << hidden;
        const RuleSet rules = defaultRules();
        const QList<Bucket> rows = aboveMinutes(topBuckets(spans, QStringLiteral("entry"), Privacy(), rules.sites()), 15);
        QCOMPARE(rows.size(), 3); // konsole 10 min and mpv exactly 15 min are cut
        QCOMPARE(rows[0].key, QStringLiteral("app:code"));
        QCOMPARE(rows[1].key, QStringLiteral("app:(private)"));
        QCOMPARE(rows[2].key, QStringLiteral("site:bilibili.com"));
        QCOMPARE(rows[2].ms, 30 * 60000);
        QVERIFY(rows[2].label != rows[2].key);
    }

    void sitesTopTenOverFifteenMinutes()
    {
        QList<Span> spans;
        // twelve sites at 16..27 minutes, one at 10 minutes, bilibili at 5 minutes
        for (int i = 0; i < 12; ++i) {
            Span s = site("x", "", "2026-12-26T09:00:00", "2026-12-26T09:00:00");
            s.site = QStringLiteral("site%1.com").arg(i);
            s.endMs = s.startMs + qint64(16 + i) * 60000;
            spans << s;
        }
        spans << site("small.com", "", "2026-12-26T11:00:00", "2026-12-26T11:10:00");
        spans << site("bilibili.com", "video", "2026-12-26T12:00:00", "2026-12-26T12:03:00");
        spans << site("bilibili.com", "live", "2026-12-26T13:00:00", "2026-12-26T13:02:00");
        const RuleSet rules = defaultRules();
        const SitesReport r = sitesReport(spans, rules.sites(), Privacy(), 15, 10);
        QCOMPARE(r.top.size(), 10);
        QCOMPARE(r.top.first().key, QStringLiteral("site11.com"));
        QVERIFY(std::any_of(r.top.begin(), r.top.end(), [](const Bucket &b) { return b.key == kBilibili; }));
        QVERIFY(std::none_of(r.top.begin(), r.top.end(), [](const Bucket &b) { return b.key == QLatin1String("small.com"); }));
        QCOMPARE(r.bilibili.ms, 5 * 60000);
        QCOMPARE(r.bilibili.label, QStringLiteral("B 站"));
        QCOMPARE(r.bilibiliKinds.size(), 2);
        QCOMPARE(r.bilibiliKinds[0].label, QStringLiteral("视频"));

        const SitesReport loose = sitesReport(spans, rules.sites(), Privacy(), 5, 20);
        QCOMPARE(loose.top.size(), 14);
    }

    void exportTimesAreIsoWithOffset()
    {
        const Span s = span("code", "a.cpp", "2026-12-26T09:00:00", "2026-12-26T09:30:00", "编码");
        const QJsonObject o = spanJson(s, shanghai());
        QCOMPARE(o.value(QStringLiteral("start")).toString(), QStringLiteral("2026-12-26T09:00:00+08:00"));
        QCOMPARE(QDateTime::fromString(o.value(QStringLiteral("end")).toString(), Qt::ISODate).toMSecsSinceEpoch(), s.endMs);
    }

    void storeRoundTripAndReclassify()
    {
        QTemporaryDir dir;
        Store store;
        QVERIFY(store.open(dir.filePath(QStringLiteral("tokei.db"))));
        Span a = span("firefox", "求推荐键盘 - V2EX — Mozilla Firefox", "2026-12-26T09:00:00", "2026-12-26T09:20:00", "浏览");
        a.siteSrc = QStringLiteral("");
        Span b = span("org.kde.konsole", "✳ x", "2026-12-26T09:20:00", "2026-12-26T09:50:00", "编码");
        b.fg = QStringLiteral("claude");
        QVERIFY(store.insert({a, b}));
        QCOMPARE(store.count(), 2);
        QList<Span> rows = store.query(at("2026-12-26T09:10:00"), at("2026-12-26T09:30:00"));
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows[1].fg, QStringLiteral("claude"));

        const Classifier c = classifier(R"({"blacklist":{"mode":"drop","titles":["键盘"]}})");
        QList<Span> changed;
        QList<qint64> dropped;
        for (Span s : rows) {
            if (!c.reclassify(s))
                dropped << s.id;
            else
                changed << s;
        }
        QVERIFY(store.update(changed));
        QVERIFY(store.remove(dropped));
        rows = store.query(0, std::numeric_limits<qint64>::max());
        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows[0].category, QStringLiteral("AI 协作"));
    }
};

QTEST_GUILESS_MAIN(AggregateTest)
#include "tst_aggregate.moc"

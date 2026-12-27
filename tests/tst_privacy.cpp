// privacy.json: blacklist in both modes, aliases, public export contents
#include "report.h"
#include "test_util.h"

#include <QtTest>

using namespace tokei;
using namespace tokei::test;

static const char *kPrivacy = R"({
  "blacklist": {"mode": "private", "domains": ["bank.example.com", "xvideos.com"], "classes": ["^org\\.keepassxc\\.KeePassXC$"], "titles": ["病历|体检报告"]},
  "aliases": {"linux.do": {"name": "L 站", "category": "AI 协作"}},
  "public": {"sites": ["bilibili.com", "linux.do"], "categories": true}
})";

class PrivacyTest : public QObject {
    Q_OBJECT

private slots:
    void blacklistPrivateMode()
    {
        const Classifier c = classifier(kPrivacy);
        Span s = span("org.keepassxc.KeePassXC", "Passwords.kdbx - KeePassXC", "2026-12-26T09:00:00", "2026-12-26T09:05:00");
        s.pid = 42;
        s.cmdline = QStringLiteral("keepassxc /home/u/Passwords.kdbx");
        QVERIFY(c.classify(s, nullptr));
        QVERIFY(s.isPrivate);
        QCOMPARE(s.cls, QStringLiteral("隐私"));
        QCOMPARE(s.title, QStringLiteral("隐私"));
        QVERIFY(s.cmdline.isEmpty());
        QCOMPARE(s.pid, 0);
        QCOMPARE(s.durationMs(), 5 * 60000); // time still counts
    }

    void blacklistSubdomainAndTitle()
    {
        const Classifier c = classifier(kPrivacy);
        Span s = span("firefox", "账户 — Mozilla Firefox", "2026-12-26T09:00:00", "2026-12-26T09:05:00");
        const BrowserState ext{QStringLiteral("www.bank.example.com"), QString(), QStringLiteral("账户")};
        QVERIFY(c.classify(s, &ext));
        QVERIFY(s.isPrivate);
        QVERIFY(s.site.isEmpty());
        Span t = span("org.kde.okular", "2026 体检报告.pdf — Okular", "2026-12-26T09:00:00", "2026-12-26T09:05:00");
        QVERIFY(c.classify(t, nullptr));
        QVERIFY(t.isPrivate);
    }

    void dropMode()
    {
        const Classifier c = classifier(R"({"blacklist":{"mode":"drop","classes":["keepassxc"]}})");
        Span s = span("org.keepassxc.KeePassXC", "x", "2026-12-26T09:00:00", "2026-12-26T09:05:00");
        QVERIFY(!c.classify(s, nullptr));
    }

    void aliases()
    {
        const Classifier c = classifier(kPrivacy);
        Span s = span("firefox", "水一贴 - LINUX DO — Mozilla Firefox", "2026-12-26T09:00:00", "2026-12-26T09:30:00");
        QVERIFY(c.classify(s, nullptr));
        QCOMPARE(s.site, QStringLiteral("linux.do"));
        QCOMPARE(s.category, QStringLiteral("AI 协作")); // alias category overrides the rule
        QCOMPARE(c.privacy().displayName(QStringLiteral("linux.do"), QStringLiteral("LINUX DO")), QStringLiteral("L 站"));
    }

    void publicExportOnlyAggregates()
    {
        const Classifier c = classifier(kPrivacy);
        QList<Span> spans;
        auto add = [&](const char *cls, const char *title, const char *from, const char *to) {
            Span s = span(cls, title, from, to);
            QVERIFY(c.classify(s, nullptr));
            spans << s;
        };
        add("firefox", "冬日散步_哔哩哔哩_bilibili — Mozilla Firefox", "2026-12-26T09:00:00", "2026-12-26T09:40:00");
        add("firefox", "水一贴 - LINUX DO — Mozilla Firefox", "2026-12-26T10:00:00", "2026-12-26T10:20:00");
        add("firefox", "求推荐 - V2EX — Mozilla Firefox", "2026-12-26T11:00:00", "2026-12-26T11:30:00");
        add("org.keepassxc.KeePassXC", "secret.kdbx", "2026-12-26T12:00:00", "2026-12-26T12:10:00");
        const Period p{QDate(2026, 12, 26), QDate(2026, 12, 26), shanghai()};
        const QJsonObject o = publicExportJson(spans, p, c.privacy(), c.rules().sites());
        const QByteArray text = QJsonDocument(o).toJson(QJsonDocument::Compact);
        QVERIFY(!text.contains("V2EX") && !text.contains("v2ex"));
        QVERIFY(!text.contains("kdbx") && !text.contains("firefox") && !text.contains("散步"));
        const QJsonArray sites = o.value(QStringLiteral("sites")).toArray();
        QCOMPARE(sites.size(), 2);
        QCOMPARE(sites[0].toObject().value(QStringLiteral("name")).toString(), QStringLiteral("B 站"));
        QCOMPARE(sites[1].toObject().value(QStringLiteral("name")).toString(), QStringLiteral("L 站"));
        QCOMPARE(o.value(QStringLiteral("totalMs")).toInteger(), 100 * 60000);
        QVERIFY(o.contains(QStringLiteral("categories")));
    }
};

QTEST_GUILESS_MAIN(PrivacyTest)
#include "tst_privacy.moc"

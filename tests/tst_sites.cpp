// Domain extraction, bilibili page kinds, forum site rules and title fallback
#include "test_util.h"

#include <QtTest>

using namespace tokei;
using namespace tokei::test;

class SitesTest : public QObject {
    Q_OBJECT
    RuleSet m_rules = defaultRules();

private slots:
    void splitUrl_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<QString>("host");
        QTest::addColumn<QString>("path");
        QTest::newRow("plain") << "https://www.bilibili.com/video/BV1xx?p=2#t=10" << "www.bilibili.com" << "/video/BV1xx";
        QTest::newRow("port") << "http://localhost:5370/console" << "localhost:5370" << "/console";
        QTest::newRow("userinfo") << "https://u:p@linux.do/t/1" << "linux.do" << "/t/1";
        QTest::newRow("bare") << "https://v2ex.com" << "v2ex.com" << "/";
        QTest::newRow("query only") << "https://news.ycombinator.com?p=2" << "news.ycombinator.com" << "/";
    }

    void splitUrl()
    {
        QFETCH(QString, url);
        QFETCH(QString, host);
        QFETCH(QString, path);
        QString h, p;
        SiteTable::splitUrl(url, &h, &p);
        QCOMPARE(h, host);
        QCOMPARE(p, path);
    }

    void normalizeHost()
    {
        QCOMPARE(SiteTable::normalizeHost(QStringLiteral("WWW.Bilibili.com")), QStringLiteral("bilibili.com"));
        QCOMPARE(SiteTable::normalizeHost(QStringLiteral("m.zhihu.com")), QStringLiteral("zhihu.com"));
        QCOMPARE(SiteTable::normalizeHost(QStringLiteral("linux.do:443")), QStringLiteral("linux.do"));
        QCOMPARE(SiteTable::normalizeHost(QStringLiteral("www.com")), QStringLiteral("www.com"));
    }

    void bilibiliKinds_data()
    {
        QTest::addColumn<QString>("host");
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("kind");
        QTest::newRow("video") << "www.bilibili.com" << "/video/BV1GJ411x7h7" << "video";
        QTest::newRow("bangumi") << "www.bilibili.com" << "/bangumi/play/ep12345" << "video";
        QTest::newRow("live") << "live.bilibili.com" << "/21452505" << "live";
        QTest::newRow("dynamic") << "t.bilibili.com" << "/" << "dynamic";
        QTest::newRow("opus") << "www.bilibili.com" << "/opus/9876" << "dynamic";
        QTest::newRow("search") << "search.bilibili.com" << "/all" << "search";
        QTest::newRow("home") << "www.bilibili.com" << "/" << "home";
        QTest::newRow("space") << "space.bilibili.com" << "/123/video" << "space";
        QTest::newRow("other") << "message.bilibili.com" << "/" << "other";
    }

    void bilibiliKinds()
    {
        QFETCH(QString, host);
        QFETCH(QString, path);
        QFETCH(QString, kind);
        const SiteMatch m = m_rules.sites().fromUrl(host, path);
        QCOMPARE(m.site, QStringLiteral("bilibili.com"));
        QCOMPARE(m.kind, kind);
    }

    void bilibiliKindFromTitles()
    {
        QCOMPARE(bilibiliKindFromTitle(QStringLiteral("【4K】冬日散步_哔哩哔哩_bilibili")), QStringLiteral("video"));
        QCOMPARE(bilibiliKindFromTitle(QStringLiteral("哔哩哔哩 (゜-゜)つロ 干杯~-bilibili")), QStringLiteral("home"));
        QCOMPARE(bilibiliKindFromTitle(QStringLiteral("某某的直播间 - 哔哩哔哩直播")), QStringLiteral("live"));
        QCOMPARE(bilibiliKindFromTitle(QStringLiteral("动态首页-哔哩哔哩")), QStringLiteral("dynamic"));
        QCOMPARE(bilibiliKindFromTitle(QStringLiteral("某某的个人空间-哔哩哔哩视频")), QStringLiteral("space"));
    }

    void forums_data()
    {
        QTest::addColumn<QString>("host");
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("site");
        QTest::addColumn<QString>("category");
        QTest::newRow("linux.do") << "linux.do" << "/t/topic/1" << "linux.do" << "论坛";
        QTest::newRow("v2ex") << "www.v2ex.com" << "/t/1" << "v2ex.com" << "论坛";
        QTest::newRow("nga") << "bbs.nga.cn" << "/read.php" << "nga.cn" << "论坛";
        QTest::newRow("ngabbs") << "ngabbs.com" << "/thread.php" << "nga.cn" << "论坛";
        QTest::newRow("tieba") << "tieba.baidu.com" << "/p/1" << "tieba.baidu.com" << "论坛";
        QTest::newRow("zhihu") << "www.zhihu.com" << "/question/1" << "zhihu.com" << "论坛";
        QTest::newRow("s1") << "bbs.saraba1st.com" << "/2b/thread-1-1-1.html" << "stage1st.com" << "论坛";
        QTest::newRow("52pojie") << "www.52pojie.cn" << "/thread-1.html" << "52pojie.cn" << "论坛";
        QTest::newRow("reddit") << "old.reddit.com" << "/r/kde" << "reddit.com" << "论坛";
        QTest::newRow("hn") << "news.ycombinator.com" << "/item" << "news.ycombinator.com" << "论坛";
        QTest::newRow("douban group") << "www.douban.com" << "/group/topic/1" << "douban.com/group" << "论坛";
        QTest::newRow("douban other") << "movie.douban.com" << "/subject/1" << "douban.com" << "";
        QTest::newRow("juejin") << "juejin.cn" << "/post/1" << "juejin.cn" << "论坛";
        QTest::newRow("bbs.*") << "bbs.example.org" << "/forum" << "bbs.example.org" << "论坛";
        QTest::newRow("unknown") << "www.example.org" << "/" << "example.org" << "";
    }

    void forums()
    {
        QFETCH(QString, host);
        QFETCH(QString, path);
        QFETCH(QString, site);
        QFETCH(QString, category);
        const SiteMatch m = m_rules.sites().fromUrl(host, path);
        QCOMPARE(m.site, site);
        QCOMPARE(m.rule ? m.rule->category : QString(), category);
        if (!category.isEmpty())
            QCOMPARE(m_rules.sites().rule(m.site)->category, category); // daemon only sees the key
    }

    void titleFallback_data()
    {
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("site");
        QTest::newRow("bili") << "冬日散步_哔哩哔哩_bilibili" << "bilibili.com";
        QTest::newRow("v2ex") << "求推荐键盘 - V2EX" << "v2ex.com";
        QTest::newRow("linux do") << "水一贴 - 搞七捻三 - LINUX DO" << "linux.do";
        QTest::newRow("hn") << "Show HN: tokei | Hacker News" << "news.ycombinator.com";
        QTest::newRow("reddit") << "What DE do you use? : r/linux" << "reddit.com";
        QTest::newRow("none") << "新标签页" << "";
    }

    void titleFallback()
    {
        QFETCH(QString, title);
        QFETCH(QString, site);
        QCOMPARE(m_rules.sites().fromTitle(title).site, site);
    }

    void stripBrowserSuffix()
    {
        QCOMPARE(Classifier::stripBrowserSuffix(QStringLiteral("V2EX — Mozilla Firefox")), QStringLiteral("V2EX"));
        QCOMPARE(Classifier::stripBrowserSuffix(QStringLiteral("a - b - Google Chrome")), QStringLiteral("a - b"));
        QCOMPARE(Classifier::stripBrowserSuffix(QStringLiteral("x — Mozilla Firefox Private Browsing")), QStringLiteral("x"));
    }
};

QTEST_GUILESS_MAIN(SitesTest)
#include "tst_sites.moc"

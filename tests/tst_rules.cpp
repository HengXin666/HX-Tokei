// Rule table against realistic windows from this desktop, user override order and reclassify
#include "test_util.h"

#include <QtTest>

using namespace tokei;
using namespace tokei::test;

class RulesTest : public QObject {
    Q_OBJECT

private slots:
    void table_data()
    {
        QTest::addColumn<QString>("cls");
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("fg");
        QTest::addColumn<QString>("cmdline");
        QTest::addColumn<QString>("category");
        QTest::addColumn<QString>("site");
        const QString ff = QStringLiteral(" — Mozilla Firefox");
        auto row = [](const char *name, const QString &cls, const QString &title, const QString &fg,
                      const QString &cmd, const char *cat, const char *site = "") {
            QTest::newRow(name) << cls << title << fg << cmd << QString::fromUtf8(cat) << QString::fromUtf8(site);
        };
        const QString F = QStringLiteral("firefox");
        const QString K = QStringLiteral("org.kde.konsole");
        row("bili video", F, QStringLiteral("【4K】冬日散步_哔哩哔哩_bilibili") + ff, {}, {}, "视频", "bilibili.com");
        row("bili live", F, QStringLiteral("直播间 - 哔哩哔哩直播，二次元弹幕直播平台") + ff, {}, {}, "视频", "bilibili.com");
        row("v2ex", F, QStringLiteral("Arch 滚挂了怎么办 - V2EX") + ff, {}, {}, "论坛", "v2ex.com");
        row("linux.do", F, QStringLiteral("水一贴 - 搞七捻三 - LINUX DO") + ff, {}, {}, "论坛", "linux.do");
        row("zhihu", F, QStringLiteral("如何评价 KDE Plasma 6？ - 知乎") + ff, {}, {}, "论坛", "zhihu.com");
        row("nga", F, QStringLiteral("[讨论] 版本强度 NGA玩家社区") + ff, {}, {}, "论坛", "nga.cn");
        row("tieba", F, QStringLiteral("原神吧_百度贴吧") + ff, {}, {}, "论坛", "tieba.baidu.com");
        row("chatgpt", F, QStringLiteral("ChatGPT") + ff, {}, {}, "AI 协作", "chatgpt.com");
        row("deepseek", F, QStringLiteral("DeepSeek - 探索未至之境") + ff, {}, {}, "AI 协作");
        row("hark", F, QStringLiteral("Hark") + ff, {}, {}, "AI 协作");
        row("doubao", F, QStringLiteral("豆包 - 字节跳动旗下 AI 智能助手") + ff, {}, {}, "AI 协作");
        row("github", F, QStringLiteral("hx/HX-Tokei: 窗口停留时间统计 · GitHub") + ff, {}, {}, "浏览", "github.com");
        row("cppreference", F, QStringLiteral("std::vector - cppreference.com") + ff, {}, {}, "浏览", "cppreference.com");
        row("youtube", F, QStringLiteral("Frieren 28 - YouTube") + ff, {}, {}, "视频", "youtube.com");
        row("new tab", F, QStringLiteral("新标签页") + ff, {}, {}, "浏览");
        row("chrome", QStringLiteral("google-chrome"), QStringLiteral("Kimi - Google Chrome"), {}, {}, "AI 协作");
        row("konsole claude", K, QStringLiteral("✳ 修复测试"), QStringLiteral("claude"), QStringLiteral("claude --resume"), "AI 协作");
        row("konsole claude title only", K, QStringLiteral("✳ Claude Code"), {}, {}, "AI 协作");
        row("kitty codex", QStringLiteral("kitty"), QStringLiteral("codex"), QStringLiteral("codex"),
            QStringLiteral("node /usr/lib/node_modules/@openai/codex/bin/codex.js"), "AI 协作");
        row("konsole hxoa", K, QStringLiteral("~/HX-Home : hxoa"), QStringLiteral("hxoa"), QStringLiteral("/home/u/.local/bin/hxoa pull"), "AI 协作");
        row("konsole bash", K, QStringLiteral("~/code : bash"), QStringLiteral("bash"), QStringLiteral("bash"), "编码");
        row("konsole nvim", K, QStringLiteral("tracker.cpp (~/code) - NVIM"), QStringLiteral("nvim"), QStringLiteral("nvim tracker.cpp"), "编码");
        row("konsole btop", K, QStringLiteral("btop"), QStringLiteral("btop"), QStringLiteral("btop"), "系统");
        row("vscode", QStringLiteral("code"), QStringLiteral("tracker.cpp - HX-Tokei - Visual Studio Code"), {}, {}, "编码");
        row("vscode chat", QStringLiteral("code"), QStringLiteral("Chat - HX-Tokei - Visual Studio Code"), {}, {}, "AI 协作");
        row("clion", QStringLiteral("jetbrains-clion"), QStringLiteral("HX-Tokei – tracker.cpp"), {}, {}, "编码");
        row("wechat", QStringLiteral("wechat"), QStringLiteral("微信"), {}, {}, "聊天");
        row("qq", QStringLiteral("QQ"), QStringLiteral("QQ"), {}, {}, "聊天");
        row("telegram", QStringLiteral("org.telegram.desktop"), QStringLiteral("Telegram (3)"), {}, {}, "聊天");
        row("mpv", QStringLiteral("mpv"), QStringLiteral("[Nekomoe] Frieren - 28.mkv - mpv"), {}, {}, "视频");
        row("mitemite", QStringLiteral("hx-mitemite"), QStringLiteral("[Nekomoe] Frieren - 28.mkv - HX-MiteMite"), {}, {}, "视频");
        row("miru legacy", QStringLiteral("hx-miru"), QStringLiteral("HX-Miru"), {}, {}, "视频");
        row("studio", QStringLiteral("HXLoLi-Studio"), QStringLiteral("HXLoLi Studio"), {}, {}, "音乐");
        row("steam", QStringLiteral("steam"), QStringLiteral("Steam"), {}, {}, "游戏");
        row("writer", QStringLiteral("libreoffice-writer"), QStringLiteral("周报.docx - LibreOffice Writer"), {}, {}, "文档");
        row("okular", QStringLiteral("org.kde.okular"), QStringLiteral("论文.pdf — Okular"), {}, {}, "文档");
        row("dolphin", QStringLiteral("org.kde.dolphin"), QStringLiteral("下载 — Dolphin"), {}, {}, "系统");
        row("hx-pxy", QStringLiteral("hx-pxy"), QStringLiteral("HX-Pxy"), {}, {}, "系统");
        row("wocuwu", QStringLiteral("wocuwu"), QStringLiteral("WocUwu"), {}, {}, "AI 协作");
        row("unknown", QStringLiteral("some-new-app"), QStringLiteral("hello"), {}, {}, "其他");
    }

    void table()
    {
        QFETCH(QString, cls);
        QFETCH(QString, title);
        QFETCH(QString, fg);
        QFETCH(QString, cmdline);
        QFETCH(QString, category);
        QFETCH(QString, site);
        static const Classifier c = classifier();
        Span s;
        s.cls = cls;
        s.title = title;
        s.fg = fg;
        s.cmdline = cmdline;
        QVERIFY(c.classify(s, nullptr));
        QCOMPARE(s.category, category);
        if (!site.isEmpty())
            QCOMPARE(s.site, site);
    }

    void shippedRulesHaveNoErrors()
    {
        const RuleSet r = defaultRules();
        QVERIFY2(r.errors().isEmpty(), qPrintable(r.errors().join(QStringLiteral("; "))));
        QVERIFY(r.size() >= 18);
        QVERIFY(r.sites().size() >= 40);
    }

    void userRulesWinOverSitesAndDefaults()
    {
        RuleSet r;
        const QJsonObject base = QJsonDocument::fromJson(R"({"browsers":"^firefox$","rules":[{"category":"浏览","class":"@browsers"}],
            "sites":[{"key":"bilibili.com","category":"视频","domains":["bilibili.com"],"titleRe":"bilibili"}]})").object();
        const QJsonObject user = QJsonDocument::fromJson(R"({"rules":[{"category":"其他","site":"^bilibili\\.com$"}]})").object();
        r.append(base, false);
        r.append(user, true);
        Classifier c(r, Privacy());
        Span s;
        s.cls = QStringLiteral("firefox");
        s.title = QStringLiteral("x_哔哩哔哩_bilibili — Mozilla Firefox");
        c.classify(s, nullptr);
        QCOMPARE(s.site, QStringLiteral("bilibili.com"));
        QCOMPARE(s.category, QStringLiteral("其他"));
    }

    void reclassifyKeepsExtensionSites()
    {
        const Classifier c = classifier();
        Span ext;
        ext.cls = QStringLiteral("firefox");
        ext.title = QStringLiteral("无标题 — Mozilla Firefox");
        ext.site = QStringLiteral("linux.do");
        ext.siteSrc = QStringLiteral("ext");
        ext.category = QStringLiteral("其他");
        QVERIFY(c.reclassify(ext));
        QCOMPARE(ext.site, QStringLiteral("linux.do"));
        QCOMPARE(ext.category, QStringLiteral("论坛"));

        Span old = span("firefox", "xx - V2EX — Mozilla Firefox", "2026-12-26T09:00:00", "2026-12-26T09:10:00", "浏览");
        QVERIFY(c.reclassify(old));
        QCOMPARE(old.site, QStringLiteral("v2ex.com"));
        QCOMPARE(old.category, QStringLiteral("论坛"));
    }
};

QTEST_GUILESS_MAIN(RulesTest)
#include "tst_rules.moc"

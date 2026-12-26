// Span lifecycle: focus switches, title-only changes, idle cut-back, lock, suspend, browser sub-spans
#include "test_util.h"
#include "tracker.h"

#include <QtTest>

using namespace tokei;
using namespace tokei::test;

class TrackerTest : public QObject {
    Q_OBJECT

    Classifier m_classifier = classifier();
    QList<Span> m_out;
    std::unique_ptr<Tracker> m_t;

    static WindowInfo win(const char *cls, const char *caption, qint64 pid = 10)
    {
        return {QString::fromUtf8(cls), QString(), QString::fromUtf8(caption), QString(), pid};
    }

private slots:
    void init()
    {
        m_out.clear();
        m_t = std::make_unique<Tracker>(&m_classifier, [this](const Span &s) { m_out << s; });
    }

    void focusSwitchClosesAndOpens()
    {
        m_t->focus(win("code", "a.cpp - X - Visual Studio Code"), {}, at("2026-12-26T09:00:00"));
        QVERIFY(m_t->isOpen());
        m_t->focus(win("wechat", "微信", 20), {}, at("2026-12-26T09:10:00"));
        QCOMPARE(m_out.size(), 1);
        QCOMPARE(m_out[0].category, QStringLiteral("编码"));
        QCOMPARE(m_out[0].durationMs(), 600000);
        m_t->focus({}, {}, at("2026-12-26T09:12:00"));
        QCOMPARE(m_out.size(), 2);
        QCOMPARE(m_out[1].category, QStringLiteral("聊天"));
        QVERIFY(!m_t->isOpen());
    }

    void titleOnlyChangeKeepsSpan()
    {
        const ProcSnap claude{QStringLiteral("/usr/bin/claude"), QStringLiteral("claude"), QStringLiteral("claude")};
        m_t->focus(win("org.kde.konsole", "✳ 任务 A"), claude, at("2026-12-26T10:00:00"));
        m_t->focus(win("org.kde.konsole", "✻ 任务 A"), claude, at("2026-12-26T10:00:01"));
        m_t->focus(win("org.kde.konsole", "✳ 任务 B"), claude, at("2026-12-26T10:05:00"));
        QVERIFY(m_out.isEmpty());
        m_t->shutdown(at("2026-12-26T10:30:00"));
        QCOMPARE(m_out.size(), 1);
        QCOMPARE(m_out[0].title, QStringLiteral("✳ 任务 A"));
        QCOMPARE(m_out[0].category, QStringLiteral("AI 协作"));
        QCOMPARE(m_out[0].fg, QStringLiteral("claude"));
    }

    void foregroundChangeSplits()
    {
        m_t->focus(win("org.kde.konsole", "~ : bash"), {QString(), QStringLiteral("bash"), QStringLiteral("bash")},
                   at("2026-12-26T10:00:00"));
        m_t->focus(win("org.kde.konsole", "~ : claude"), {QString(), QStringLiteral("claude"), QStringLiteral("claude")},
                   at("2026-12-26T10:02:00"));
        QCOMPARE(m_out.size(), 1);
        QCOMPARE(m_out[0].category, QStringLiteral("编码"));
    }

    void idleCutsBackToLastActivity()
    {
        m_t->focus(win("code", "a.cpp"), {}, at("2026-12-26T09:00:00"));
        m_t->idle(at("2026-12-26T09:20:00"), at("2026-12-26T09:25:00"));
        QCOMPARE(m_out.size(), 1);
        QCOMPARE(m_out[0].endMs, at("2026-12-26T09:20:00"));
        QVERIFY(!m_t->isOpen());
        m_t->focus(win("wechat", "微信", 20), {}, at("2026-12-26T09:30:00")); // focus while idle: no span
        QVERIFY(!m_t->isOpen());
        m_t->resume(at("2026-12-26T09:40:00"));
        QVERIFY(m_t->isOpen());
        m_t->shutdown(at("2026-12-26T09:50:00"));
        QCOMPARE(m_out.size(), 2);
        QCOMPARE(m_out[1].startMs, at("2026-12-26T09:40:00"));
        QCOMPARE(m_out[1].category, QStringLiteral("聊天"));
    }

    void idleBeforeSpanStartDropsIt()
    {
        m_t->focus(win("code", "a.cpp"), {}, at("2026-12-26T09:00:00"));
        m_t->idle(at("2026-12-26T08:55:00"), at("2026-12-26T09:00:00"));
        QVERIFY(m_out.isEmpty());
    }

    void lockAndSuspend()
    {
        m_t->focus(win("code", "a.cpp"), {}, at("2026-12-26T09:00:00"));
        m_t->lock(true, at("2026-12-26T09:30:00"));
        m_t->sleep(true, at("2026-12-26T09:31:00"));
        QCOMPARE(m_out.size(), 1);
        m_t->sleep(false, at("2026-12-26T12:00:00"));
        QVERIFY(!m_t->isOpen()); // still locked
        m_t->lock(false, at("2026-12-26T12:00:10"));
        QVERIFY(m_t->isOpen());
        m_t->shutdown(at("2026-12-26T12:10:10"));
        QCOMPARE(m_out.size(), 2);
        QCOMPARE(m_out[1].durationMs(), 600000);
        QCOMPARE(totalOf(m_out), 30 * 60000 + 600000);
    }

    void browserSubSpans()
    {
        m_t->focus(win("firefox", "【4K】散步_哔哩哔哩_bilibili — Mozilla Firefox"), {}, at("2026-12-26T20:00:00"));
        m_t->browser({QStringLiteral("bilibili.com"), QStringLiteral("video"), QStringLiteral("【4K】散步_哔哩哔哩_bilibili")},
                     at("2026-12-26T20:00:00"));
        // extension and title agree: no split
        m_t->focus(win("firefox", "V2EX — Mozilla Firefox"), {}, at("2026-12-26T20:30:00"));
        m_t->browser({QStringLiteral("v2ex.com"), QString(), QStringLiteral("V2EX")}, at("2026-12-26T20:30:00"));
        m_t->shutdown(at("2026-12-26T20:40:00"));
        QCOMPARE(m_out.size(), 2);
        QCOMPARE(m_out[0].site, QStringLiteral("bilibili.com"));
        QCOMPARE(m_out[0].siteKind, QStringLiteral("video"));
        QCOMPARE(m_out[0].category, QStringLiteral("视频"));
        QCOMPARE(m_out[1].site, QStringLiteral("v2ex.com"));
        QCOMPARE(m_out[1].category, QStringLiteral("论坛"));
        QCOMPARE(m_out[1].siteSrc, QStringLiteral("ext"));
    }

    void staleExtensionFallsBackToTitle()
    {
        m_t->browser({QStringLiteral("github.com"), QString(), QStringLiteral("hx/tokei")}, at("2026-12-26T20:00:00"));
        m_t->focus(win("firefox", "某帖子 - 搞七捻三 - LINUX DO — Mozilla Firefox"), {}, at("2026-12-26T20:01:00"));
        m_t->shutdown(at("2026-12-26T20:11:00"));
        QCOMPARE(m_out.size(), 1);
        QCOMPARE(m_out[0].site, QStringLiteral("linux.do"));
        QCOMPARE(m_out[0].siteSrc, QStringLiteral("title"));
    }

    void shortSpansAreDropped()
    {
        m_t->focus(win("code", "a"), {}, 1000);
        m_t->focus(win("wechat", "微信", 20), {}, 1500);
        QVERIFY(m_out.isEmpty());
    }

private:
    static qint64 totalOf(const QList<Span> &spans)
    {
        qint64 sum = 0;
        for (const Span &s : spans)
            sum += s.durationMs();
        return sum;
    }
};

QTEST_GUILESS_MAIN(TrackerTest)
#include "tst_tracker.moc"

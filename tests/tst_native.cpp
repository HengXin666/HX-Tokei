// Native messaging framing and tab message parsing (the host keeps URLs to itself)
#include "native_frame.h"
#include "test_util.h"

#include <QtTest>
#include <cstring>

using namespace tokei;
using namespace tokei::test;

class NativeTest : public QObject {
    Q_OBJECT

private slots:
    void roundTripSplitAcrossReads()
    {
        const QByteArray a = "{\"type\":\"tab\",\"host\":\"www.bilibili.com\",\"path\":\"/video/BV1\",\"title\":\"x\"}";
        const QByteArray b = "{\"type\":\"none\"}";
        const QByteArray wire = encodeNativeFrame(a) + encodeNativeFrame(b);
        QCOMPARE(wire.size(), a.size() + b.size() + 8);
        NativeFrameDecoder d;
        for (int i = 0; i < wire.size(); i += 5)
            d.feed(wire.mid(i, 5)); // pipes deliver arbitrary chunks
        const QList<QByteArray> frames = d.take();
        QCOMPARE(frames.size(), 2);
        QCOMPARE(frames[0], a);
        QCOMPARE(frames[1], b);
        QVERIFY(d.take().isEmpty());
        QVERIFY(!d.broken());
    }

    void lengthIsNativeEndian()
    {
        const QByteArray f = encodeNativeFrame("{}");
        quint32 len = 0;
        std::memcpy(&len, f.constData(), 4);
        QCOMPARE(len, 2u);
    }

    void oversizedFrameBreaks()
    {
        NativeFrameDecoder d;
        QByteArray header(4, '\0');
        const quint32 len = NativeFrameDecoder::kMaxFrame + 1;
        std::memcpy(header.data(), &len, 4);
        d.feed(header);
        QVERIFY(d.broken());
    }

    void parseTab()
    {
        const RuleSet rules = defaultRules();
        auto b = parseTabMessage("{\"type\":\"tab\",\"host\":\"live.bilibili.com\",\"path\":\"/123\",\"title\":\"直播间\"}", rules.sites());
        QVERIFY(b);
        QCOMPARE(b->site, QStringLiteral("bilibili.com"));
        QCOMPARE(b->kind, QStringLiteral("live"));
        QCOMPARE(b->title, QStringLiteral("直播间"));
        b = parseTabMessage("{\"type\":\"tab\",\"url\":\"https://www.douban.com/group/topic/1?x=1\",\"title\":\"t\"}", rules.sites());
        QCOMPARE(b->site, QStringLiteral("douban.com/group"));
        b = parseTabMessage("{\"type\":\"tab\",\"host\":\"\",\"path\":\"/\",\"title\":\"about:blank\"}", rules.sites());
        QVERIFY(b && b->site.isEmpty());
        b = parseTabMessage("{\"type\":\"none\"}", rules.sites());
        QVERIFY(b && b->site.isEmpty());
        QVERIFY(!parseTabMessage("not json", rules.sites()));
        QVERIFY(!parseTabMessage("{\"type\":\"bogus\"}", rules.sites()));
    }
};

QTEST_GUILESS_MAIN(NativeTest)
#include "tst_native.moc"

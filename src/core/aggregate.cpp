#include "aggregate.h"

#include "privacy.h"
#include "sites.h"

#include <QHash>
#include <algorithm>

namespace tokei {

TimeRange dayRange(const QDate &day, const QTimeZone &zone)
{
    return daysRange(day, day, zone);
}

TimeRange daysRange(const QDate &from, const QDate &to, const QTimeZone &zone)
{
    return {QDateTime(from, QTime(0, 0), zone).toMSecsSinceEpoch(),
            QDateTime(to.addDays(1), QTime(0, 0), zone).toMSecsSinceEpoch()};
}

QList<Span> clip(const QList<Span> &spans, const TimeRange &range)
{
    QList<Span> out;
    for (Span s : spans) {
        s.startMs = qMax(s.startMs, range.fromMs);
        s.endMs = qMin(s.endMs, range.toMs);
        if (s.endMs > s.startMs)
            out << s;
    }
    return out;
}

qint64 totalMs(const QList<Span> &spans)
{
    qint64 sum = 0;
    for (const Span &s : spans)
        sum += s.durationMs();
    return sum;
}

QList<Bucket> groupBy(const QList<Span> &spans, const std::function<QString(const Span &)> &key)
{
    QHash<QString, qint64> sums;
    for (const Span &s : spans)
        sums[key(s)] += s.durationMs();
    QList<Bucket> out;
    for (auto it = sums.begin(); it != sums.end(); ++it)
        out << Bucket{it.key(), it.key(), it.value()};
    std::sort(out.begin(), out.end(), [](const Bucket &a, const Bucket &b) {
        return a.ms != b.ms ? a.ms > b.ms : a.key < b.key;
    });
    return out;
}

QList<Bucket> perDay(const QList<Span> &spans, const QDate &from, const QDate &to, const QTimeZone &zone)
{
    QList<Bucket> out;
    for (QDate d = from; d <= to; d = d.addDays(1)) {
        const qint64 ms = totalMs(clip(spans, dayRange(d, zone)));
        static const QString week[] = {QStringLiteral("一"), QStringLiteral("二"), QStringLiteral("三"), QStringLiteral("四"),
                                       QStringLiteral("五"), QStringLiteral("六"), QStringLiteral("日")};
        const QString label = d.toString(QStringLiteral("MM-dd")) + QStringLiteral(" 周") + week[d.dayOfWeek() - 1];
        out << Bucket{d.toString(Qt::ISODate), label, ms};
    }
    return out;
}

SitesReport sitesReport(const QList<Span> &spans, const SiteTable &sites, const Privacy &privacy, int minMinutes,
                        int limit)
{
    SitesReport r;
    r.minMs = qint64(minMinutes) * 60000;
    r.limit = limit;
    QList<Span> web;
    for (const Span &s : spans) {
        if (!s.site.isEmpty())
            web << s;
    }
    const QList<Bucket> all = groupBy(web, [](const Span &s) { return s.site; });
    for (const Bucket &b : all) {
        Bucket named = b;
        named.label = privacy.displayName(b.key, sites.displayName(b.key));
        if (b.key == kBilibili)
            r.bilibili = named;
        const bool include = b.key == kBilibili || (b.ms > r.minMs && r.top.size() < limit);
        if (include)
            r.top << named;
    }
    if (r.top.size() > limit && limit > 0) {
        // bilibili displaced the last threshold entry
        for (int i = int(r.top.size()) - 1; i >= 0; --i) {
            if (r.top[i].key != kBilibili) {
                r.top.removeAt(i);
                break;
            }
        }
    }
    QList<Span> bili;
    for (const Span &s : web) {
        if (s.site == kBilibili)
            bili << s;
    }
    r.bilibiliKinds = groupBy(bili, [](const Span &s) { return s.siteKind.isEmpty() ? QStringLiteral("other") : s.siteKind; });
    for (Bucket &b : r.bilibiliKinds)
        b.label = bilibiliKindName(b.key);
    return r;
}

} // namespace tokei

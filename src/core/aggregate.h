// Day ranges in local time, clipping spans to a range and grouping durations
#pragma once

#include "types.h"

#include <QDate>
#include <QList>
#include <QTimeZone>
#include <functional>

namespace tokei {

class Privacy;
class SiteTable;

struct Bucket {
    QString key;
    QString label;
    qint64 ms = 0;
};

struct TimeRange {
    qint64 fromMs = 0;
    qint64 toMs = 0;
};

inline const QString kBilibili = QStringLiteral("bilibili.com");

TimeRange dayRange(const QDate &day, const QTimeZone &zone);
TimeRange daysRange(const QDate &from, const QDate &to, const QTimeZone &zone); // inclusive dates
QList<Span> clip(const QList<Span> &spans, const TimeRange &range);
qint64 totalMs(const QList<Span> &spans);
QList<Bucket> groupBy(const QList<Span> &spans, const std::function<QString(const Span &)> &key);
// one bucket per local day in [from, to]; spans crossing midnight are split
QList<Bucket> perDay(const QList<Span> &spans, const QDate &from, const QDate &to, const QTimeZone &zone);

struct SitesReport {
    QList<Bucket> top;        // sites above the threshold, at most n, bilibili always included when present
    Bucket bilibili;          // ms = 0 when not visited
    QList<Bucket> bilibiliKinds;
    qint64 minMs = 0;
    int limit = 0;
};
SitesReport sitesReport(const QList<Span> &spans, const SiteTable &sites, const Privacy &privacy, int minMinutes,
                        int limit);

} // namespace tokei

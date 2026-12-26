// Report builders shared by the CLI, simulate mode and the island: JSON objects and aligned text tables
#pragma once

#include "aggregate.h"

#include <QJsonArray>
#include <QJsonObject>

namespace tokei {

class Privacy;

struct Period {
    QDate from;
    QDate to;
    QTimeZone zone;
    TimeRange range() const { return daysRange(from, to, zone); }
};

QString barTable(const QList<Bucket> &rows, qint64 total, int limit = 0);

QJsonObject summaryJson(const QList<Span> &spans, const Period &p);
QString summaryText(const QList<Span> &spans, const Period &p);

// by: entry (site when known, else app), category, class, title, site, fg
QList<Bucket> topBuckets(const QList<Span> &spans, const QString &by, const Privacy &privacy, const SiteTable &sites);
QList<Bucket> aboveMinutes(QList<Bucket> rows, int minMinutes); // strictly more than
QJsonObject topJson(const QList<Bucket> &rows, const QString &by, qint64 total, int limit);

QJsonObject sitesJson(const SitesReport &r, const Period &p);
QString sitesText(const SitesReport &r, const Period &p);

QJsonObject spanJson(const Span &s, const QTimeZone &zone);
QJsonObject exportJson(const QList<Span> &spans, const Period &p);
// only category totals and allowlisted sites, under their aliases; nothing else leaves the machine
QJsonObject publicExportJson(const QList<Span> &spans, const Period &p, const Privacy &privacy,
                             const SiteTable &sites);

double aiShare(const QList<Span> &spans);
inline const QString kAiCategory = QStringLiteral("AI 协作");

} // namespace tokei

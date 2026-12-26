#include "report.h"

#include "duration.h"
#include "privacy.h"
#include "sites.h"

#include <QDateTime>

namespace tokei {

// explicit format: Qt 6.8 renders Qt::ISODate as text for datetimes carrying a QTimeZone
static QString isoLocal(qint64 ms, const QTimeZone &zone)
{
    const QDateTime d = QDateTime::fromMSecsSinceEpoch(ms, zone);
    const int off = d.offsetFromUtc() / 60;
    return d.toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss"))
        + QStringLiteral("%1%2:%3").arg(off < 0 ? QLatin1Char('-') : QLatin1Char('+'))
              .arg(qAbs(off) / 60, 2, 10, QLatin1Char('0')).arg(qAbs(off) % 60, 2, 10, QLatin1Char('0'));
}

static QString periodText(const Period &p)
{
    return p.from == p.to ? p.from.toString(Qt::ISODate)
                          : p.from.toString(Qt::ISODate) + QStringLiteral(" .. ") + p.to.toString(Qt::ISODate);
}

QString barTable(const QList<Bucket> &rows, qint64 total, int limit)
{
    const int count = limit > 0 ? qMin<int>(limit, rows.size()) : int(rows.size());
    int labelWidth = 4;
    for (int i = 0; i < count; ++i)
        labelWidth = qMax(labelWidth, qMin(28, displayWidth(rows[i].label)));
    qint64 maxMs = 1;
    for (int i = 0; i < count; ++i)
        maxMs = qMax(maxMs, rows[i].ms);
    QString out;
    for (int i = 0; i < count; ++i) {
        const Bucket &b = rows[i];
        const int bar = int((b.ms * 24 + maxMs / 2) / maxMs);
        const double pct = total > 0 ? 100.0 * double(b.ms) / double(total) : 0.0;
        out += QStringLiteral("  %1  %2  %3 %4%\n")
                   .arg(padRight(elide(b.label, 28), labelWidth))
                   .arg(formatClock(b.ms), 6)
                   .arg(padRight(QString(qMax(bar, b.ms > 0 ? 1 : 0), QChar(0x2588)), 24))
                   .arg(pct, 5, 'f', 1);
    }
    return out;
}

double aiShare(const QList<Span> &spans)
{
    const qint64 total = totalMs(spans);
    if (total <= 0)
        return 0.0;
    qint64 ai = 0;
    for (const Span &s : spans) {
        if (s.category == kAiCategory)
            ai += s.durationMs();
    }
    return double(ai) / double(total);
}

static QJsonArray bucketsJson(const QList<Bucket> &rows, int limit = 0)
{
    QJsonArray arr;
    const int count = limit > 0 ? qMin<int>(limit, rows.size()) : int(rows.size());
    for (int i = 0; i < count; ++i) {
        QJsonObject o{{QStringLiteral("name"), rows[i].label}, {QStringLiteral("ms"), rows[i].ms},
                      {QStringLiteral("minutes"), rows[i].ms / 60000}};
        if (rows[i].key != rows[i].label)
            o.insert(QStringLiteral("key"), rows[i].key);
        arr.append(o);
    }
    return arr;
}

QJsonObject summaryJson(const QList<Span> &spans, const Period &p)
{
    QJsonObject o{{QStringLiteral("from"), p.from.toString(Qt::ISODate)},
                  {QStringLiteral("to"), p.to.toString(Qt::ISODate)},
                  {QStringLiteral("totalMs"), totalMs(spans)},
                  {QStringLiteral("aiShare"), aiShare(spans)},
                  {QStringLiteral("categories"), bucketsJson(groupBy(spans, [](const Span &s) { return s.category; }))}};
    if (p.from != p.to)
        o.insert(QStringLiteral("days"), bucketsJson(perDay(spans, p.from, p.to, p.zone)));
    return o;
}

QString summaryText(const QList<Span> &spans, const Period &p)
{
    const qint64 total = totalMs(spans);
    QString out = QStringLiteral("%1  合计 %2  AI 协作占 %3%\n\n")
                      .arg(periodText(p), formatDuration(total))
                      .arg(qRound(aiShare(spans) * 100));
    out += barTable(groupBy(spans, [](const Span &s) { return s.category; }), total);
    if (p.from != p.to) {
        out += QStringLiteral("\n按天\n");
        out += barTable(perDay(spans, p.from, p.to, p.zone), total);
    }
    return out;
}

QList<Bucket> topBuckets(const QList<Span> &spans, const QString &by, const Privacy &privacy, const SiteTable &sites)
{
    std::function<QString(const Span &)> key = [](const Span &s) { return s.category; };
    if (by == QLatin1String("class"))
        key = [](const Span &s) { return s.cls; };
    else if (by == QLatin1String("title"))
        key = [](const Span &s) { return s.title; };
    else if (by == QLatin1String("fg"))
        key = [](const Span &s) { return s.fg.isEmpty() ? s.cls : s.fg; };
    else if (by == QLatin1String("site"))
        key = [](const Span &s) { return s.site; };
    else if (by == QLatin1String("entry")) // a website when the span has one, otherwise the app
        key = [](const Span &s) {
            if (s.isPrivate)
                return QStringLiteral("app:(private)");
            if (!s.site.isEmpty())
                return QStringLiteral("site:") + s.site;
            return QStringLiteral("app:") + (s.fg.isEmpty() ? s.cls : s.fg);
        };
    QList<Span> input = spans;
    if (by == QLatin1String("site"))
        input.removeIf([](const Span &s) { return s.site.isEmpty(); });
    QList<Bucket> rows = groupBy(input, key);
    if (by == QLatin1String("site")) {
        for (Bucket &b : rows)
            b.label = privacy.displayName(b.key, sites.displayName(b.key));
    } else if (by == QLatin1String("entry")) {
        for (Bucket &b : rows) {
            const QString k = b.key.mid(b.key.indexOf(QLatin1Char(':')) + 1);
            b.label = b.key.startsWith(QLatin1String("site:")) ? privacy.displayName(k, sites.displayName(k)) : k;
        }
    }
    return rows;
}

QList<Bucket> aboveMinutes(QList<Bucket> rows, int minMinutes)
{
    rows.removeIf([&](const Bucket &b) { return b.ms <= qint64(minMinutes) * 60000; });
    return rows;
}

QJsonObject topJson(const QList<Bucket> &rows, const QString &by, qint64 total, int limit)
{
    return {{QStringLiteral("by"), by}, {QStringLiteral("totalMs"), total},
            {QStringLiteral("items"), bucketsJson(rows, limit)}};
}

QJsonObject sitesJson(const SitesReport &r, const Period &p)
{
    QJsonObject bili{{QStringLiteral("ms"), r.bilibili.ms}, {QStringLiteral("minutes"), r.bilibili.ms / 60000},
                     {QStringLiteral("kinds"), bucketsJson(r.bilibiliKinds)}};
    return {{QStringLiteral("date"), periodText(p)},
            {QStringLiteral("minMinutes"), r.minMs / 60000},
            {QStringLiteral("limit"), r.limit},
            {QStringLiteral("sites"), bucketsJson(r.top)},
            {QStringLiteral("bilibili"), bili}};
}

QString sitesText(const SitesReport &r, const Period &p)
{
    qint64 total = 0;
    for (const Bucket &b : r.top)
        total += b.ms;
    QString out = QStringLiteral("%1  网站 (超过 %2 分, 前 %3)\n\n").arg(periodText(p)).arg(r.minMs / 60000).arg(r.limit);
    out += r.top.isEmpty() ? QStringLiteral("  (没有超过阈值的网站)\n") : barTable(r.top, total);
    out += QStringLiteral("\nB 站 %1\n").arg(r.bilibili.ms > 0 ? formatDuration(r.bilibili.ms) : QStringLiteral("0 分"));
    if (r.bilibili.ms > 0)
        out += barTable(r.bilibiliKinds, r.bilibili.ms);
    return out;
}

QJsonObject spanJson(const Span &s, const QTimeZone &zone)
{
    QJsonObject o{{QStringLiteral("start"), isoLocal(s.startMs, zone)}, {QStringLiteral("end"), isoLocal(s.endMs, zone)},
                  {QStringLiteral("ms"), s.durationMs()},        {QStringLiteral("category"), s.category},
                  {QStringLiteral("class"), s.cls},              {QStringLiteral("title"), s.title}};
    const QPair<const char *, const QString *> optional[] = {
        {"fg", &s.fg}, {"exe", &s.exe}, {"cmdline", &s.cmdline}, {"site", &s.site}, {"siteKind", &s.siteKind}};
    for (const auto &[key, value] : optional) {
        if (!value->isEmpty())
            o.insert(QLatin1String(key), *value);
    }
    if (s.isPrivate)
        o.insert(QStringLiteral("private"), true);
    return o;
}

QJsonObject exportJson(const QList<Span> &spans, const Period &p)
{
    QJsonArray arr;
    for (const Span &s : spans)
        arr.append(spanJson(s, p.zone));
    return {{QStringLiteral("from"), p.from.toString(Qt::ISODate)}, {QStringLiteral("to"), p.to.toString(Qt::ISODate)},
            {QStringLiteral("spans"), arr}};
}

QJsonObject publicExportJson(const QList<Span> &spans, const Period &p, const Privacy &privacy, const SiteTable &sites)
{
    QJsonObject o{{QStringLiteral("from"), p.from.toString(Qt::ISODate)},
                  {QStringLiteral("to"), p.to.toString(Qt::ISODate)},
                  {QStringLiteral("totalMs"), totalMs(spans)}};
    if (privacy.publicCategories())
        o.insert(QStringLiteral("categories"), bucketsJson(groupBy(spans, [](const Span &s) { return s.category; })));
    QList<Span> allowed = spans;
    allowed.removeIf([&](const Span &s) { return s.isPrivate || s.site.isEmpty() || !privacy.isPublicSite(s.site); });
    QList<Bucket> rows = groupBy(allowed, [](const Span &s) { return s.site; });
    QJsonArray arr;
    for (const Bucket &b : rows) {
        arr.append(QJsonObject{{QStringLiteral("name"), privacy.displayName(b.key, sites.displayName(b.key))},
                               {QStringLiteral("minutes"), b.ms / 60000}});
    }
    o.insert(QStringLiteral("sites"), arr);
    return o;
}

} // namespace tokei

#include "island_cards.h"

#include "aggregate.h"
#include "duration.h"
#include "report.h"

#include <QDateTime>
#include <QJsonObject>

namespace tokei {

QString islandSubtitle(const QList<Span> &today, int bilibiliMinMinutes)
{
    const QList<Bucket> cats = groupBy(today, [](const Span &s) { return s.category; });
    QStringList parts;
    for (int i = 0; i < qMin<int>(3, cats.size()); ++i)
        parts << cats[i].label + QLatin1Char(' ') + formatDuration(cats[i].ms);
    qint64 bili = 0;
    for (const Span &s : today) {
        if (s.site == kBilibili)
            bili += s.durationMs();
    }
    if (bili > qint64(bilibiliMinMinutes) * 60000)
        parts << QStringLiteral("B 站 ") + formatDuration(bili);
    return parts.isEmpty() ? QStringLiteral("还没有记录") : parts.join(QStringLiteral(" · "));
}

QJsonArray islandCards(const QList<Span> &today, int bilibiliMinMinutes)
{
    const qint64 total = totalMs(today);
    QJsonObject card{
        {QStringLiteral("id"), QStringLiteral("today")},
        {QStringLiteral("kind"), QStringLiteral("stat")},
        {QStringLiteral("title"), QStringLiteral("今日")},
        {QStringLiteral("value"), total > 0 ? formatDuration(total) : QStringLiteral("0 分")},
        {QStringLiteral("subtitle"), islandSubtitle(today, bilibiliMinMinutes)},
        {QStringLiteral("icon"), QStringLiteral("clock")},
        {QStringLiteral("progress"), total > 0 ? aiShare(today) : -1.0},
        {QStringLiteral("urgency"), 0},
        {QStringLiteral("openApp"), QStringLiteral("konsole --hold -e hx-tokei today")},
        {QStringLiteral("updatedAt"), QDateTime::currentMSecsSinceEpoch()},
    };
    return QJsonArray{card};
}

} // namespace tokei

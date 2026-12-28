#include "island_cards.h"

#include "aggregate.h"
#include "duration.h"
#include "report.h"

#include <QDateTime>
#include <QFileInfo>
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

// "a b" -> "\"a b\"", a literal quote tripled: QProcess::splitCommand's rules (single quotes mean nothing to it)
static QString splitQuoted(QString arg)
{
    return QLatin1Char('"') + arg.replace(QLatin1String("\""), QLatin1String("\"\"\"")) + QLatin1Char('"');
}

QString openAppCommand(const QProcessEnvironment &env, const QString &selfDir)
{
    const QString home = env.value(QStringLiteral("HOME"));
    const QString data = env.value(QStringLiteral("XDG_DATA_HOME"), home + QStringLiteral("/.local/share"));
    const QString appImage = env.value(QStringLiteral("APPIMAGE"));
    const QString appDir = env.value(QStringLiteral("APPDIR"));
    const QString fallback = home + QStringLiteral("/Apps/HX-Tokei.AppImage");
    const QStringList candidates{
        appImage,
        appDir.isEmpty() ? QString() : appDir + QStringLiteral("/AppRun"),
        selfDir + QStringLiteral("/hx-tokei"),
        QFileInfo(home + QStringLiteral("/.local/bin/hx-tokei")).canonicalFilePath(),
        data + QStringLiteral("/hx-tokei/app/AppRun"),
    };
    QString cli = fallback;
    for (const QString &c : candidates) {
        const QFileInfo fi(c);
        if (!c.isEmpty() && fi.isAbsolute() && fi.isFile() && fi.isExecutable()) {
            cli = c;
            break;
        }
    }
    return QStringLiteral("konsole --hold -e ") + splitQuoted(cli) + QStringLiteral(" today");
}

QJsonArray islandCards(const QList<Span> &today, int bilibiliMinMinutes, const QString &openApp)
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
        {QStringLiteral("openApp"), openApp},
        {QStringLiteral("updatedAt"), QDateTime::currentMSecsSinceEpoch()},
    };
    return QJsonArray{card};
}

} // namespace tokei

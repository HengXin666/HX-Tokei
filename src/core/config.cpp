#include "config.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

namespace tokei {

static QString envDir(const char *var, const QString &fallback)
{
    const QString value = qEnvironmentVariable(var);
    return value.isEmpty() ? QDir::homePath() + fallback : value;
}

Paths Paths::standard()
{
    Paths p;
    p.configDir = envDir("XDG_CONFIG_HOME", QStringLiteral("/.config")) + QStringLiteral("/hx-tokei");
    p.dataDir = envDir("XDG_DATA_HOME", QStringLiteral("/.local/share")) + QStringLiteral("/hx-tokei");
    return p;
}

QString expandHome(const QString &path)
{
    if (path == QLatin1String("~") || path.startsWith(QLatin1String("~/")))
        return QDir::homePath() + path.mid(1);
    return path;
}

QTimeZone Config::zone() const
{
    if (!timezone.isEmpty()) {
        QTimeZone tz(timezone.toUtf8());
        if (tz.isValid())
            return tz;
    }
    return QTimeZone::systemTimeZone();
}

Config Config::load(const QString &path)
{
    Config c;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return c;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    c.idleMinutes = qMax(1, o.value(QLatin1String("idleMinutes")).toInt(c.idleMinutes));
    c.flushSeconds = qMax(5, o.value(QLatin1String("flushSeconds")).toInt(c.flushSeconds));
    c.timezone = o.value(QLatin1String("timezone")).toString();
    const QJsonObject sites = o.value(QLatin1String("sites")).toObject();
    c.sitesMinMinutes = sites.value(QLatin1String("minMinutes")).toInt(c.sitesMinMinutes);
    c.sitesTop = sites.value(QLatin1String("top")).toInt(c.sitesTop);
    const QJsonObject island = o.value(QLatin1String("island")).toObject();
    c.islandMinIntervalSeconds = qMax(10, island.value(QLatin1String("minIntervalSeconds")).toInt(60));
    const QJsonObject w = o.value(QLatin1String("wakatime")).toObject();
    c.waka.enabled = w.value(QLatin1String("enabled")).toBool(false);
    c.waka.cli = w.value(QLatin1String("cli")).toString(c.waka.cli);
    c.waka.heartbeatSeconds = qBound(30, w.value(QLatin1String("heartbeatSeconds")).toInt(120), 600);
    c.waka.minSpanSeconds = w.value(QLatin1String("minSpanSeconds")).toInt(30);
    return c;
}

} // namespace tokei

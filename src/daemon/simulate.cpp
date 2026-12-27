#include "simulate.h"

#include "engine.h"
#include "sites.h"

#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

namespace tokei {

static qint64 parseTime(const QJsonValue &v)
{
    if (v.isDouble())
        return qint64(v.toDouble());
    const QDateTime dt = QDateTime::fromString(v.toString(), Qt::ISODate);
    return dt.isValid() ? dt.toMSecsSinceEpoch() : -1;
}

static bool applyEvent(Engine &engine, const QJsonObject &o, qint64 t)
{
    const QString ev = o.value(QLatin1String("ev")).toString();
    auto str = [&](const char *k) { return o.value(QLatin1String(k)).toString(); };
    if (ev == QLatin1String("focus") || ev == QLatin1String("none")) {
        WindowInfo w;
        if (ev == QLatin1String("focus"))
            w = {str("class"), str("name"), str("caption"), str("desktop"), qint64(o.value(QLatin1String("pid")).toDouble())};
        const ProcSnap proc{str("exe"), str("cmdline"), str("fg")};
        engine.onFocus(w, t, &proc);
    } else if (ev == QLatin1String("browser")) {
        BrowserState b{str("site"), str("kind"), str("title"), t};
        if (o.contains(QLatin1String("url"))) {
            QString host, urlPath;
            SiteTable::splitUrl(str("url"), &host, &urlPath);
            const SiteMatch m = engine.classifier().rules().sites().fromUrl(host, urlPath);
            b.site = m.site;
            b.kind = m.kind;
        }
        engine.onBrowser(b, t);
    } else if (ev == QLatin1String("idle")) {
        const qint64 last = o.contains(QLatin1String("last")) ? parseTime(o.value(QLatin1String("last")))
                                                              : t - qint64(engine.config().idleMinutes) * 60000;
        engine.onIdle(last, t);
    } else if (ev == QLatin1String("resume")) {
        engine.onResume(t);
    } else if (ev == QLatin1String("lock") || ev == QLatin1String("unlock")) {
        engine.onLock(ev == QLatin1String("lock"), t);
    } else if (ev == QLatin1String("sleep") || ev == QLatin1String("wake")) {
        engine.onSleep(ev == QLatin1String("sleep"), t);
    } else if (ev == QLatin1String("end")) {
        engine.tracker().shutdown(t);
    } else {
        return false;
    }
    return true;
}

SimulateResult runSimulation(Engine &engine, const QString &path)
{
    SimulateResult r;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        r.errors = 1;
        return r;
    }
    while (!f.atEnd()) {
        const QByteArray line = f.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        const QJsonObject o = QJsonDocument::fromJson(line).object();
        const qint64 t = parseTime(o.value(QLatin1String("t")));
        if (t < 0 || !applyEvent(engine, o, t)) {
            ++r.errors;
            continue;
        }
        r.lastMs = t;
        ++r.events;
    }
    engine.tracker().shutdown(r.lastMs);
    engine.flush();
    return r;
}

} // namespace tokei

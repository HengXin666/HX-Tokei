#include "commands.h"

#include "duration.h"
#include "store.h"

#include <QFileInfo>
#include <QJsonDocument>
#include <cstdio>

namespace tokei::cli {

static int fail(const QString &msg)
{
    std::fprintf(stderr, "hx-tokei: %s\n", qPrintable(msg));
    return 2;
}

void printUsage()
{
    print(QStringLiteral(
        "hx-tokei <command> [options]\n\n"
        "  today [--date D] [--json]          today's total by category\n"
        "  week [--json]                       last 7 days, per day and category\n"
        "  range --from D --to D [--json]\n"
        "  top [--by entry|category|class|title|site|fg] [--min 15] [--n 10] [--date D | --from D --to D] [--json]\n"
        "                                      entries (apps and websites) over --min minutes\n"
        "  sites [--date D] [--min 15] [--n 10] [--json]   sites above the threshold, B 站 split by page kind\n"
        "  now [--json]                        the open span (asks hx-tokeid)\n"
        "  export --json | --public [--from D --to D]\n"
        "  reclassify                          re-apply rules.json and privacy.json to history\n"
        "  doctor                              check KWin script, daemon, extension host, WakaTime\n"
        "  native-host                         Firefox native messaging host (started by Firefox)\n"
        "  --self-test                         bundled rules, a scratch database, the daemon binary (installer gate)\n\n"
        "common: --db PATH  --config DIR  --tz Asia/Shanghai  --now ISO  --no-daemon\n"));
}

int cmdSummary(const Context &c)
{
    Options opt = c.opt;
    Context ctx = c;
    if (opt.command == QLatin1String("week")) {
        ctx.opt.values.insert(QStringLiteral("from"), c.today().addDays(-6).toString(Qt::ISODate));
        ctx.opt.values.insert(QStringLiteral("to"), c.today().toString(Qt::ISODate));
    } else if (opt.command == QLatin1String("range") && opt.value(QStringLiteral("from")).isEmpty()) {
        return fail(QStringLiteral("range needs --from"));
    }
    QString error;
    const auto p = ctx.period(&error);
    if (!p)
        return fail(error);
    const QList<Span> spans = ctx.load(*p, &error);
    if (!error.isEmpty())
        return fail(error);
    if (opt.has(QStringLiteral("json")))
        printJson(summaryJson(spans, *p));
    else
        print(summaryText(spans, *p));
    return 0;
}

int cmdTop(const Context &c)
{
    QString error;
    const auto p = c.period(&error);
    if (!p)
        return fail(error);
    const QList<Span> spans = c.load(*p, &error);
    if (!error.isEmpty())
        return fail(error);
    const QString by = c.opt.value(QStringLiteral("by"), QStringLiteral("entry"));
    static const QStringList kBy{QStringLiteral("entry"), QStringLiteral("category"), QStringLiteral("class"), QStringLiteral("title"),
                                 QStringLiteral("site"), QStringLiteral("fg")};
    if (!kBy.contains(by))
        return fail(QStringLiteral("--by must be one of ") + kBy.join(QLatin1Char('|')));
    const int n = c.opt.value(QStringLiteral("n"), QStringLiteral("10")).toInt();
    const int min = c.opt.value(QStringLiteral("min"), QString::number(c.cfg.sitesMinMinutes)).toInt();
    const QList<Bucket> rows =
        aboveMinutes(topBuckets(spans, by, c.classifier.privacy(), c.classifier.rules().sites()), min);
    const qint64 total = totalMs(spans);
    if (c.opt.has(QStringLiteral("json")))
        printJson(topJson(rows, by, total, n));
    else
        print(QStringLiteral("top %1 (超过 %2 分)  合计 %3\n\n").arg(by).arg(min).arg(formatDuration(total)) + barTable(rows, total, n));
    return 0;
}

int cmdSites(const Context &c)
{
    QString error;
    const auto p = c.period(&error);
    if (!p)
        return fail(error);
    const QList<Span> spans = c.load(*p, &error);
    if (!error.isEmpty())
        return fail(error);
    const int min = c.opt.value(QStringLiteral("min"), QString::number(c.cfg.sitesMinMinutes)).toInt();
    const int n = c.opt.value(QStringLiteral("n"), QString::number(c.cfg.sitesTop)).toInt();
    const SitesReport r = sitesReport(spans, c.classifier.rules().sites(), c.classifier.privacy(), min, n);
    if (c.opt.has(QStringLiteral("json")))
        printJson(sitesJson(r, *p));
    else
        print(sitesText(r, *p));
    return 0;
}

int cmdNow(const Context &c)
{
    QString reply;
    if (!c.daemonCall(QStringLiteral("Current"), &reply))
        return fail(QStringLiteral("hx-tokeid is not running (systemctl --user status hx-tokeid)"));
    const QJsonObject o = QJsonDocument::fromJson(reply.toUtf8()).object();
    if (c.opt.has(QStringLiteral("json"))) {
        printJson(o);
        return 0;
    }
    if (!o.contains(QLatin1String("span"))) {
        print(o.value(QLatin1String("locked")).toBool() ? QStringLiteral("锁屏中\n")
              : o.value(QLatin1String("idle")).toBool() ? QStringLiteral("空闲中\n")
                                                        : QStringLiteral("没有打开的时间段\n"));
        return 0;
    }
    const QJsonObject s = o.value(QLatin1String("span")).toObject();
    const QString what = s.value(QLatin1String("fg")).toString().isEmpty() ? s.value(QLatin1String("class")).toString()
                                                                           : s.value(QLatin1String("fg")).toString();
    print(QStringLiteral("%1  %2  %3  %4\n")
              .arg(s.value(QLatin1String("category")).toString(), formatDuration(qint64(s.value(QLatin1String("ms")).toDouble())),
                   what, elide(s.value(QLatin1String("title")).toString(), 60)));
    return 0;
}

int cmdExport(const Context &c)
{
    QString error;
    const auto p = c.period(&error);
    if (!p)
        return fail(error);
    const QList<Span> spans = c.load(*p, &error);
    if (!error.isEmpty())
        return fail(error);
    if (c.opt.has(QStringLiteral("public")))
        printJson(publicExportJson(spans, *p, c.classifier.privacy(), c.classifier.rules().sites()));
    else
        printJson(exportJson(spans, *p));
    return 0;
}

int cmdReclassify(const Context &c)
{
    if (!QFileInfo::exists(c.dbPath))
        return fail(c.dbPath + QStringLiteral(": no database yet"));
    c.daemonCall(QStringLiteral("Flush"));
    Store store;
    if (!store.open(c.dbPath))
        return fail(store.error());
    QList<Span> all = store.query(0, std::numeric_limits<qint64>::max());
    QList<Span> changed;
    QList<qint64> dropped;
    for (Span s : all) {
        const Span before = s;
        if (!c.classifier.reclassify(s)) {
            dropped << s.id;
            continue;
        }
        if (s.category != before.category || s.site != before.site || s.siteKind != before.siteKind
            || s.isPrivate != before.isPrivate)
            changed << s;
    }
    if (!store.update(changed) || !store.remove(dropped))
        return fail(store.error());
    c.daemonCall(QStringLiteral("Reload"));
    print(QStringLiteral("reclassify: %1 spans, %2 changed, %3 removed by privacy\n")
              .arg(all.size()).arg(changed.size()).arg(dropped.size()));
    return 0;
}

} // namespace tokei::cli

#include "context.h"

#include "store.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDateTime>
#include <QFileInfo>
#include <QJsonDocument>
#include <cstdio>

namespace tokei::cli {

static const QStringList kValueOptions{QStringLiteral("db"),  QStringLiteral("config"), QStringLiteral("date"),
                                       QStringLiteral("from"), QStringLiteral("to"),    QStringLiteral("by"),
                                       QStringLiteral("n"),    QStringLiteral("min"),   QStringLiteral("now"),
                                       QStringLiteral("tz")};

std::optional<Options> parseOptions(const QStringList &args, QString *error)
{
    Options o;
    for (int i = 0; i < args.size(); ++i) {
        const QString &a = args[i];
        if (!a.startsWith(QLatin1String("--"))) {
            if (o.command.isEmpty())
                o.command = a;
            else
                o.positional << a;
            continue;
        }
        QString key = a.mid(2);
        QString value;
        const int eq = int(key.indexOf(QLatin1Char('=')));
        if (eq > 0) {
            value = key.mid(eq + 1);
            key.truncate(eq);
        }
        if (kValueOptions.contains(key)) {
            if (eq < 0) {
                if (i + 1 >= args.size()) {
                    *error = QStringLiteral("--%1 needs a value").arg(key);
                    return std::nullopt;
                }
                value = args[++i];
            }
            o.values.insert(key, value);
        } else {
            o.flags.insert(key);
        }
    }
    return o;
}

Context Context::make(const Options &opt)
{
    Context c;
    c.opt = opt;
    c.paths = Paths::standard();
    if (!opt.value(QStringLiteral("config")).isEmpty())
        c.paths.configDir = opt.value(QStringLiteral("config"));
    c.cfg = Config::load(c.paths.config());
    if (!opt.value(QStringLiteral("tz")).isEmpty())
        c.cfg.timezone = opt.value(QStringLiteral("tz"));
    c.classifier = Classifier(RuleSet::load(c.paths.userRules(), RuleSet::defaultRulesPath()),
                              Privacy::load(c.paths.privacy()));
    const QDateTime now = QDateTime::fromString(opt.value(QStringLiteral("now")), Qt::ISODate);
    c.nowMs = now.isValid() ? now.toMSecsSinceEpoch() : QDateTime::currentMSecsSinceEpoch();
    c.dbPath = opt.value(QStringLiteral("db"), c.paths.db());
    return c;
}

QDate Context::today() const
{
    return QDateTime::fromMSecsSinceEpoch(nowMs, cfg.zone()).date();
}

std::optional<Period> Context::period(QString *error) const
{
    auto date = [&](const QString &key, QDate fallback) -> std::optional<QDate> {
        const QString v = opt.value(key);
        if (v.isEmpty())
            return fallback;
        if (v == QLatin1String("today"))
            return today();
        if (v == QLatin1String("yesterday"))
            return today().addDays(-1);
        const QDate d = QDate::fromString(v, Qt::ISODate);
        if (!d.isValid()) {
            *error = QStringLiteral("bad date for --%1: %2 (YYYY-MM-DD)").arg(key, v);
            return std::nullopt;
        }
        return d;
    };
    const auto single = date(QStringLiteral("date"), today());
    if (!single)
        return std::nullopt;
    const auto from = date(QStringLiteral("from"), *single);
    const auto to = date(QStringLiteral("to"), opt.value(QStringLiteral("from")).isEmpty() ? *single : today());
    if (!from || !to)
        return std::nullopt;
    if (*from > *to) {
        *error = QStringLiteral("--from is after --to");
        return std::nullopt;
    }
    return Period{*from, *to, cfg.zone()};
}

bool Context::daemonCall(const QString &method, QString *reply) const
{
    if (opt.has(QStringLiteral("no-daemon")) || !opt.value(QStringLiteral("db")).isEmpty())
        return false;
    QDBusInterface iface(QStringLiteral("org.hx.Tokei1"), QStringLiteral("/org/hx/Tokei1"),
                         QStringLiteral("org.hx.Tokei1"), QDBusConnection::sessionBus());
    if (!iface.isValid())
        return false;
    iface.setTimeout(1500);
    const QDBusMessage m = iface.call(method);
    if (m.type() != QDBusMessage::ReplyMessage)
        return false;
    if (reply && !m.arguments().isEmpty())
        *reply = m.arguments().first().toString();
    return true;
}

static Span spanFromJson(const QJsonObject &o)
{
    Span s;
    s.startMs = QDateTime::fromString(o.value(QLatin1String("start")).toString(), Qt::ISODate).toMSecsSinceEpoch();
    s.endMs = QDateTime::fromString(o.value(QLatin1String("end")).toString(), Qt::ISODate).toMSecsSinceEpoch();
    s.category = o.value(QLatin1String("category")).toString();
    s.cls = o.value(QLatin1String("class")).toString();
    s.title = o.value(QLatin1String("title")).toString();
    s.fg = o.value(QLatin1String("fg")).toString();
    s.site = o.value(QLatin1String("site")).toString();
    s.siteKind = o.value(QLatin1String("siteKind")).toString();
    s.isPrivate = o.value(QLatin1String("private")).toBool();
    return s;
}

QList<Span> Context::load(const Period &p, QString *error) const
{
    const TimeRange range = p.range();
    const bool live = range.fromMs <= nowMs && nowMs < range.toMs && daemonCall(QStringLiteral("Flush"));
    QList<Span> spans;
    if (QFileInfo::exists(dbPath)) {
        Store store;
        if (!store.open(dbPath)) {
            *error = store.error();
            return {};
        }
        spans = store.query(range.fromMs, range.toMs);
    }
    QString cur;
    if (live && daemonCall(QStringLiteral("Current"), &cur)) {
        const QJsonObject o = QJsonDocument::fromJson(cur.toUtf8()).object();
        if (o.contains(QLatin1String("span")))
            spans << spanFromJson(o.value(QLatin1String("span")).toObject());
    }
    return clip(spans, range);
}

void print(const QString &text)
{
    std::fputs(text.toUtf8().constData(), stdout);
}

void printJson(const QJsonObject &o)
{
    std::fputs(QJsonDocument(o).toJson(QJsonDocument::Indented).constData(), stdout);
}

} // namespace tokei::cli

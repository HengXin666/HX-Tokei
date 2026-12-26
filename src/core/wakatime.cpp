#include "wakatime.h"

#include "rules.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace tokei {

QString wakaCategory(const Span &span, const RuleSet &rules)
{
    if (span.isPrivate || rules.isWakaSkipped(span))
        return {};
    if (span.category == QStringLiteral("AI 协作"))
        return QStringLiteral("ai coding");
    if (span.category == QStringLiteral("编码"))
        return QStringLiteral("coding");
    if (span.category == QStringLiteral("文档"))
        return QStringLiteral("writing docs");
    if (span.category == QStringLiteral("浏览") || span.category == QStringLiteral("论坛")) {
        const SiteRule *r = rules.sites().rule(span.site);
        if (r && r->dev)
            return QStringLiteral("researching");
    }
    return {};
}

QString wakaEntity(const Span &span, const RuleSet &rules)
{
    if (!span.fg.isEmpty() && rules.isTerminal(span))
        return span.fg;
    if (!span.site.isEmpty())
        return span.site;
    if (!span.desktop.isEmpty())
        return span.desktop;
    return span.cls.isEmpty() ? QStringLiteral("unknown") : span.cls;
}

QList<Heartbeat> planHeartbeats(const Span &span, const RuleSet &rules, const WakaConfig &cfg)
{
    QList<Heartbeat> out;
    const QString category = wakaCategory(span, rules);
    if (category.isEmpty() || span.durationMs() < qint64(cfg.minSpanSeconds) * 1000)
        return out;
    const QString entity = wakaEntity(span, rules);
    const qint64 step = qint64(qMax(30, cfg.heartbeatSeconds)) * 1000;
    for (qint64 t = span.startMs; t < span.endMs; t += step)
        out << Heartbeat{entity, category, double(t) / 1000.0};
    out << Heartbeat{entity, category, double(span.endMs) / 1000.0};
    return out;
}

QStringList wakaArgs(const QList<Heartbeat> &beats)
{
    if (beats.isEmpty())
        return {};
    const Heartbeat &h = beats.first();
    QStringList args{QStringLiteral("--entity"), h.entity, QStringLiteral("--entity-type"), QStringLiteral("app"),
                     QStringLiteral("--category"), h.category, QStringLiteral("--plugin"), kWakaPlugin,
                     QStringLiteral("--time"), QString::number(h.time, 'f', 3)};
    if (beats.size() > 1)
        args << QStringLiteral("--extra-heartbeats");
    return args;
}

QByteArray wakaExtraJson(const QList<Heartbeat> &beats)
{
    QJsonArray arr;
    for (int i = 1; i < beats.size(); ++i) {
        arr.append(QJsonObject{{QStringLiteral("entity"), beats[i].entity},
                               {QStringLiteral("type"), QStringLiteral("app")},
                               {QStringLiteral("category"), beats[i].category},
                               {QStringLiteral("time"), beats[i].time},
                               {QStringLiteral("is_write"), false}});
    }
    return QJsonDocument(arr).toJson(QJsonDocument::Compact) + '\n';
}

WakaStatus wakaStatus(const WakaConfig &cfg)
{
    WakaStatus st;
    const QString cli = expandHome(cfg.cli);
    if (QFileInfo(cli).isExecutable())
        st.cli = cli;
    const QString home = qEnvironmentVariable("WAKATIME_HOME", QDir::homePath());
    st.configFile = expandHome(home) + QStringLiteral("/.wakatime.cfg");
    QFile f(st.configFile);
    st.configExists = f.exists();
    if (f.open(QIODevice::ReadOnly)) {
        static const QRegularExpression key(QStringLiteral("^\\s*(api_key|api_key_vault_cmd)\\s*=\\s*\\S+"),
                                            QRegularExpression::MultilineOption);
        st.hasApiKey = key.match(QString::fromUtf8(f.readAll())).hasMatch();
    }
    st.envKey = !qEnvironmentVariableIsEmpty("WAKATIME_API_KEY");
    return st;
}

bool wakaUsable(const WakaStatus &st, QString *why)
{
    QString w;
    if (st.cli.isEmpty())
        w = QStringLiteral("wakatime-cli not found");
    else if (!st.envKey && !st.configExists)
        w = st.configFile + QStringLiteral(" missing");
    else if (!st.envKey && !st.hasApiKey)
        w = st.configFile + QStringLiteral(" has no api_key");
    if (why)
        *why = w;
    return w.isEmpty();
}

} // namespace tokei

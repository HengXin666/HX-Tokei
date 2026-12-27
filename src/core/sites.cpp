#include "sites.h"

#include <QHash>
#include <QJsonObject>

namespace tokei {

static QRegularExpression optionalRe(const QJsonObject &o, const char *key)
{
    const QString pattern = o.value(QLatin1String(key)).toString();
    if (pattern.isEmpty())
        return {};
    QRegularExpression re(pattern, QRegularExpression::UseUnicodePropertiesOption);
    return re.isValid() ? re : QRegularExpression();
}

void SiteTable::append(const QJsonArray &rules)
{
    for (const QJsonValue &v : rules) {
        const QJsonObject o = v.toObject();
        SiteRule r;
        r.key = o.value(QLatin1String("key")).toString();
        r.name = o.value(QLatin1String("name")).toString();
        r.category = o.value(QLatin1String("category")).toString();
        for (const QJsonValue &d : o.value(QLatin1String("domains")).toArray())
            r.domains << d.toString().toLower();
        if (r.key.isEmpty() && r.domains.size() == 1 && !o.contains(QLatin1String("domainRe")))
            r.key = r.domains.first();
        r.domainRe = optionalRe(o, "domainRe");
        r.pathPrefix = o.value(QLatin1String("pathPrefix")).toString();
        r.titleRe = optionalRe(o, "titleRe");
        r.kinds = o.value(QLatin1String("kinds")).toString();
        r.dev = o.value(QLatin1String("dev")).toBool(false);
        if (r.domains.isEmpty() && r.domainRe.pattern().isEmpty() && r.titleRe.pattern().isEmpty())
            continue;
        m_rules << r;
    }
}

QString SiteTable::normalizeHost(const QString &host)
{
    QString h = host.trimmed().toLower();
    const int colon = h.lastIndexOf(QLatin1Char(':'));
    if (colon > 0 && !h.contains(QLatin1Char(']')))
        h.truncate(colon);
    if (h.endsWith(QLatin1Char('.')))
        h.chop(1);
    for (const char *prefix : {"www.", "m."}) {
        if (h.startsWith(QLatin1String(prefix)) && h.count(QLatin1Char('.')) >= 2)
            return h.mid(int(qstrlen(prefix)));
    }
    return h;
}

void SiteTable::splitUrl(const QString &url, QString *host, QString *path)
{
    QString rest = url;
    const int scheme = rest.indexOf(QLatin1String("://"));
    if (scheme >= 0)
        rest = rest.mid(scheme + 3);
    const int cut = rest.indexOf(QRegularExpression(QStringLiteral("[/?#]")));
    QString h = cut < 0 ? rest : rest.left(cut);
    QString p = cut < 0 ? QString() : rest.mid(cut);
    const int at = h.lastIndexOf(QLatin1Char('@'));
    if (at >= 0)
        h = h.mid(at + 1);
    const int q = p.indexOf(QRegularExpression(QStringLiteral("[?#]")));
    if (q >= 0)
        p.truncate(q);
    if (host)
        *host = h;
    if (path)
        *path = p.isEmpty() ? QStringLiteral("/") : p;
}

bool SiteTable::hostMatches(const SiteRule &r, const QString &host) const
{
    for (const QString &d : r.domains) {
        if (host == d || host.endsWith(QLatin1Char('.') + d))
            return true;
    }
    return !r.domainRe.pattern().isEmpty() && r.domainRe.match(host).hasMatch();
}

SiteMatch SiteTable::fromUrl(const QString &rawHost, const QString &path) const
{
    const QString host = normalizeHost(rawHost);
    if (host.isEmpty())
        return {};
    for (const SiteRule &r : m_rules) {
        if (!hostMatches(r, host))
            continue;
        if (!r.pathPrefix.isEmpty() && !path.startsWith(r.pathPrefix))
            continue;
        SiteMatch m{r.key.isEmpty() ? host : r.key, QString(), &r};
        if (r.kinds == QLatin1String("bilibili"))
            m.kind = bilibiliKind(host, path);
        return m;
    }
    return {host, QString(), nullptr};
}

SiteMatch SiteTable::fromTitle(const QString &title) const
{
    for (const SiteRule &r : m_rules) {
        if (r.key.isEmpty() || r.titleRe.pattern().isEmpty() || !r.titleRe.match(title).hasMatch())
            continue;
        SiteMatch m{r.key, QString(), &r};
        if (r.kinds == QLatin1String("bilibili"))
            m.kind = bilibiliKindFromTitle(title);
        return m;
    }
    return {};
}

const SiteRule *SiteTable::rule(const QString &site) const
{
    if (site.isEmpty())
        return nullptr;
    for (const SiteRule &r : m_rules) {
        if (r.key == site)
            return &r;
    }
    const int slash = site.indexOf(QLatin1Char('/'));
    const SiteMatch m = fromUrl(slash < 0 ? site : site.left(slash), slash < 0 ? QStringLiteral("/") : site.mid(slash));
    return m.rule;
}

QString SiteTable::displayName(const QString &site) const
{
    const SiteRule *r = rule(site);
    return r && !r->name.isEmpty() && !r->key.isEmpty() ? r->name : site;
}

QString bilibiliKind(const QString &rawHost, const QString &path)
{
    const QString host = SiteTable::normalizeHost(rawHost);
    if (host.startsWith(QLatin1String("live.")))
        return QStringLiteral("live");
    if (host.startsWith(QLatin1String("t.")) || path.startsWith(QLatin1String("/opus/")))
        return QStringLiteral("dynamic");
    if (host.startsWith(QLatin1String("search.")))
        return QStringLiteral("search");
    if (host.startsWith(QLatin1String("space.")))
        return QStringLiteral("space");
    if (path.startsWith(QLatin1String("/video/")) || path.startsWith(QLatin1String("/bangumi/play/"))
        || path.startsWith(QLatin1String("/list/")) || path.startsWith(QLatin1String("/festival/")))
        return QStringLiteral("video");
    if (host != QLatin1String("bilibili.com"))
        return QStringLiteral("other");
    if (path == QLatin1String("/") || path.isEmpty() || path.startsWith(QLatin1String("/v/popular"))
        || path.startsWith(QLatin1String("/c/")) || path.startsWith(QLatin1String("/anime")))
        return QStringLiteral("home");
    return QStringLiteral("other");
}

QString bilibiliKindFromTitle(const QString &title)
{
    if (title.contains(QStringLiteral("直播")))
        return QStringLiteral("live");
    if (title.contains(QStringLiteral("动态")))
        return QStringLiteral("dynamic");
    if (title.contains(QStringLiteral("搜索")))
        return QStringLiteral("search");
    if (title.contains(QStringLiteral("个人空间")))
        return QStringLiteral("space");
    if (title.contains(QStringLiteral("干杯")))
        return QStringLiteral("home");
    if (title.contains(QStringLiteral("_哔哩哔哩_bilibili")) || title.contains(QStringLiteral("_bilibili_哔哩哔哩")))
        return QStringLiteral("video");
    return QStringLiteral("other");
}

QString bilibiliKindName(const QString &kind)
{
    static const QHash<QString, QString> names{
        {QStringLiteral("video"), QStringLiteral("视频")},   {QStringLiteral("live"), QStringLiteral("直播")},
        {QStringLiteral("dynamic"), QStringLiteral("动态")}, {QStringLiteral("search"), QStringLiteral("搜索")},
        {QStringLiteral("home"), QStringLiteral("首页")},    {QStringLiteral("space"), QStringLiteral("空间")},
    };
    return names.value(kind, QStringLiteral("其他"));
}

} // namespace tokei

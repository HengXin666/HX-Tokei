#include "privacy.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

namespace tokei {

static QStringList stringList(const QJsonValue &v)
{
    QStringList out;
    for (const QJsonValue &x : v.toArray())
        out << x.toString().trimmed().toLower();
    out.removeAll(QString());
    return out;
}

static QList<QRegularExpression> regexList(const QJsonValue &v)
{
    QList<QRegularExpression> out;
    for (const QJsonValue &x : v.toArray()) {
        QRegularExpression re(x.toString(), QRegularExpression::CaseInsensitiveOption);
        if (re.isValid() && !re.pattern().isEmpty())
            out << re;
    }
    return out;
}

Privacy Privacy::load(const QString &path)
{
    Privacy p;
    QFile f(path);
    if (f.open(QIODevice::ReadOnly))
        p.fromJson(QJsonDocument::fromJson(f.readAll()).object());
    return p;
}

void Privacy::fromJson(const QJsonObject &o)
{
    const QJsonObject bl = o.value(QLatin1String("blacklist")).toObject();
    m_mode = bl.value(QLatin1String("mode")).toString() == QLatin1String("drop") ? Mode::Drop : Mode::Private;
    m_domains = stringList(bl.value(QLatin1String("domains")));
    m_classes = regexList(bl.value(QLatin1String("classes")));
    m_titles = regexList(bl.value(QLatin1String("titles")));
    const QJsonObject aliases = o.value(QLatin1String("aliases")).toObject();
    for (auto it = aliases.begin(); it != aliases.end(); ++it) {
        const QJsonObject a = it.value().toObject();
        m_aliases.insert(it.key().toLower(), {a.value(QLatin1String("name")).toString(),
                                              a.value(QLatin1String("category")).toString()});
    }
    const QJsonObject pub = o.value(QLatin1String("public")).toObject();
    m_publicSites = stringList(pub.value(QLatin1String("sites")));
    m_publicCategories = pub.value(QLatin1String("categories")).toBool(true);
}

bool Privacy::domainIn(const QStringList &list, const QString &site)
{
    const QString host = site.section(QLatin1Char('/'), 0, 0).toLower();
    for (const QString &d : list) {
        if (site == d || host == d || host.endsWith(QLatin1Char('.') + d))
            return true;
    }
    return false;
}

bool Privacy::blacklisted(const Span &span) const
{
    if (!span.site.isEmpty() && domainIn(m_domains, span.site))
        return true;
    for (const QRegularExpression &re : m_classes) {
        if (re.match(span.cls).hasMatch() || re.match(span.name).hasMatch() || re.match(span.desktop).hasMatch())
            return true;
    }
    for (const QRegularExpression &re : m_titles) {
        if (re.match(span.title).hasMatch())
            return true;
    }
    return false;
}

bool Privacy::apply(Span &span) const
{
    if (!span.site.isEmpty()) {
        const QString cat = aliasCategory(span.site);
        if (!cat.isEmpty())
            span.category = cat;
    }
    if (!blacklisted(span))
        return true;
    if (m_mode == Mode::Drop)
        return false;
    span.cls = QStringLiteral("隐私");
    span.title = QStringLiteral("隐私");
    span.name.clear();
    span.desktop.clear();
    span.exe.clear();
    span.cmdline.clear();
    span.fg.clear();
    span.site.clear();
    span.siteKind.clear();
    span.siteSrc.clear();
    span.pid = 0;
    span.isPrivate = true;
    return true;
}

QString Privacy::displayName(const QString &site, const QString &fallback) const
{
    const auto it = m_aliases.constFind(site.toLower());
    return it != m_aliases.cend() && !it->name.isEmpty() ? it->name : fallback;
}

QString Privacy::aliasCategory(const QString &site) const
{
    return m_aliases.value(site.toLower()).category;
}

bool Privacy::isPublicSite(const QString &site) const
{
    return m_publicSites.contains(site.toLower());
}

} // namespace tokei

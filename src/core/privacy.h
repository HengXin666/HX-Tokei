// ~/.config/hx-tokei/privacy.json: blacklist applied before a span is stored, aliases and the public allowlist
#pragma once

#include "types.h"

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QRegularExpression>
#include <QStringList>

namespace tokei {

struct Alias {
    QString name;
    QString category;
};

class Privacy {
public:
    enum class Mode { Private, Drop };

    static Privacy load(const QString &path);
    void fromJson(const QJsonObject &o);

    bool blacklisted(const Span &span) const;
    // false when the span must not be stored at all; private spans keep only times and category
    bool apply(Span &span) const;

    QString displayName(const QString &site, const QString &fallback) const;
    QString aliasCategory(const QString &site) const;
    bool isPublicSite(const QString &site) const;
    bool publicCategories() const { return m_publicCategories; }
    QStringList publicSites() const { return m_publicSites; }
    Mode mode() const { return m_mode; }

private:
    static bool domainIn(const QStringList &list, const QString &site);
    Mode m_mode = Mode::Private;
    QStringList m_domains;
    QList<QRegularExpression> m_classes;
    QList<QRegularExpression> m_titles;
    QHash<QString, Alias> m_aliases;
    QStringList m_publicSites;
    bool m_publicCategories = true;
};

} // namespace tokei

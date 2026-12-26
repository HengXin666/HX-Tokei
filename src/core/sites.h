// Site keys from host + path (extension) or from window titles (fallback), plus bilibili page kinds
#pragma once

#include <QJsonArray>
#include <QList>
#include <QRegularExpression>
#include <QString>

namespace tokei {

struct SiteRule {
    QString key;          // stored site key; empty = use the host itself (bbs.* style rules)
    QString name;         // display name
    QString category;     // empty = let window rules decide
    QStringList domains;  // suffix match on the normalized host
    QRegularExpression domainRe;
    QString pathPrefix;   // e.g. /group for douban.com/group
    QRegularExpression titleRe; // fallback when the extension is absent
    QString kinds;        // "bilibili" enables page kinds
    bool dev = false;     // counts as researching for WakaTime
};

struct SiteMatch {
    QString site;
    QString kind;
    const SiteRule *rule = nullptr;
    bool valid() const { return !site.isEmpty(); }
};

class SiteTable {
public:
    void append(const QJsonArray &rules); // earlier entries win
    SiteMatch fromUrl(const QString &host, const QString &path) const;
    SiteMatch fromTitle(const QString &title) const;
    const SiteRule *rule(const QString &site) const;
    QString displayName(const QString &site) const;
    int size() const { return int(m_rules.size()); }

    static QString normalizeHost(const QString &host);
    static void splitUrl(const QString &url, QString *host, QString *path);

private:
    bool hostMatches(const SiteRule &r, const QString &host) const;
    QList<SiteRule> m_rules;
};

QString bilibiliKind(const QString &host, const QString &path); // video, live, dynamic, search, home, space, other
QString bilibiliKindFromTitle(const QString &title);
QString bilibiliKindName(const QString &kind); // 视频, 直播

} // namespace tokei

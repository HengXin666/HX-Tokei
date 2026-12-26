#include "classifier.h"

#include <QRegularExpression>

namespace tokei {

QString Classifier::stripBrowserSuffix(const QString &caption)
{
    static const QRegularExpression suffix(
        QStringLiteral("\\s+[—–-]\\s+(Mozilla Firefox|Firefox[^—–-]*|Google Chrome|Chromium|Microsoft ?Edge|"
                       "Zen Browser|Brave|LibreWolf|Floorp)(\\s+(Private Browsing|隐私浏览|隐身模式))?\\s*$"));
    QString out = caption;
    out.remove(suffix);
    return out.trimmed();
}

bool Classifier::extMatches(const BrowserState &ext, const QString &caption) const
{
    if (ext.site.isEmpty())
        return false;
    if (ext.title.isEmpty())
        return true;
    const QString page = stripBrowserSuffix(caption);
    const QString a = ext.title.left(30).trimmed();
    const QString b = page.left(30).trimmed();
    return !b.isEmpty() && (page.startsWith(a) || ext.title.startsWith(b));
}

void Classifier::siteFromTitle(Span &span) const
{
    const SiteMatch m = m_rules.sites().fromTitle(stripBrowserSuffix(span.title));
    span.site = m.site;
    span.siteKind = m.kind;
    span.siteSrc = m.valid() ? QStringLiteral("title") : QString();
}

bool Classifier::classify(Span &span, const BrowserState *ext) const
{
    span.site.clear();
    span.siteKind.clear();
    span.siteSrc.clear();
    if (m_rules.isBrowser(span)) {
        if (ext && extMatches(*ext, span.title)) {
            span.site = ext->site;
            span.siteKind = ext->kind;
            span.siteSrc = QStringLiteral("ext");
        } else {
            siteFromTitle(span);
        }
    }
    span.category = m_rules.classify(span);
    return m_privacy.apply(span);
}

bool Classifier::reclassify(Span &span) const
{
    if (span.isPrivate)
        return true;
    if (span.siteSrc != QLatin1String("ext")) {
        span.site.clear();
        span.siteKind.clear();
        span.siteSrc.clear();
        if (m_rules.isBrowser(span))
            siteFromTitle(span);
    }
    span.category = m_rules.classify(span);
    return m_privacy.apply(span);
}

} // namespace tokei

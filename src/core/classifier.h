// Fills site, category and privacy for a span from the rules, the browser extension state and privacy.json
#pragma once

#include "privacy.h"
#include "rules.h"
#include "types.h"

namespace tokei {

class Classifier {
public:
    Classifier() = default;
    Classifier(RuleSet rules, Privacy privacy) : m_rules(std::move(rules)), m_privacy(std::move(privacy)) {}

    // false = drop the span (privacy blacklist in drop mode)
    bool classify(Span &span, const BrowserState *ext) const;
    // history pass: keeps sites the extension reported, redoes title sites and categories
    bool reclassify(Span &span) const;

    bool extMatches(const BrowserState &ext, const QString &caption) const;
    static QString stripBrowserSuffix(const QString &caption);

    const RuleSet &rules() const { return m_rules; }
    const Privacy &privacy() const { return m_privacy; }

private:
    void siteFromTitle(Span &span) const;
    RuleSet m_rules;
    Privacy m_privacy;
};

} // namespace tokei

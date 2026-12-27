// Window rules: class / title / command / site regexes mapped to a category, first match wins
#pragma once

#include "sites.h"
#include "types.h"

#include <QJsonObject>
#include <QList>
#include <QRegularExpression>
#include <QStringList>

namespace tokei {

struct Rule {
    QString category;
    QRegularExpression cls;   // matched against resourceClass, resourceName and desktopFileName
    QRegularExpression title;
    QRegularExpression cmd;   // matched against the foreground label and command line
    QRegularExpression site;  // matched against the site key
    bool user = false;
};

class RuleSet {
public:
    // user file first, then the shipped default; a missing user file is fine
    static RuleSet load(const QString &userPath, const QString &defaultPath);
    static QString defaultRulesPath();

    void append(const QJsonObject &doc, bool user);
    QString classify(const Span &span) const;
    bool isTerminal(const Span &span) const;
    bool isBrowser(const Span &span) const;
    bool isWakaSkipped(const Span &span) const; // editors whose own WakaTime plugin already reports

    const SiteTable &sites() const { return m_sites; }
    const QStringList &categories() const { return m_categories; }
    int size() const { return int(m_rules.size()); }
    QStringList errors() const { return m_errors; }

private:
    bool matches(const Rule &r, const Span &span) const;
    bool classMatches(const QRegularExpression &re, const Span &span) const;
    QRegularExpression compile(const QJsonObject &o, const char *key);

    QList<Rule> m_rules;
    SiteTable m_sites;
    QStringList m_categories;
    QRegularExpression m_terminals;
    QRegularExpression m_browsers;
    QRegularExpression m_wakaSkip;
    QStringList m_errors;
};

} // namespace tokei

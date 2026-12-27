#include "rules.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>

namespace tokei {

static const auto kReOpts = QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption;

static bool readJson(const QString &path, QJsonObject *out, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (!doc.isObject()) {
        *error = QStringLiteral("%1: %2").arg(path, pe.errorString());
        return false;
    }
    *out = doc.object();
    return true;
}

// Next to the binary first (<exe>/../share/hx-tokei/rules: the AppImage, any relocated prefix), then the configured
// install prefix, then the source tree (build dir runs, tests)
QString RuleSet::defaultRulesPath()
{
    const QString exe = QFileInfo(QStringLiteral("/proc/self/exe")).canonicalFilePath();
    if (!exe.isEmpty()) {
        const QString relocated = QFileInfo(exe).absolutePath() + QStringLiteral("/../share/hx-tokei/rules/default.json");
        if (QFileInfo::exists(relocated))
            return QFileInfo(relocated).canonicalFilePath();
    }
    const QString installed = QStringLiteral(HX_TOKEI_RULES_DIR "/default.json");
    return QFileInfo::exists(installed) ? installed : QStringLiteral(HX_TOKEI_SOURCE_RULES);
}

RuleSet RuleSet::load(const QString &userPath, const QString &defaultPath)
{
    RuleSet set;
    QJsonObject user;
    QJsonObject base;
    QString error;
    const bool hasUser = !userPath.isEmpty() && readJson(userPath, &user, &error);
    if (!error.isEmpty())
        set.m_errors << error;
    error.clear();
    if (!readJson(defaultPath, &base, &error))
        set.m_errors << (error.isEmpty() ? defaultPath + QStringLiteral(": missing") : error);
    // shared patterns first, so "@terminals" in the user file resolves to the default list
    const QPair<QRegularExpression *, const char *> shared[] = {
        {&set.m_terminals, "terminals"}, {&set.m_browsers, "browsers"}, {&set.m_wakaSkip, "wakatimeSkip"}};
    for (const auto &[slot, key] : shared)
        *slot = set.compile(user.contains(QLatin1String(key)) ? user : base, key);
    if (hasUser)
        set.append(user, true);
    set.append(base, false);
    return set;
}

QRegularExpression RuleSet::compile(const QJsonObject &o, const char *key)
{
    QString pattern = o.value(QLatin1String(key)).toString();
    if (pattern == QLatin1String("@terminals"))
        pattern = m_terminals.pattern();
    else if (pattern == QLatin1String("@browsers"))
        pattern = m_browsers.pattern();
    else if (pattern == QLatin1String("@wakatimeSkip"))
        pattern = m_wakaSkip.pattern();
    if (pattern.isEmpty())
        return {};
    QRegularExpression re(pattern, kReOpts);
    if (!re.isValid()) {
        m_errors << QStringLiteral("bad regex %1: %2").arg(pattern, re.errorString());
        return {};
    }
    return re;
}

void RuleSet::append(const QJsonObject &doc, bool user)
{
    for (const QJsonValue &c : doc.value(QLatin1String("categories")).toArray()) {
        if (!m_categories.contains(c.toString()))
            m_categories << c.toString();
    }
    auto firstRe = [&](QRegularExpression &slot, const char *key) {
        if (slot.pattern().isEmpty())
            slot = compile(doc, key);
    };
    firstRe(m_terminals, "terminals");
    firstRe(m_browsers, "browsers");
    firstRe(m_wakaSkip, "wakatimeSkip");
    for (const QJsonValue &v : doc.value(QLatin1String("rules")).toArray()) {
        const QJsonObject o = v.toObject();
        Rule r;
        r.category = o.value(QLatin1String("category")).toString();
        r.cls = compile(o, "class");
        r.title = compile(o, "title");
        r.cmd = compile(o, "cmd");
        r.site = compile(o, "site");
        r.user = user;
        const bool any = !(r.cls.pattern().isEmpty() && r.title.pattern().isEmpty() && r.cmd.pattern().isEmpty()
                           && r.site.pattern().isEmpty());
        if (!r.category.isEmpty() && any)
            m_rules << r;
    }
    m_sites.append(doc.value(QLatin1String("sites")).toArray());
}

bool RuleSet::classMatches(const QRegularExpression &re, const Span &span) const
{
    if (re.pattern().isEmpty())
        return false;
    for (const QString *s : {&span.cls, &span.name, &span.desktop}) {
        if (!s->isEmpty() && re.match(*s).hasMatch())
            return true;
    }
    return false;
}

bool RuleSet::matches(const Rule &r, const Span &span) const
{
    if (!r.cls.pattern().isEmpty() && !classMatches(r.cls, span))
        return false;
    if (!r.title.pattern().isEmpty() && !r.title.match(span.title).hasMatch())
        return false;
    if (!r.cmd.pattern().isEmpty()) {
        const QString text = span.fg + QLatin1Char('\n') + span.cmdline;
        if (!r.cmd.match(text).hasMatch())
            return false;
    }
    if (!r.site.pattern().isEmpty() && (span.site.isEmpty() || !r.site.match(span.site).hasMatch()))
        return false;
    return true;
}

QString RuleSet::classify(const Span &span) const
{
    auto pass = [&](bool user) -> QString {
        for (const Rule &r : m_rules) {
            if (r.user == user && matches(r, span))
                return r.category;
        }
        return {};
    };
    QString category = pass(true);
    if (!category.isEmpty())
        return category;
    if (const SiteRule *sr = m_sites.rule(span.site); sr && !sr->category.isEmpty())
        return sr->category;
    category = pass(false);
    return category.isEmpty() ? QStringLiteral("其他") : category;
}

bool RuleSet::isTerminal(const Span &span) const { return classMatches(m_terminals, span); }
bool RuleSet::isBrowser(const Span &span) const { return classMatches(m_browsers, span); }
bool RuleSet::isWakaSkipped(const Span &span) const { return classMatches(m_wakaSkip, span); }

} // namespace tokei

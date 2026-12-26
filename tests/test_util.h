// Shared fixtures: classifier over the shipped rules, span and time helpers
#pragma once

#include "classifier.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimeZone>

namespace tokei::test {

inline QTimeZone shanghai() { return QTimeZone("Asia/Shanghai"); }

// "2026-12-26T09:00:00" read as Asia/Shanghai wall time
inline qint64 at(const char *local)
{
    const QDateTime naive = QDateTime::fromString(QString::fromLatin1(local), Qt::ISODate);
    return QDateTime(naive.date(), naive.time(), shanghai()).toMSecsSinceEpoch();
}

inline RuleSet defaultRules() { return RuleSet::load(QString(), QStringLiteral(HX_TOKEI_SOURCE_RULES)); }

inline Privacy privacyFrom(const char *json)
{
    Privacy p;
    p.fromJson(QJsonDocument::fromJson(QByteArray(json)).object());
    return p;
}

inline Classifier classifier(const char *privacyJson = "{}")
{
    return Classifier(defaultRules(), privacyFrom(privacyJson));
}

inline Span span(const char *cls, const char *title, const char *from, const char *to, const char *category = "")
{
    Span s;
    s.cls = QString::fromUtf8(cls);
    s.title = QString::fromUtf8(title);
    s.startMs = at(from);
    s.endMs = at(to);
    s.category = QString::fromUtf8(category);
    return s;
}

} // namespace tokei::test

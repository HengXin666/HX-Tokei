// CLI options, configuration and span loading (database + the daemon's unsaved state)
#pragma once

#include "classifier.h"
#include "config.h"
#include "report.h"

#include <QHash>
#include <QSet>
#include <QStringList>
#include <optional>

namespace tokei::cli {

struct Options {
    QString command;
    QStringList positional;
    QHash<QString, QString> values; // --key value
    QSet<QString> flags;            // --json, --public
    bool has(const QString &flag) const { return flags.contains(flag); }
    QString value(const QString &key, const QString &fallback = {}) const { return values.value(key, fallback); }
};

std::optional<Options> parseOptions(const QStringList &args, QString *error);

struct Context {
    Options opt;
    Paths paths;
    Config cfg;
    Classifier classifier;
    qint64 nowMs = 0;
    QString dbPath;

    static Context make(const Options &opt);
    QDate today() const;
    std::optional<Period> period(QString *error) const; // --date, --from/--to, else today
    QList<Span> load(const Period &p, QString *error) const;
    bool daemonCall(const QString &method, QString *reply = nullptr) const;
};

void print(const QString &text);
void printJson(const QJsonObject &o);

} // namespace tokei::cli

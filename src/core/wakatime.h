// WakaTime heartbeat planning for closed spans and wakatime-cli argument building; no network here
#pragma once

#include "config.h"
#include "types.h"

#include <QByteArray>
#include <QList>
#include <QStringList>

namespace tokei {

class RuleSet;

struct Heartbeat {
    QString entity;
    QString category;
    double time = 0;
};

inline const QString kWakaPlugin = QStringLiteral("hx-tokei/" HX_TOKEI_VERSION);

QString wakaCategory(const Span &span, const RuleSet &rules); // empty = not sent
QString wakaEntity(const Span &span, const RuleSet &rules);
// start, every heartbeatSeconds, and the end; empty for skipped categories, VS Code, private or short spans
QList<Heartbeat> planHeartbeats(const Span &span, const RuleSet &rules, const WakaConfig &cfg);
QStringList wakaArgs(const QList<Heartbeat> &beats); // first beat as flags, the rest via --extra-heartbeats
QByteArray wakaExtraJson(const QList<Heartbeat> &beats);

struct WakaStatus {
    QString cli;        // resolved path, empty when missing
    QString configFile; // the .wakatime.cfg wakatime-cli will read
    bool configExists = false;
    bool hasApiKey = false; // api_key or api_key_vault_cmd present; the value is never read out
    bool envKey = false;    // WAKATIME_API_KEY set in this environment
};
WakaStatus wakaStatus(const WakaConfig &cfg);
// heartbeats are sent only with a cli and a key (~/.wakatime.cfg or WAKATIME_API_KEY); why says what is missing
bool wakaUsable(const WakaStatus &st, QString *why = nullptr);

} // namespace tokei

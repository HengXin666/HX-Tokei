// ~/.config/hx-tokei/config.json and the XDG paths everything else derives from
#pragma once

#include <QString>
#include <QTimeZone>

namespace tokei {

struct Paths {
    QString configDir; // ~/.config/hx-tokei
    QString dataDir;   // ~/.local/share/hx-tokei
    QString db() const { return dataDir + QStringLiteral("/tokei.db"); }
    QString config() const { return configDir + QStringLiteral("/config.json"); }
    QString userRules() const { return configDir + QStringLiteral("/rules.json"); }
    QString privacy() const { return configDir + QStringLiteral("/privacy.json"); }
    static Paths standard();
};

struct WakaConfig {
    bool enabled = false;
    QString cli = QStringLiteral("~/.wakatime/wakatime-cli");
    int heartbeatSeconds = 120;
    int minSpanSeconds = 30;
};

struct Config {
    int idleMinutes = 5;
    int flushSeconds = 60;
    int islandMinIntervalSeconds = 60;
    int sitesMinMinutes = 15;
    int sitesTop = 10;
    QString timezone; // IANA id, empty = system local
    WakaConfig waka;

    QTimeZone zone() const;
    static Config load(const QString &path); // missing or broken file gives defaults
};

QString expandHome(const QString &path);

} // namespace tokei

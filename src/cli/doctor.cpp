// hx-tokei doctor: one line per moving part, never prints secrets
#include "commands.h"

#include "store.h"
#include "wakatime.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStandardPaths>

namespace tokei::cli {

static void line(bool ok, const QString &what, const QString &detail)
{
    print(QStringLiteral("%1 %2  %3\n").arg(ok ? QStringLiteral("[ok]  ") : QStringLiteral("[warn]"), what, detail));
}

static QString home(const QString &rel) { return QDir::homePath() + QLatin1Char('/') + rel; }

static void checkKwin()
{
    const bool installed = QFileInfo::exists(home(QStringLiteral(".local/share/kwin/scripts/hx-tokei/metadata.json")));
    line(installed, QStringLiteral("kwin script"), installed ? QStringLiteral("installed") : QStringLiteral("missing, run packaging/install-appimage.sh"));
    QFile rc(home(QStringLiteral(".config/kwinrc")));
    bool enabled = false;
    if (rc.open(QIODevice::ReadOnly))
        enabled = QString::fromUtf8(rc.readAll()).contains(QRegularExpression(QStringLiteral("(?m)^hx-tokeiEnabled\\s*=\\s*true")));
    line(enabled, QStringLiteral("kwin script enabled"), enabled ? QStringLiteral("kwinrc [Plugins] hx-tokeiEnabled=true")
                                                                 : QStringLiteral("not enabled in kwinrc"));
}

static void checkDaemon(const Context &c)
{
    QString reply;
    if (!c.daemonCall(QStringLiteral("Status"), &reply)) {
        line(false, QStringLiteral("hx-tokeid"), QStringLiteral("not on the session bus (systemctl --user status hx-tokeid)"));
        return;
    }
    const QJsonObject o = QJsonDocument::fromJson(reply.toUtf8()).object();
    const QString idle = o.value(QLatin1String("idleBackend")).toString();
    line(true, QStringLiteral("hx-tokeid"),
         QStringLiteral("running, %1 focus events, %2 browser events, %3 spans written")
             .arg(o.value(QLatin1String("focusEvents")).toInteger())
             .arg(o.value(QLatin1String("browserEvents")).toInteger())
             .arg(o.value(QLatin1String("written")).toInteger()));
    line(idle != QLatin1String("none"), QStringLiteral("idle detection"),
         QStringLiteral("%1, cut after %2 min").arg(idle).arg(o.value(QLatin1String("idleMinutes")).toInt()));
    if (o.value(QLatin1String("focusEvents")).toInteger() == 0)
        line(false, QStringLiteral("focus events"), QStringLiteral("none yet: is the KWin script loaded? switch windows once"));
}

static void checkBrowser()
{
    // the installers put it under ~/.mozilla, or under XDG_CONFIG_HOME when Firefox keeps its profile there
    const QString rel = QStringLiteral("/native-messaging-hosts/hx_tokei_host.json");
    const QString xdg = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/mozilla") + rel;
    QFile f(home(QStringLiteral(".mozilla")) + rel);
    if (!f.open(QIODevice::ReadOnly)) {
        f.setFileName(xdg);
        if (!f.open(QIODevice::ReadOnly)) {
            line(false, QStringLiteral("firefox host"), QStringLiteral("manifest missing; titles are the fallback"));
            return;
        }
    }
    const QString path = QJsonDocument::fromJson(f.readAll()).object().value(QLatin1String("path")).toString();
    line(QFileInfo(path).isExecutable(), QStringLiteral("firefox host"), path);
}

static void checkWaka(const Context &c)
{
    const WakaStatus st = wakaStatus(c.cfg.waka);
    line(true, QStringLiteral("wakatime sync"), c.cfg.waka.enabled ? QStringLiteral("enabled")
                                                                   : QStringLiteral("off (config.json wakatime.enabled)"));
    line(!st.cli.isEmpty(), QStringLiteral("wakatime-cli"), st.cli.isEmpty() ? expandHome(c.cfg.waka.cli) + QStringLiteral(" not executable") : st.cli);
    const QString key = st.hasApiKey ? QStringLiteral("api key present")
                        : st.envKey  ? QStringLiteral("WAKATIME_API_KEY set in this shell only, the service will not see it")
                                     : QStringLiteral("no api_key");
    line(st.hasApiKey, QStringLiteral("wakatime config"),
         (st.configExists ? st.configFile : st.configFile + QStringLiteral(" missing")) + QStringLiteral(", ") + key);
}

int cmdDoctor(const Context &c)
{
    const RuleSet &rules = c.classifier.rules();
    line(rules.errors().isEmpty(), QStringLiteral("rules"),
         QStringLiteral("%1 window rules, %2 site rules%3")
             .arg(rules.size()).arg(rules.sites().size())
             .arg(rules.errors().isEmpty() ? QString() : QStringLiteral("; ") + rules.errors().join(QStringLiteral("; "))));
    line(true, QStringLiteral("privacy"), QFileInfo::exists(c.paths.privacy()) ? c.paths.privacy() : QStringLiteral("no privacy.json (nothing hidden)"));
    if (QFileInfo::exists(c.dbPath)) {
        Store store;
        const bool ok = store.open(c.dbPath) && !store.readOnly();
        line(ok, QStringLiteral("database"),
             !store.isOpen() ? store.error()
                             : QStringLiteral("%1, %2 spans%3").arg(c.dbPath).arg(store.count())
                                   .arg(store.readOnly() ? QStringLiteral("; ") + store.notice() : QString()));
    } else {
        line(false, QStringLiteral("database"), c.dbPath + QStringLiteral(" not created yet"));
    }
    checkDaemon(c);
    checkKwin();
    checkBrowser();
    checkWaka(c);
    const bool unit = QFileInfo::exists(home(QStringLiteral(".config/systemd/user/hx-tokeid.service")));
    line(unit, QStringLiteral("systemd unit"), unit ? QStringLiteral("installed") : QStringLiteral("missing"));
    return 0;
}

} // namespace tokei::cli

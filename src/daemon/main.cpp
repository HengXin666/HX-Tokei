// hx-tokeid: window time daemon (live on the session bus) or --simulate replay into a database
#include "dbus_service.h"
#include "engine.h"
#include "idle_wayland.h"
#include "island_provider.h"
#include "session_watch.h"
#include "simulate.h"
#include "waka_sender.h"

#include "update/swap_guard.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDateTime>
#include <QSocketNotifier>
#include <QTimer>
#include <csignal>
#include <cstdio>
#include <sys/socket.h>
#include <unistd.h>

using namespace tokei;

namespace {

int g_sigFd[2] = {-1, -1};

void onSignal(int)
{
    const char c = 1;
    [[maybe_unused]] auto n = ::write(g_sigFd[0], &c, 1);
}

void installSignals(QCoreApplication &app)
{
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, g_sigFd) != 0)
        return;
    auto *sn = new QSocketNotifier(g_sigFd[1], QSocketNotifier::Read, &app);
    QObject::connect(sn, &QSocketNotifier::activated, &app, &QCoreApplication::quit);
    std::signal(SIGTERM, onSignal);
    std::signal(SIGINT, onSignal);
}

qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

int simulate(Engine &engine, const QString &file, bool wakaDry)
{
    WakaSender waka(engine.config().waka, true);
    if (wakaDry)
        engine.setWaka(&waka);
    const SimulateResult r = runSimulation(engine, file);
    std::printf("simulate: %d events, %d errors, %lld spans written\n", r.events, r.errors,
                static_cast<long long>(engine.written()));
    return r.errors == 0 ? 0 : 1;
}

void startIdle(Engine &engine, WaylandIdle &idle, int attempt)
{
    if (idle.start(engine.config().idleMinutes * 60000))
        return;
    if (attempt < 6) // kwin may not be up yet right after login
        QTimer::singleShot(10000, &engine, [&engine, &idle, attempt] { startIdle(engine, idle, attempt + 1); });
    else
        qWarning("hx-tokeid: ext-idle-notify-v1 unavailable, only lock and sleep stop the clock");
}

int live(QCoreApplication &app, Engine &engine, const QString &swapRecord)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        std::fprintf(stderr, "hx-tokeid: no session bus\n");
        return 1;
    }
    WaylandIdle idle;
    TokeiService service(&engine, &idle);
    if (!bus.registerObject(QStringLiteral("/org/hx/Tokei1"), &service, QDBusConnection::ExportScriptableContents)
        || !bus.registerService(QStringLiteral("org.hx.Tokei1"))) {
        std::fprintf(stderr, "hx-tokeid: org.hx.Tokei1 already taken\n");
        return 1;
    }
    // serving on the bus with the store open: this build works, keep it (no-op unless a swap is pending)
    if (!swapRecord.isEmpty())
        hxui::update::confirmSwap(swapRecord);
    IslandProvider island(&engine);
    if (!island.registerOnBus())
        qWarning("hx-tokeid: island provider name taken");
    WakaSender waka(engine.config().waka, false);
    if (engine.config().waka.enabled) {
        QString why;
        if (wakaUsable(wakaStatus(engine.config().waka), &why))
            engine.setWaka(&waka);
        else
            qWarning("hx-tokeid: WakaTime heartbeats off: %s", qPrintable(why));
    }

    QObject::connect(&idle, &WaylandIdle::idled, &engine, [&](qint64 last) { engine.onIdle(last, nowMs()); });
    QObject::connect(&idle, &WaylandIdle::resumed, &engine, [&] { engine.onResume(nowMs()); });
    SessionWatch session;
    QObject::connect(&session, &SessionWatch::lockChanged, &engine, [&](bool on) { engine.onLock(on, nowMs()); });
    QObject::connect(&session, &SessionWatch::sleepChanged, &engine, [&](bool on) { engine.onSleep(on, nowMs()); });
    session.start();
    startIdle(engine, idle, 0);

    installSignals(app);
    const int rc = app.exec();
    engine.tracker().shutdown(nowMs());
    engine.flush();
    engine.setWaka(nullptr);
    return rc;
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("hx-tokeid"));
    app.setApplicationVersion(QStringLiteral(HX_TOKEI_VERSION));
    QCommandLineParser p;
    p.addHelpOption();
    p.addVersionOption();
    p.addOption({QStringLiteral("simulate"), QStringLiteral("Replay events.jsonl and exit"), QStringLiteral("file")});
    p.addOption({QStringLiteral("db"), QStringLiteral("Database path"), QStringLiteral("path")});
    p.addOption({QStringLiteral("config"), QStringLiteral("Config directory"), QStringLiteral("dir")});
    p.addOption({QStringLiteral("wakatime-dry-run"), QStringLiteral("Print planned heartbeats in simulate mode")});
    p.process(app);

    // hx-tokeid-launch runs the extracted copy of the AppImage ~/Apps/HX-Tokei.AppImage points at and exports that
    // file as APPIMAGE, so the swap record of packaging/install-appimage.sh (HX-UI-Qt swap_guard.h) applies: a third
    // start of a new build that never confirmed puts the previous AppImage back and exits; systemd's Restart=
    // starts the launcher again, which runs the previous build
    QString swapRecord;
    if (!p.isSet(QStringLiteral("simulate"))) {
        swapRecord = hxui::update::swapRecordForAppImage(QStringLiteral("HX-Tokei"));
        const auto guard = hxui::update::guardStartup(swapRecord, qEnvironmentVariable("APPIMAGE"));
        if (guard.verdict == hxui::update::StartupVerdict::RolledBack) {
            std::fprintf(stderr, "hx-tokeid: %s; rolled back, exiting so the previous build starts\n", qPrintable(guard.message));
            return 75;
        }
        if (guard.verdict == hxui::update::StartupVerdict::Failed)
            std::fprintf(stderr, "hx-tokeid: rollback failed: %s\n", qPrintable(guard.message));
    }

    Paths paths = Paths::standard();
    if (p.isSet(QStringLiteral("config")))
        paths.configDir = p.value(QStringLiteral("config"));
    const Config cfg = Config::load(paths.config());
    Engine engine(cfg, paths);
    const QString db = p.isSet(QStringLiteral("db")) ? p.value(QStringLiteral("db")) : paths.db();
    if (!engine.openStore(db)) {
        std::fprintf(stderr, "hx-tokeid: %s\n", qPrintable(engine.storeError()));
        return 1;
    }
    for (const QString &e : engine.ruleErrors())
        qWarning("hx-tokeid: rules: %s", qPrintable(e));
    if (p.isSet(QStringLiteral("simulate")))
        return simulate(engine, p.value(QStringLiteral("simulate")), p.isSet(QStringLiteral("wakatime-dry-run")));
    return live(app, engine, swapRecord);
}

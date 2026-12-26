// Firefox native messaging host: stdin frames -> site key + kind -> org.hx.Tokei1.BrowserFocus; URLs stop here
#include "commands.h"

#include "native_frame.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QSocketNotifier>
#include <unistd.h>

namespace tokei::cli {

static void forward(const BrowserState &b)
{
    QDBusMessage m = QDBusMessage::createMethodCall(QStringLiteral("org.hx.Tokei1"), QStringLiteral("/org/hx/Tokei1"),
                                                    QStringLiteral("org.hx.Tokei1"), QStringLiteral("BrowserFocus"));
    m << b.site << b.kind << b.title;
    QDBusConnection::sessionBus().send(m); // fire and forget: no daemon means nothing to record
}

int cmdNativeHost(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    Paths paths = Paths::standard();
    const RuleSet rules = RuleSet::load(paths.userRules(), RuleSet::defaultRulesPath());
    NativeFrameDecoder decoder;
    QSocketNotifier notifier(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&notifier, &QSocketNotifier::activated, &app, [&] {
        char buf[8192];
        const ssize_t n = ::read(STDIN_FILENO, buf, sizeof buf);
        if (n <= 0) { // Firefox closed the port
            app.quit();
            return;
        }
        decoder.feed(QByteArray(buf, int(n)));
        if (decoder.broken()) {
            app.exit(1);
            return;
        }
        for (const QByteArray &frame : decoder.take()) {
            if (const auto b = parseTabMessage(frame, rules.sites()))
                forward(*b);
        }
    });
    return app.exec();
}

} // namespace tokei::cli

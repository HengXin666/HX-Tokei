// hx-tokei: reports over the span database; also the Firefox native host when started as hx_tokei_host
#include "commands.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <cstdio>
#include <cstring>

using namespace tokei::cli;

int main(int argc, char **argv)
{
    const QString self = QFileInfo(QString::fromLocal8Bit(argv[0])).fileName();
    // Firefox starts the host as "<path> <manifest> <extension id>"
    if (self == QLatin1String("hx_tokei_host") || (argc > 1 && std::strcmp(argv[1], "native-host") == 0))
        return cmdNativeHost(argc, argv);

    QCoreApplication app(argc, argv);
    QStringList args = app.arguments();
    args.removeFirst();
    QString error;
    const auto opt = parseOptions(args, &error);
    if (!opt) {
        std::fprintf(stderr, "hx-tokei: %s\n", qPrintable(error));
        return 2;
    }
    if (opt->has(QStringLiteral("self-test")))
        return cmdSelfTest();
    const QString cmd = opt->command.isEmpty() ? QStringLiteral("today") : opt->command;
    if (cmd == QLatin1String("help") || opt->has(QStringLiteral("help"))) {
        printUsage();
        return 0;
    }
    Options o = *opt;
    o.command = cmd;
    const Context c = Context::make(o);
    if (cmd == QLatin1String("today") || cmd == QLatin1String("week") || cmd == QLatin1String("range"))
        return cmdSummary(c);
    if (cmd == QLatin1String("top"))
        return cmdTop(c);
    if (cmd == QLatin1String("sites"))
        return cmdSites(c);
    if (cmd == QLatin1String("now"))
        return cmdNow(c);
    if (cmd == QLatin1String("export"))
        return cmdExport(c);
    if (cmd == QLatin1String("reclassify"))
        return cmdReclassify(c);
    if (cmd == QLatin1String("doctor"))
        return cmdDoctor(c);
    std::fprintf(stderr, "hx-tokei: unknown command %s\n", qPrintable(cmd));
    printUsage();
    return 2;
}

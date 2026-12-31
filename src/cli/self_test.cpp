// hx-tokei --self-test: the installer runs it on a downloaded AppImage before switching to it, so a build that cannot
// read its own rules, write its database or start its daemon never replaces a working one
#include "commands.h"

#include "rules.h"
#include "store.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <cstdio>

namespace tokei::cli {

int cmdSelfTest()
{
    QStringList failed;
    const RuleSet rules = RuleSet::load(QString(), RuleSet::defaultRulesPath());
    if (rules.size() == 0 || !rules.errors().isEmpty())
        failed << QStringLiteral("rules %1: %2").arg(RuleSet::defaultRulesPath(), rules.errors().join(QStringLiteral("; ")));

    QTemporaryDir dir;
    Store store;
    Span s;
    s.startMs = 1000;
    s.endMs = 2000;
    s.cls = QStringLiteral("self-test");
    if (!dir.isValid() || !store.open(dir.filePath(QStringLiteral("tokei.db"))) || !store.insert({s})
        || store.query(0, 3000).size() != 1)
        failed << QStringLiteral("database: ") + store.error();

    const QString daemon = QCoreApplication::applicationDirPath() + QStringLiteral("/hx-tokeid");
    QProcess p;
    p.start(daemon, {QStringLiteral("--version")});
    if (!p.waitForFinished(10000) || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0)
        failed << QStringLiteral("daemon: %1 --version did not run").arg(daemon);

    for (const QString &f : failed)
        std::fprintf(stderr, "self-test: %s\n", qPrintable(f));
    if (!failed.isEmpty())
        return 1;
    std::printf("self-test ok: hx-tokei %s, schema %d, %d rules\n", HX_TOKEI_VERSION, Store::schemaVersion(),
                int(rules.size()));
    return 0;
}

} // namespace tokei::cli

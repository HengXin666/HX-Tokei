// Cards() payload for org.hx.Island1.Provider (HX-Island docs/contract.md): one "stat" card for today
#pragma once

#include "types.h"

#include <QJsonArray>
#include <QList>
#include <QProcessEnvironment>

namespace tokei {

class Privacy;
class SiteTable;

QString islandSubtitle(const QList<Span> &today, int bilibiliMinMinutes);
QJsonArray islandCards(const QList<Span> &today, int bilibiliMinMinutes, const QString &openApp);

// The card's openApp: `konsole --hold -e <CLI> today` with the CLI by absolute path, never looked up on PATH (the Plasma
// session's PATH has no ~/.local/bin). First executable of $APPIMAGE, $APPDIR/AppRun, <selfDir>/hx-tokei, the target of
// ~/.local/bin/hx-tokei, <data>/hx-tokei/app/AppRun, else ~/Apps/HX-Tokei.AppImage. Quoted for QProcess::splitCommand,
// which is how HX-Island splits it.
QString openAppCommand(const QProcessEnvironment &env, const QString &selfDir);

} // namespace tokei

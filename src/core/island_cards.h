// Cards() payload for org.hx.Island1.Provider (HX-Island docs/contract.md): one "stat" card for today
#pragma once

#include "types.h"

#include <QJsonArray>
#include <QList>

namespace tokei {

class Privacy;
class SiteTable;

QString islandSubtitle(const QList<Span> &today, int bilibiliMinMinutes);
QJsonArray islandCards(const QList<Span> &today, int bilibiliMinMinutes);

} // namespace tokei

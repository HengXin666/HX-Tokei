// Duration text and CJK-aware column width for the CLI and island
#pragma once

#include <QString>

namespace tokei {

QString formatDuration(qint64 ms);      // "6 小时 12 分", "40 分", "<1 分"
QString formatClock(qint64 ms);         // "6:12" style h:mm
int displayWidth(const QString &text);  // terminal columns, wide CJK counts as 2
QString padRight(const QString &text, int width);
QString elide(const QString &text, int width);

} // namespace tokei

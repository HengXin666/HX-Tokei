#include "duration.h"

#include <QList>

namespace tokei {

QString formatDuration(qint64 ms)
{
    const qint64 minutes = ms / 60000;
    if (minutes < 1)
        return QStringLiteral("<1 分");
    const qint64 hours = minutes / 60;
    const qint64 rest = minutes % 60;
    if (hours == 0)
        return QStringLiteral("%1 分").arg(rest);
    if (rest == 0)
        return QStringLiteral("%1 小时").arg(hours);
    return QStringLiteral("%1 小时 %2 分").arg(hours).arg(rest);
}

QString formatClock(qint64 ms)
{
    const qint64 minutes = ms / 60000;
    return QStringLiteral("%1:%2").arg(minutes / 60).arg(minutes % 60, 2, 10, QLatin1Char('0'));
}

static int charWidth(char32_t c)
{
    if (c < 0x1100)
        return 1;
    const bool wide = (c <= 0x115F) || (c >= 0x2E80 && c <= 0xA4CF) || (c >= 0xAC00 && c <= 0xD7A3)
        || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE4F) || (c >= 0xFF00 && c <= 0xFF60)
        || (c >= 0xFFE0 && c <= 0xFFE6) || (c >= 0x1F300 && c <= 0x1FAFF) || (c >= 0x20000 && c <= 0x3FFFD);
    return wide ? 2 : 1;
}

int displayWidth(const QString &text)
{
    int width = 0;
    for (char32_t c : text.toUcs4())
        width += charWidth(c);
    return width;
}

QString padRight(const QString &text, int width)
{
    const int pad = width - displayWidth(text);
    return pad > 0 ? text + QString(pad, QLatin1Char(' ')) : text;
}

QString elide(const QString &text, int width)
{
    if (displayWidth(text) <= width)
        return text;
    QString out;
    int used = 0;
    for (char32_t c : text.toUcs4()) {
        const int w = charWidth(c);
        if (used + w > width - 1)
            break;
        out += QString::fromUcs4(&c, 1);
        used += w;
    }
    return out + QStringLiteral("…");
}

} // namespace tokei

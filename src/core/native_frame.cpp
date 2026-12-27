#include "native_frame.h"

#include "sites.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <cstring>

namespace tokei {

void NativeFrameDecoder::feed(const QByteArray &bytes)
{
    if (m_broken)
        return;
    m_buf += bytes;
    while (m_buf.size() >= 4) {
        quint32 len = 0;
        std::memcpy(&len, m_buf.constData(), 4);
        if (len > kMaxFrame) {
            m_broken = true;
            m_buf.clear();
            return;
        }
        if (m_buf.size() < qsizetype(4 + len))
            return;
        m_frames << m_buf.mid(4, len);
        m_buf.remove(0, 4 + len);
    }
}

QList<QByteArray> NativeFrameDecoder::take()
{
    QList<QByteArray> out;
    out.swap(m_frames);
    return out;
}

QByteArray encodeNativeFrame(const QByteArray &json)
{
    const quint32 len = quint32(json.size());
    QByteArray out(4, Qt::Uninitialized);
    std::memcpy(out.data(), &len, 4);
    return out + json;
}

std::optional<BrowserState> parseTabMessage(const QByteArray &json, const SiteTable &sites)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return std::nullopt;
    const QJsonObject o = doc.object();
    const QString type = o.value(QLatin1String("type")).toString();
    if (type == QLatin1String("none"))
        return BrowserState{};
    if (type != QLatin1String("tab"))
        return std::nullopt;
    QString host = o.value(QLatin1String("host")).toString();
    QString path = o.value(QLatin1String("path")).toString(QStringLiteral("/"));
    if (host.isEmpty() && o.contains(QLatin1String("url")))
        SiteTable::splitUrl(o.value(QLatin1String("url")).toString(), &host, &path);
    BrowserState b;
    const SiteMatch m = sites.fromUrl(host, path);
    b.site = m.site;
    b.kind = m.kind;
    b.title = o.value(QLatin1String("title")).toString().left(200);
    return b;
}

} // namespace tokei

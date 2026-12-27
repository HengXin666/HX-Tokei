// Firefox native messaging framing (u32 native-endian length + UTF-8 JSON) and tab message parsing
#pragma once

#include "types.h"

#include <QByteArray>
#include <QList>
#include <optional>

namespace tokei {

class SiteTable;

class NativeFrameDecoder {
public:
    static constexpr quint32 kMaxFrame = 64 * 1024;
    void feed(const QByteArray &bytes);
    QList<QByteArray> take();
    bool broken() const { return m_broken; } // oversized frame: the host should exit

private:
    QByteArray m_buf;
    QList<QByteArray> m_frames;
    bool m_broken = false;
};

QByteArray encodeNativeFrame(const QByteArray &json);

// {"type":"tab","host":..,"path":..,"title":..} -> site key + kind (host and path go no further); {"type":"none"} -> empty
std::optional<BrowserState> parseTabMessage(const QByteArray &json, const SiteTable &sites);

} // namespace tokei

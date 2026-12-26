#include "dbus_service.h"

#include "engine.h"
#include "idle_wayland.h"

#include <QDateTime>
#include <QJsonDocument>

namespace tokei {

static qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

void TokeiService::Focus(const QString &resourceClass, const QString &resourceName, const QString &caption,
                         const QString &pid, const QString &desktopFileName)
{
    ++m_focusEvents;
    WindowInfo w{resourceClass, resourceName, caption, desktopFileName, pid.toLongLong()};
    m_engine->onFocus(w, nowMs());
}

void TokeiService::BrowserFocus(const QString &site, const QString &kind, const QString &title)
{
    ++m_browserEvents;
    m_lastBrowserMs = nowMs();
    m_engine->onBrowser(BrowserState{site.left(200), kind.left(32), title.left(200), m_lastBrowserMs}, m_lastBrowserMs);
}

QString TokeiService::Current()
{
    return QString::fromUtf8(QJsonDocument(m_engine->currentJson(nowMs())).toJson(QJsonDocument::Compact));
}

void TokeiService::Flush()
{
    m_engine->flush();
}

void TokeiService::Reload()
{
    m_engine->reloadRules();
    m_engine->tracker().reclassifyCurrent(nowMs());
}

QString TokeiService::Status()
{
    QJsonObject o = m_engine->currentJson(nowMs());
    o.insert(QStringLiteral("idleBackend"), m_idle ? m_idle->backend() : QStringLiteral("none"));
    o.insert(QStringLiteral("idleMinutes"), m_engine->config().idleMinutes);
    o.insert(QStringLiteral("focusEvents"), m_focusEvents);
    o.insert(QStringLiteral("browserEvents"), m_browserEvents);
    o.insert(QStringLiteral("lastBrowserMs"), m_lastBrowserMs);
    o.insert(QStringLiteral("written"), m_engine->written());
    o.insert(QStringLiteral("wakatime"), m_engine->config().waka.enabled);
    o.insert(QStringLiteral("ruleErrors"), m_engine->ruleErrors().join(QStringLiteral("; ")));
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

} // namespace tokei

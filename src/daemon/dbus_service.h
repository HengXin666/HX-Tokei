// org.hx.Tokei1 on the session bus: KWin script and native host push events, the CLI reads state
#pragma once

#include <QObject>
#include <QString>

namespace tokei {

class Engine;
class WaylandIdle;

class TokeiService : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.hx.Tokei1")
public:
    TokeiService(Engine *engine, const WaylandIdle *idle, QObject *parent = nullptr)
        : QObject(parent), m_engine(engine), m_idle(idle) {}

public slots:
    // every argument is a string: KWin's callDBus marshals JS numbers unreliably, so pid travels as text
    Q_SCRIPTABLE void Focus(const QString &resourceClass, const QString &resourceName, const QString &caption,
                            const QString &pid, const QString &desktopFileName);
    Q_SCRIPTABLE void BrowserFocus(const QString &site, const QString &kind, const QString &title);
    Q_SCRIPTABLE QString Current();
    Q_SCRIPTABLE void Flush();
    Q_SCRIPTABLE void Reload();
    Q_SCRIPTABLE QString Status();

private:
    Engine *m_engine;
    const WaylandIdle *m_idle;
    qint64 m_focusEvents = 0;
    qint64 m_browserEvents = 0;
    qint64 m_lastBrowserMs = 0;
};

} // namespace tokei

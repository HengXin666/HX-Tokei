// org.hx.Island1.Provider for HX-Island: Cards() on demand, Changed() rate limited and only while a span is open
#pragma once

#include <QObject>
#include <QTimer>

namespace tokei {

class Engine;

class IslandProvider : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.hx.Island1.Provider")
public:
    IslandProvider(Engine *engine, QObject *parent = nullptr);
    bool registerOnBus();

public slots:
    Q_SCRIPTABLE QString Cards();
    Q_SCRIPTABLE void Activate(const QString &cardId, const QString &actionId);

signals:
    Q_SCRIPTABLE void Changed();

private:
    void onActivity(bool categoryChanged);
    void emitChanged();
    void armTick();

    Engine *m_engine;
    QTimer m_tick;     // single shot, armed only while a span is open
    QTimer m_deferred; // category change inside the minimum gap
    qint64 m_lastEmit = 0;
    int m_minGapMs;
    QString m_openApp; // fixed at start: where this process was started from does not change
};

} // namespace tokei

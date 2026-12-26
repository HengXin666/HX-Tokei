// Input idle from the compositor through ext-idle-notify-v1: two events per idle period, no polling
#pragma once

#include <QObject>
#include <cstdint>

class QSocketNotifier;

namespace tokei {

class WaylandIdle : public QObject {
    Q_OBJECT
public:
    explicit WaylandIdle(QObject *parent = nullptr);
    ~WaylandIdle() override;

    // false when there is no Wayland display or the compositor lacks ext_idle_notifier_v1
    bool start(int timeoutMs);
    bool running() const { return m_running; }
    QString backend() const;

    // wayland callbacks
    void handleGlobal(void *registry, uint32_t name, const char *interface, uint32_t version);
    void handleIdled();
    void handleResumed();

signals:
    void idled(qint64 lastActiveMs);
    void resumed();

private:
    void stop();
    void dispatch();

    struct Wl;
    Wl *m_wl = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    int m_timeoutMs = 0;
    bool m_running = false;
};

} // namespace tokei

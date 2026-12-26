#include "idle_wayland.h"

#include "ext-idle-notify-v1-client.h"

#include <QDateTime>
#include <QSocketNotifier>
#include <cstring>
#include <wayland-client.h>

namespace tokei {

struct WaylandIdle::Wl {
    wl_display *display = nullptr;
    wl_registry *registry = nullptr;
    wl_seat *seat = nullptr;
    ext_idle_notifier_v1 *notifier = nullptr;
    ext_idle_notification_v1 *notification = nullptr;
};

namespace {

void onGlobal(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t version)
{
    static_cast<WaylandIdle *>(data)->handleGlobal(registry, name, interface, version);
}

void onGlobalRemove(void *, wl_registry *, uint32_t) {}

const wl_registry_listener kRegistry = {onGlobal, onGlobalRemove};

void onIdled(void *data, ext_idle_notification_v1 *) { static_cast<WaylandIdle *>(data)->handleIdled(); }
void onResumed(void *data, ext_idle_notification_v1 *) { static_cast<WaylandIdle *>(data)->handleResumed(); }

const ext_idle_notification_v1_listener kNotification = {onIdled, onResumed};

} // namespace

WaylandIdle::WaylandIdle(QObject *parent) : QObject(parent) {}

WaylandIdle::~WaylandIdle() { stop(); }

QString WaylandIdle::backend() const
{
    return m_running ? QStringLiteral("ext-idle-notify-v1") : QStringLiteral("none");
}

void WaylandIdle::handleGlobal(void *registry, uint32_t name, const char *interface, uint32_t)
{
    auto *reg = static_cast<wl_registry *>(registry);
    if (std::strcmp(interface, wl_seat_interface.name) == 0 && !m_wl->seat)
        m_wl->seat = static_cast<wl_seat *>(wl_registry_bind(reg, name, &wl_seat_interface, 1));
    else if (std::strcmp(interface, ext_idle_notifier_v1_interface.name) == 0 && !m_wl->notifier)
        m_wl->notifier = static_cast<ext_idle_notifier_v1 *>(
            wl_registry_bind(reg, name, &ext_idle_notifier_v1_interface, 1));
}

void WaylandIdle::handleIdled()
{
    emit idled(QDateTime::currentMSecsSinceEpoch() - m_timeoutMs);
}

void WaylandIdle::handleResumed()
{
    emit resumed();
}

bool WaylandIdle::start(int timeoutMs)
{
    stop();
    m_timeoutMs = timeoutMs;
    m_wl = new Wl;
    m_wl->display = wl_display_connect(nullptr);
    if (!m_wl->display) {
        stop();
        return false;
    }
    m_wl->registry = wl_display_get_registry(m_wl->display);
    wl_registry_add_listener(m_wl->registry, &kRegistry, this);
    wl_display_roundtrip(m_wl->display);
    if (!m_wl->seat || !m_wl->notifier) {
        stop();
        return false;
    }
    // get_idle_notification honours idle inhibitors, so a playing video keeps counting as active
    m_wl->notification = ext_idle_notifier_v1_get_idle_notification(m_wl->notifier, uint32_t(timeoutMs), m_wl->seat);
    ext_idle_notification_v1_add_listener(m_wl->notification, &kNotification, this);
    wl_display_flush(m_wl->display);
    m_notifier = new QSocketNotifier(wl_display_get_fd(m_wl->display), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &WaylandIdle::dispatch);
    m_running = true;
    return true;
}

void WaylandIdle::dispatch()
{
    if (!m_wl || wl_display_dispatch(m_wl->display) < 0) {
        qWarning("hx-tokeid: wayland connection lost, idle detection off");
        stop();
        return;
    }
    wl_display_flush(m_wl->display);
}

void WaylandIdle::stop()
{
    m_running = false;
    delete m_notifier;
    m_notifier = nullptr;
    if (!m_wl)
        return;
    if (m_wl->notification)
        ext_idle_notification_v1_destroy(m_wl->notification);
    if (m_wl->notifier)
        ext_idle_notifier_v1_destroy(m_wl->notifier);
    if (m_wl->seat)
        wl_seat_destroy(m_wl->seat);
    if (m_wl->registry)
        wl_registry_destroy(m_wl->registry);
    if (m_wl->display)
        wl_display_disconnect(m_wl->display);
    delete m_wl;
    m_wl = nullptr;
}

} // namespace tokei

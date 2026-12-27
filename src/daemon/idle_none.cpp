// Build without wayland-client: no input idle, only screen lock and sleep stop the clock
#include "idle_wayland.h"

namespace tokei {

struct WaylandIdle::Wl {};

WaylandIdle::WaylandIdle(QObject *parent) : QObject(parent) {}
WaylandIdle::~WaylandIdle() = default;
bool WaylandIdle::start(int) { return false; }
QString WaylandIdle::backend() const { return QStringLiteral("none"); }
void WaylandIdle::handleGlobal(void *, uint32_t, const char *, uint32_t) {}
void WaylandIdle::handleIdled() {}
void WaylandIdle::handleResumed() {}
void WaylandIdle::stop() {}
void WaylandIdle::dispatch() {}

} // namespace tokei

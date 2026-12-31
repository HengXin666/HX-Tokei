#include "engine.h"

#include "aggregate.h"
#include "report.h"
#include "waka_sender.h"

#include <QDateTime>

namespace tokei {

Engine::Engine(Config cfg, Paths paths, QObject *parent)
    : QObject(parent)
    , m_cfg(std::move(cfg))
    , m_paths(std::move(paths))
    , m_tracker(&m_classifier, [this](const Span &s) { sink(s); })
{
    reloadRules();
    m_flushTimer.setSingleShot(true);
    m_flushTimer.setInterval(m_cfg.flushSeconds * 1000);
    connect(&m_flushTimer, &QTimer::timeout, this, &Engine::flush);
}

Engine::~Engine()
{
    flush();
}

bool Engine::openStore(const QString &dbPath)
{
    if (!m_store.open(dbPath))
        return false;
    if (m_store.readOnly())
        qWarning("hx-tokeid: %s; nothing is recorded until a build that knows this schema runs", qPrintable(m_store.notice()));
    return true;
}

void Engine::reloadRules()
{
    m_classifier = Classifier(RuleSet::load(m_paths.userRules(), RuleSet::defaultRulesPath()),
                              Privacy::load(m_paths.privacy()));
    m_procCache.clear();
}

ProcSnap Engine::resolve(const WindowInfo &w)
{
    if (w.pid <= 0)
        return {};
    Span probe;
    probe.cls = w.cls;
    probe.name = w.name;
    probe.desktop = w.desktop;
    if (m_classifier.rules().isTerminal(probe)) {
        // terminal titles can change every second; a 2 s reuse window keeps /proc walks rare
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (w.pid != m_lastTermPid || now - m_lastTermAt > 2000) {
            m_lastTerm = m_proc.terminal(w.pid, w.caption);
            m_lastTermPid = w.pid;
            m_lastTermAt = now;
        }
        return m_lastTerm;
    }
    auto it = m_procCache.constFind(w.pid);
    if (it != m_procCache.cend())
        return *it;
    if (m_procCache.size() > 64)
        m_procCache.clear();
    return m_procCache.insert(w.pid, m_proc.snapshot(w.pid)).value();
}

void Engine::track(const std::function<void()> &change)
{
    const bool wasOpen = m_tracker.isOpen();
    const QString before = m_tracker.currentCategory();
    change();
    const bool switched = before != m_tracker.currentCategory();
    if (wasOpen != m_tracker.isOpen() || switched)
        emit activityChanged(switched);
}

void Engine::onFocus(const WindowInfo &w, qint64 now, const ProcSnap *proc)
{
    const ProcSnap snap = proc ? *proc : (w.empty() ? ProcSnap{} : resolve(w));
    track([&] { m_tracker.focus(w, snap, now); });
}

void Engine::onBrowser(const BrowserState &b, qint64 now)
{
    track([&] { m_tracker.browser(b, now); });
}

void Engine::onIdle(qint64 lastActiveMs, qint64 now)
{
    track([&] { m_tracker.idle(lastActiveMs, now); });
}

void Engine::onResume(qint64 now)
{
    track([&] { m_tracker.resume(now); });
}

void Engine::onLock(bool locked, qint64 now)
{
    track([&] { m_tracker.lock(locked, now); });
    if (locked)
        flush();
}

void Engine::onSleep(bool sleeping, qint64 now)
{
    track([&] { m_tracker.sleep(sleeping, now); });
    if (sleeping)
        flush();
}

void Engine::sink(const Span &span)
{
    m_pending << span;
    if (!m_flushTimer.isActive())
        m_flushTimer.start();
    if (m_waka)
        m_waka->submit(span, m_classifier.rules());
    emit spanClosed(span);
}

void Engine::flush()
{
    m_flushTimer.stop();
    // read-only (a newer build's database): spans stay in memory, shown by today() until exit, never written
    if (m_pending.isEmpty() || !m_store.isOpen() || m_store.readOnly())
        return;
    if (m_store.insert(m_pending)) {
        m_written += m_pending.size();
        m_pending.clear();
    } else {
        qWarning("hx-tokeid: store write failed: %s", qPrintable(m_store.error()));
        m_flushTimer.start();
    }
}

QList<Span> Engine::today(qint64 now) const
{
    const QDate day = QDateTime::fromMSecsSinceEpoch(now, m_cfg.zone()).date();
    const TimeRange range = dayRange(day, m_cfg.zone());
    QList<Span> spans = m_store.query(range.fromMs, range.toMs);
    spans += m_pending;
    if (auto cur = m_tracker.current(now))
        spans << *cur;
    return clip(spans, range);
}

QJsonObject Engine::currentJson(qint64 now) const
{
    QJsonObject o{{QStringLiteral("open"), m_tracker.isOpen()},
                  {QStringLiteral("idle"), m_tracker.idleNow()},
                  {QStringLiteral("locked"), m_tracker.lockedNow()},
                  {QStringLiteral("pending"), int(m_pending.size())}};
    if (auto cur = m_tracker.current(now))
        o.insert(QStringLiteral("span"), spanJson(*cur, m_cfg.zone()));
    return o;
}

} // namespace tokei

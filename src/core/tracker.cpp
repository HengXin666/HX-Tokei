#include "tracker.h"

namespace tokei {

Span Tracker::draftFor(const WindowInfo &w, const ProcSnap &proc) const
{
    Span s;
    s.cls = w.cls;
    s.name = w.name;
    s.desktop = w.desktop;
    s.title = w.caption;
    s.pid = w.pid;
    s.exe = proc.exe;
    s.cmdline = proc.cmdline;
    s.fg = proc.fg;
    return s;
}

bool Tracker::sameKey(const Span &a, const Span &b) const
{
    return a.cls == b.cls && a.pid == b.pid && a.fg == b.fg && a.category == b.category && a.site == b.site
        && a.siteKind == b.siteKind && a.isPrivate == b.isPrivate;
}

void Tracker::close(qint64 end)
{
    if (!m_open)
        return;
    m_open = false;
    Span s = m_draft;
    s.endMs = qMax(end, s.startMs);
    if (s.durationMs() >= kMinSpanMs && m_sink)
        m_sink(s);
}

void Tracker::openIfActive(qint64 now)
{
    if (m_open || !active())
        return;
    m_draft.startMs = now;
    m_open = true;
}

void Tracker::replaceDraft(Span next, qint64 now)
{
    const bool keep = m_classifier->classify(next, &m_browser);
    if (m_open && keep && !m_drop && sameKey(m_draft, next)) {
        // title-only change inside one activity: keep the span and its first title
        if (next.siteSrc == QLatin1String("ext"))
            m_draft.siteSrc = next.siteSrc;
        return;
    }
    close(now);
    const qint64 start = m_draft.startMs;
    m_draft = next;
    m_draft.startMs = start;
    m_drop = !keep;
    m_hasWindow = true;
    openIfActive(now);
}

void Tracker::focus(const WindowInfo &w, const ProcSnap &proc, qint64 now)
{
    if (w.empty()) {
        close(now);
        m_hasWindow = false;
        m_window = {};
        return;
    }
    m_window = w;
    m_proc = proc;
    replaceDraft(draftFor(w, proc), now);
}

void Tracker::browser(const BrowserState &b, qint64 now)
{
    m_browser = b;
    if (m_hasWindow)
        replaceDraft(draftFor(m_window, m_proc), now);
}

void Tracker::reclassifyCurrent(qint64 now)
{
    if (m_hasWindow)
        replaceDraft(draftFor(m_window, m_proc), now);
}

void Tracker::idle(qint64 lastActiveMs, qint64 now)
{
    if (m_idle)
        return;
    close(qMin(lastActiveMs, now));
    m_idle = true;
}

void Tracker::resume(qint64 now)
{
    m_idle = false;
    openIfActive(now);
}

void Tracker::lock(bool locked, qint64 now)
{
    if (locked) {
        close(now);
        m_locked = true;
        return;
    }
    m_locked = false;
    m_idle = false;
    openIfActive(now);
}

void Tracker::sleep(bool sleeping, qint64 now)
{
    if (sleeping) {
        close(now);
        m_asleep = true;
        return;
    }
    m_asleep = false;
    m_idle = false;
    openIfActive(now);
}

void Tracker::shutdown(qint64 now)
{
    close(now);
}

std::optional<Span> Tracker::current(qint64 now) const
{
    if (!m_open)
        return std::nullopt;
    Span s = m_draft;
    s.endMs = qMax(now, s.startMs);
    return s;
}

} // namespace tokei

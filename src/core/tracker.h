// Span state machine: focus, browser tab, idle, lock and sleep events in, closed spans out; no clock of its own
#pragma once

#include "classifier.h"
#include "types.h"

#include <functional>
#include <optional>

namespace tokei {

class Tracker {
public:
    using Sink = std::function<void(const Span &)>;
    static constexpr qint64 kMinSpanMs = 1000;

    Tracker(const Classifier *classifier, Sink sink) : m_classifier(classifier), m_sink(std::move(sink)) {}

    void focus(const WindowInfo &w, const ProcSnap &proc, qint64 now);
    void browser(const BrowserState &b, qint64 now);
    void idle(qint64 lastActiveMs, qint64 now); // cuts the open span back to the last activity
    void resume(qint64 now);
    void lock(bool locked, qint64 now);
    void sleep(bool sleeping, qint64 now);
    void reclassifyCurrent(qint64 now); // rules changed
    void shutdown(qint64 now);

    bool isOpen() const { return m_open; }
    std::optional<Span> current(qint64 now) const;
    QString currentCategory() const { return m_open ? m_draft.category : QString(); }
    bool idleNow() const { return m_idle; }
    bool lockedNow() const { return m_locked; }

private:
    bool active() const { return m_hasWindow && !m_drop && !m_idle && !m_locked && !m_asleep; }
    bool sameKey(const Span &a, const Span &b) const;
    Span draftFor(const WindowInfo &w, const ProcSnap &proc) const;
    void close(qint64 end);
    void openIfActive(qint64 now);
    void replaceDraft(Span next, qint64 now);

    const Classifier *m_classifier;
    Sink m_sink;
    Span m_draft;
    WindowInfo m_window;
    ProcSnap m_proc;
    BrowserState m_browser;
    bool m_hasWindow = false;
    bool m_drop = false;
    bool m_open = false;
    bool m_idle = false;
    bool m_locked = false;
    bool m_asleep = false;
};

} // namespace tokei

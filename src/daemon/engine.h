// Daemon core: tracker + classifier + batched store writes + WakaTime hand-off; shared by live and simulate modes
#pragma once

#include "classifier.h"
#include "config.h"
#include "procinfo.h"
#include "store.h"
#include "tracker.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <functional>

namespace tokei {

class WakaSender;

class Engine : public QObject {
    Q_OBJECT
public:
    Engine(Config cfg, Paths paths, QObject *parent = nullptr);
    ~Engine() override;

    bool openStore(const QString &dbPath);
    QString storeError() const { return m_store.error(); }
    void reloadRules();
    QStringList ruleErrors() const { return m_classifier.rules().errors(); }

    // proc = nullptr reads /proc; simulate mode passes the snapshot from the event file
    void onFocus(const WindowInfo &w, qint64 now, const ProcSnap *proc = nullptr);
    void onBrowser(const BrowserState &b, qint64 now);
    void onIdle(qint64 lastActiveMs, qint64 now);
    void onResume(qint64 now);
    void onLock(bool locked, qint64 now);
    void onSleep(bool sleeping, qint64 now); // also flushes before suspend
    Tracker &tracker() { return m_tracker; }

    void flush();
    QList<Span> today(qint64 now) const; // stored + pending + open span, clipped to the local day
    QJsonObject currentJson(qint64 now) const;
    const Config &config() const { return m_cfg; }
    const Classifier &classifier() const { return m_classifier; }
    void setWaka(WakaSender *waka) { m_waka = waka; }
    qint64 written() const { return m_written; }

signals:
    void spanClosed(const tokei::Span &span);
    void activityChanged(bool categoryChanged); // span opened, closed or switched category

private:
    void sink(const Span &span);
    void track(const std::function<void()> &change);
    ProcSnap resolve(const WindowInfo &w);

    Config m_cfg;
    Paths m_paths;
    Classifier m_classifier;
    Tracker m_tracker;
    Store m_store;
    ProcReader m_proc;
    QList<Span> m_pending;
    QTimer m_flushTimer;
    WakaSender *m_waka = nullptr;
    QHash<qint64, ProcSnap> m_procCache;
    qint64 m_lastTermPid = 0;
    qint64 m_lastTermAt = 0;
    ProcSnap m_lastTerm;
    qint64 m_written = 0;
};

} // namespace tokei

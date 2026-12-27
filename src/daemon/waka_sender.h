// Runs wakatime-cli once per closed span (first beat as flags, the rest on stdin); one process at a time
#pragma once

#include "config.h"
#include "wakatime.h"

#include <QList>
#include <QObject>

class QProcess;

namespace tokei {

class WakaSender : public QObject {
    Q_OBJECT
public:
    WakaSender(WakaConfig cfg, bool dryRun, QObject *parent = nullptr);
    void submit(const Span &span, const RuleSet &rules);
    int sentSpans() const { return m_sent; }

private:
    void next();
    WakaConfig m_cfg;
    bool m_dryRun;
    QString m_cli;
    QList<QList<Heartbeat>> m_queue;
    QProcess *m_proc = nullptr;
    int m_sent = 0;
};

} // namespace tokei

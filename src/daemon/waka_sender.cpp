#include "waka_sender.h"

#include <QProcess>
#include <cstdio>

namespace tokei {

WakaSender::WakaSender(WakaConfig cfg, bool dryRun, QObject *parent)
    : QObject(parent), m_cfg(std::move(cfg)), m_dryRun(dryRun), m_cli(expandHome(m_cfg.cli))
{
}

void WakaSender::submit(const Span &span, const RuleSet &rules)
{
    const QList<Heartbeat> beats = planHeartbeats(span, rules, m_cfg);
    if (beats.isEmpty())
        return;
    if (m_dryRun) {
        std::printf("wakatime: %d beats  %s\n", int(beats.size()),
                    qPrintable(wakaArgs(beats).join(QLatin1Char(' '))));
        ++m_sent;
        return;
    }
    if (m_queue.size() > 500)
        m_queue.removeFirst(); // cli missing for a long time: keep the newest
    m_queue << beats;
    if (!m_proc)
        next();
}

void WakaSender::next()
{
    if (m_queue.isEmpty())
        return;
    const QList<Heartbeat> beats = m_queue.takeFirst();
    m_proc = new QProcess(this);
    m_proc->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_proc, &QProcess::finished, this, [this](int code, QProcess::ExitStatus) {
        if (code != 0) // wakatime-cli queues offline beats itself; anything else is logged and dropped
            qWarning("hx-tokeid: wakatime-cli exit %d: %s", code, m_proc->readAll().left(300).constData());
        else
            ++m_sent;
        m_proc->deleteLater();
        m_proc = nullptr;
        next();
    });
    connect(m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        qWarning("hx-tokeid: cannot start %s", qPrintable(m_cli));
        m_proc->deleteLater();
        m_proc = nullptr;
        m_queue.clear();
    });
    m_proc->start(m_cli, wakaArgs(beats));
    if (beats.size() > 1) {
        m_proc->write(wakaExtraJson(beats));
    }
    m_proc->closeWriteChannel();
}

} // namespace tokei

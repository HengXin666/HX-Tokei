#include "island_provider.h"

#include "engine.h"
#include "island_cards.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDateTime>
#include <QJsonDocument>

namespace tokei {

static constexpr int kCategoryGapMs = 5000;

IslandProvider::IslandProvider(Engine *engine, QObject *parent)
    : QObject(parent), m_engine(engine), m_minGapMs(engine->config().islandMinIntervalSeconds * 1000),
      m_openApp(openAppCommand(QProcessEnvironment::systemEnvironment(), QCoreApplication::applicationDirPath()))
{
    m_tick.setSingleShot(true);
    m_deferred.setSingleShot(true);
    connect(&m_tick, &QTimer::timeout, this, &IslandProvider::emitChanged);
    connect(&m_deferred, &QTimer::timeout, this, &IslandProvider::emitChanged);
    connect(engine, &Engine::activityChanged, this, &IslandProvider::onActivity);
}

bool IslandProvider::registerOnBus()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    return bus.registerObject(QStringLiteral("/org/hx/Island1/Provider"), this,
                              QDBusConnection::ExportScriptableContents)
        && bus.registerService(QStringLiteral("org.hx.Island1.Provider.tokei"));
}

QString IslandProvider::Cards()
{
    const QList<Span> today = m_engine->today(QDateTime::currentMSecsSinceEpoch());
    return QString::fromUtf8(
        QJsonDocument(islandCards(today, m_engine->config().sitesMinMinutes, m_openApp)).toJson(QJsonDocument::Compact));
}

void IslandProvider::Activate(const QString &, const QString &) {}

void IslandProvider::onActivity(bool categoryChanged)
{
    if (categoryChanged) {
        const qint64 since = QDateTime::currentMSecsSinceEpoch() - m_lastEmit;
        if (since >= kCategoryGapMs)
            emitChanged();
        else if (!m_deferred.isActive())
            m_deferred.start(int(kCategoryGapMs - since));
        return;
    }
    armTick();
}

void IslandProvider::armTick()
{
    if (m_engine->tracker().isOpen()) {
        if (!m_tick.isActive())
            m_tick.start(m_minGapMs);
    } else {
        m_tick.stop();
    }
}

void IslandProvider::emitChanged()
{
    m_lastEmit = QDateTime::currentMSecsSinceEpoch();
    m_deferred.stop();
    m_tick.stop();
    emit Changed();
    armTick();
}

} // namespace tokei

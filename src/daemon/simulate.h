// --simulate events.jsonl: replays timestamped focus, browser, idle, lock and sleep events through the engine
#pragma once

#include <QString>

namespace tokei {

class Engine;

struct SimulateResult {
    int events = 0;
    int errors = 0;
    qint64 lastMs = 0;
};

SimulateResult runSimulation(Engine &engine, const QString &path);

} // namespace tokei

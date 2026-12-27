// Screen lock (org.freedesktop.ScreenSaver ActiveChanged) and suspend (logind PrepareForSleep): signals only
#pragma once

#include <QObject>

namespace tokei {

class SessionWatch : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    void start();

signals:
    void lockChanged(bool locked);
    void sleepChanged(bool sleeping);

private slots:
    void onScreenSaver(bool active);
    void onPrepareForSleep(bool start);
};

} // namespace tokei

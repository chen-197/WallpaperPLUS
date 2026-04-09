#pragma once

#include <QObject>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusConnectionInterface>

class FullscreenMonitorBridge : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.wallpaperplus.FullscreenMonitor")

public:
    static constexpr const char *serviceName = "org.wallpaperplusd";
    static constexpr const char *objectPath = "/FullscreenMonitor";
    static constexpr const char *interfaceName = "org.wallpaperplus.FullscreenMonitor";

    explicit FullscreenMonitorBridge(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

    bool registerOnSessionBus()
    {
        if (m_registered) {
            return true;
        }

        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.isConnected()) {
            return false;
        }

        if (!bus.registerService(QString::fromUtf8(serviceName))
            && (!bus.interface()
                || !bus.interface()->isServiceRegistered(QString::fromUtf8(serviceName)).value())) {
            return false;
        }

        if (!bus.registerObject(QString::fromUtf8(objectPath),
                                QString::fromUtf8(interfaceName),
                                this,
                                QDBusConnection::ExportScriptableSlots)) {
            return false;
        }

        m_registered = true;
        return true;
    }

signals:
    void fullscreenActiveChanged(bool active);

public slots:
    Q_SCRIPTABLE void setFullscreenActive(bool active)
    {
        emit fullscreenActiveChanged(active);
    }

private:
    bool m_registered = false;
};

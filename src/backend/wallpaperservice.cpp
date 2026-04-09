#include "wallpaperservice.h"

#include "../shared/ipcprotocol.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(serviceLog, "wallpaperplus.service")

WallpaperService::WallpaperService(QObject *parent)
    : QObject(parent)
{
}

bool WallpaperService::start()
{
    applyConfig(m_store.load());

    if (!m_controller.start()) {
        return false;
    }

    return listen();
}

bool WallpaperService::listen()
{
    QLocalServer::removeServer(IpcProtocol::serverName);

    m_server = new QLocalServer(this);
    connect(m_server, &QLocalServer::newConnection, this, &WallpaperService::handleNewConnection);

    if (!m_server->listen(IpcProtocol::serverName)) {
        qCritical(serviceLog) << "Failed to listen on IPC server" << IpcProtocol::serverName
                              << m_server->errorString();
        return false;
    }

    qInfo(serviceLog) << "Listening for frontend commands on" << IpcProtocol::serverName;
    return true;
}

void WallpaperService::applyConfig(const WallpaperConfig &config)
{
    m_controller.applyConfig(config);
    qInfo(serviceLog) << "Applied config. mediaSource =" << config.mediaSource
                      << "effectiveMediaSource =" << config.effectiveMediaSource();
}

void WallpaperService::handleNewConnection()
{
    while (m_server->hasPendingConnections()) {
        QLocalSocket *socket = m_server->nextPendingConnection();
        handleSocket(socket);
    }
}

void WallpaperService::handleSocket(QLocalSocket *socket)
{
    connect(socket, &QLocalSocket::readyRead, this, [this, socket]() {
        const QJsonDocument document = QJsonDocument::fromJson(socket->readAll());
        if (!document.isObject()) {
            socket->write("{\"ok\":false,\"error\":\"invalid-json\"}");
            socket->disconnectFromServer();
            return;
        }

        const QJsonObject object = document.object();
        const QString command = object.value(QStringLiteral("command")).toString();

        if (command == QStringLiteral("applyConfig")) {
            const WallpaperConfig config =
                WallpaperConfig::fromJson(object.value(QStringLiteral("config")).toObject());

            if (!m_store.save(config)) {
                socket->write("{\"ok\":false,\"error\":\"save-failed\"}");
                socket->disconnectFromServer();
                return;
            }

            applyConfig(config);
            socket->write("{\"ok\":true}");
            socket->disconnectFromServer();
            return;
        }

        if (command == QStringLiteral("ping")) {
            socket->write("{\"ok\":true}");
            socket->disconnectFromServer();
            return;
        }

        socket->write("{\"ok\":false,\"error\":\"unknown-command\"}");
        socket->disconnectFromServer();
    });

    connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
}

#pragma once

#include "../appcontroller.h"
#include "../shared/configstore.h"

#include <QObject>

class QLocalServer;
class QLocalSocket;

class WallpaperService : public QObject
{
    Q_OBJECT

public:
    explicit WallpaperService(QObject *parent = nullptr);

    bool start();

private slots:
    void handleNewConnection();

private:
    bool listen();
    void applyConfig(const WallpaperConfig &config);
    void handleSocket(QLocalSocket *socket);

    AppController m_controller;
    ConfigStore m_store;
    QLocalServer *m_server = nullptr;
};

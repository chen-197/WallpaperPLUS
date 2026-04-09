#include "configwindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("wallpaperplus-config"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.2.0"));

    ConfigWindow window;
    window.show();

    return app.exec();
}

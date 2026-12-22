#include "mainwindow.h"
#include "thememanager.h"

#include <QApplication>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Katagami"));
    app.setApplicationName(QStringLiteral("Katagami"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setWindowIcon(QIcon(QStringLiteral(":/katagami.png")));

    // Capture OS native style & color scheme before applying any theme override.
    ThemeManager::captureSystemDefaults();

    MainWindow window;
    window.show();
    return app.exec();
}

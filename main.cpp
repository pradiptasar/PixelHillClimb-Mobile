#include <QApplication>
#include <QGuiApplication>
#include "gamewidget.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName("PixelHillClimb");
    app.setApplicationName("PixelHillClimb");

    GameWidget w;
    w.setWindowTitle("Pixel Hill Climb");

    // Auto-pause and save high score when app moves to background on mobile
    QObject::connect(&app, &QGuiApplication::applicationStateChanged,
                     &w, [&w](Qt::ApplicationState st) {
        if (st != Qt::ApplicationActive)
            w.pauseFromBackground();
    });

#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    w.showFullScreen();
#else
    w.resize(960, 540);
    w.show();
#endif

    return app.exec();
}

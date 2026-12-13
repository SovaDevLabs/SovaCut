// SPDX-License-Identifier: GPL-3.0-or-later
#include "controller.h"

#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTranslator>

int main(int argc, char **argv)
{
    QGuiApplication::setApplicationName(QStringLiteral("sovacut.sovadev"));
    QGuiApplication::setApplicationVersion(QStringLiteral("0.1.0-alpha.1"));
    // Use the in-process Qt Multimedia renderer on both Mesa and mobile devices.
    // The platform media-hub service can expose a null video surface on Mesa.
    qputenv("QT_MULTIMEDIA_PREFERRED_PLUGINS", "gstreamermediaplayer");
    QGuiApplication app(argc, argv);
    app.setApplicationDisplayName(QStringLiteral("SovaCut"));

    QTranslator ui, hub;
    if (QLocale::system().language() == QLocale::Russian) {
        const auto dir = QCoreApplication::applicationDirPath();
        if (ui.load("ru.qm", dir)) app.installTranslator(&ui);
        if (hub.load("hub_ru.qm", dir)) app.installTranslator(&hub);
    }

    Controller controller;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("controller", &controller);
    engine.rootContext()->setContextProperty("feedbackUrl", QUrl(QStringLiteral(SOVACUT_FEEDBACK_URL)));
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) return 1;
    return app.exec();
}

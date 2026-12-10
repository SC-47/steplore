// steplore — learn algorithms one step at a time.

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QUrl>

#include "backend.h"
#include "codeedit.h"
#include "playground.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("steplore");
    app.setApplicationVersion("0.1.0");

    // Matches the window to steplore.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("steplore");
    app.setWindowIcon(QIcon::fromTheme("steplore", QIcon(":/steplore.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    const QString settings = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                             + "/steplore/settings.ini";
    Backend backend(nullptr, settings, Backend::NoAlgorithm);
    Playground playground(nullptr, settings);
    CodeEdit codeEdit;

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("playground", &playground);
    engine.rootContext()->setContextProperty("codeEdit", &codeEdit);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}

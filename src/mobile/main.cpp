// ---------------------------------------------------------------------------
// Erkenly mobile app (Android) - Qt Quick / QML, Material design.
//
//   View        src/mobile/qml      (phone screens)
//   Controller  ApiClient           (talks to the PC over Wi-Fi)
//   Model       the Erkenly desktop app on the PC (ApiRouter + ParkingSystem)
// ---------------------------------------------------------------------------
#include "ApiClient.h"
#include "QrImageProvider.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char* argv[]) {
    QGuiApplication application(argc, argv);
    QGuiApplication::setApplicationName("Erkenly Mobile");
    QGuiApplication::setOrganizationName("FCAI Cairo University - Team T9");
    QQuickStyle::setStyle("Material");

    QQmlApplicationEngine engine;
    // Owned by the engine so it outlives the QML objects while they are torn down.
    auto* api = new ApiClient(engine, &engine);
    engine.rootContext()->setContextProperty("api", api);
    engine.addImageProvider("qr", new QrImageProvider);   // the engine takes ownership

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &application,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/ErkenlyMobile/Main.qml")));
    return application.exec();
}

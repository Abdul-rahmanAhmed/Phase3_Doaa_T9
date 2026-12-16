// ---------------------------------------------------------------------------
// Erkenly - Smart Campus Parking & Permit Management System
// Phase 3 code prototype (C++17 / Qt 6 Widgets, Model-View-Controller).
//
//   Model       src/model        (class-diagram classes + ParkingSystem root)
//   Persistence src/persistence  (JSON files in the "data" folder)
//   Controller  src/controller   (use-case controllers)
//   View        src/view         (Qt widgets)
// ---------------------------------------------------------------------------
#include "ApplicationController.h"
#include "MainWindow.h"
#include "SampleAssets.h"
#include "Theme.h"
#include "persistence/JsonDataStore.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QMessageBox>
#include <QStyleFactory>

#include <memory>

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    QApplication::setApplicationName("Erkenly");
    QApplication::setApplicationVersion("1.0.0");
    QApplication::setOrganizationName("FCAI Cairo University - Team T9");
    application.setStyle(QStyleFactory::create("Fusion"));
    application.setStyleSheet(Theme::styleSheet());

    QCommandLineParser parser;
    parser.setApplicationDescription("Erkenly - Smart Campus Parking & Permit Management System");
    parser.addHelpOption();
    QCommandLineOption dataOption("data", "Folder for the JSON data files (default: <app folder>/data).", "folder");
    parser.addOption(dataOption);
    parser.process(application);

    const QString dataDirectory = parser.isSet(dataOption)
                                      ? QDir(parser.value(dataOption)).absolutePath()
                                      : QDir(QCoreApplication::applicationDirPath()).filePath("data");
    QDir().mkpath(dataDirectory);

    ApplicationController app(std::make_unique<JsonDataStore>(dataDirectory.toStdString()));
    try {
        app.start(SampleAssets::create(dataDirectory));
    } catch (const std::exception& error) {
        const auto answer = QMessageBox::question(
            nullptr, "Erkenly",
            QString("The saved data could not be loaded:\n%1\n\nReplace it with fresh demo data?").arg(error.what()));
        if (answer != QMessageBox::Yes) return 1;
        app.resetToDemoData(SampleAssets::create(dataDirectory));
    }

    MainWindow window(app, dataDirectory);
    window.show();
    return application.exec();
}

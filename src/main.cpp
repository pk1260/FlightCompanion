#include "api/FlightStatusClient.h"
#include "storage/JsonFlightStore.h"
#include "ui/MainWindow.h"

#include <QApplication>
#include <QMessageBox>
#include <QStandardPaths>
#include <memory>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("FlightCompanion");

    const QString apiKey = qEnvironmentVariable("KLM_API_KEY");
    if (apiKey.isEmpty()) {
        QMessageBox::critical(nullptr, "Flight Companion",
                              "The KLM_API_KEY environment variable is not set.");
        return 1;
    }

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString storePath = dataDir + "/flights.json";
    qInfo() << "Storing flights in" << storePath;

    std::unique_ptr<FlightStore> store = std::make_unique<JsonFlightStore>(storePath);
    FlightStatusClient client(apiKey);

    MainWindow window(&client, store.get());
    window.show();

    return app.exec();
}
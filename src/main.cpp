#include "api/FlightStatusClient.h"
#include "service/FlightService.h"
// #include "storage/JsonFlightStore.h"
#include "storage/SqliteFlightStore.h"
#include "ui/MainWindow.h"
#include "amenities/SqliteAmenitiesProvider.h"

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
    const QString storePath = dataDir + "/flights.db";
    qInfo() << "Storing flights in" << storePath;

    std::unique_ptr<FlightStore> store = std::make_unique<SqliteFlightStore>(storePath);
    SqliteAmenitiesProvider amenities(dataDir + "/amenities.db");

    FlightStatusClient client(apiKey);
    FlightService service(&client, store.get());

    MainWindow window(&service, store.get(), &amenities);

    window.show();

    return app.exec();
}
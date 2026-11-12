#include "api/FlightStatusClient.h"
#include "service/FlightService.h"
#include "api/WeatherClient.h"
#include "service/WeatherService.h"
// #include "storage/JsonFlightStore.h"
#include "storage/SqliteFlightStore.h"
#include "ui/MainWindow.h"
#include "amenities/SqliteAmenitiesProvider.h"
#include "sync/SyncStrategy.h"
#include <QIcon>

#include <QApplication>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStyleHints>
#include <memory>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setWindowIcon(QIcon(":/icons/FlightCompanion.png"));
    QApplication::setApplicationName("FlightCompanion");

    app.setStyle("Fusion");
    app.styleHints()->setColorScheme(Qt::ColorScheme::Light);

    app.setStyleSheet(R"(
        QMainWindow { background: #f4f6f9; }
        QLabel { color: #0b2545; }

        QLineEdit, QDateEdit {
            padding: 6px 8px;
            border: 1px solid #cfd6df;
            border-radius: 6px;
            background: white;
            color: #0b2545;
        }
        QLineEdit:focus, QDateEdit:focus { border: 1px solid #1f6feb; }

        QPushButton {
            padding: 7px 18px;
            border: none;
            border-radius: 6px;
            background: #1f6feb;
            color: white;
            font-weight: bold;
        }
        QPushButton:hover    { background: #1a5fd0; }
        QPushButton:disabled { background: #b8c7e0; color: #eef2f8; }

        QListWidget {
            border: none;
            border-radius: 8px;
            background: white;
            padding: 4px;
        }
        QListWidget::item {
            padding: 8px;
            border-radius: 6px;
            color: #0b2545;
        }
        QListWidget::item:selected { background: #e8eef7; color: #0b2545; }

        QTextBrowser, QPlainTextEdit {
            border: none;
            background: #f4f6f9;
            color: #0b2545;
        }

        QTabWidget::pane { border: none; }
        QTabBar::tab {
            padding: 6px 14px;
            border: none;
            border-bottom: 2px solid transparent;
            background: transparent;
            color: #5b6b7f;
        }
        QTabBar::tab:selected { color: #0b2545; border-bottom: 2px solid #1f6feb; }

        QStatusBar { color: #5b6b7f; }
    )");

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
    StatusBasedStrategy strategy;
    FlightService service(&client, store.get(), &strategy);

    WeatherClient weatherClient;
    WeatherService weather(&weatherClient, dataDir + "/weather_cache.json");

    MainWindow window(&service, store.get(), &amenities, &weather);

    window.show();

    return app.exec();
}
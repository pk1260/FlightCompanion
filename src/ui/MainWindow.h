#pragma once

#include "model/Flight.h"
#include "service/FlightService.h"
#include "service/WeatherService.h"

#include <optional>
#include <QByteArray>
#include <QList>
#include <QMainWindow>

class AmenitiesProvider;
class FlightStore;
class FlightMapWidget;
class QDateEdit;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class QTextBrowser;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
MainWindow(FlightService* service, FlightStore* store, const AmenitiesProvider* amenities,
    WeatherService* weather, QWidget* parent = nullptr);

private:
    enum class Banner { None, Saved, Fresh, Offline };

    QWidget* createSidebar();
    QWidget* createMainArea();

    void onSearchRequested();
    void onFlightsReady(const QList<Flight>& flights, const QByteArray& rawJson,
                        FlightService::Source source);
    void onSearchFailed(const QString& message);

    void onSaveClicked();
    void onRemoveClicked();
    void onSavedFlightClicked(QListWidgetItem* item);
    void refreshSavedList(const QString& selectId = {});

    void onRefreshClicked();
    void onStatsChanged(const SyncStats& stats);

    void onWeatherReady(const WeatherReport& report, WeatherService::Source source);
    void onWeatherFailed(const QString& locationKey, const QString& message);

    void showFlights(const QList<Flight>& flights, Banner banner);
    void clearFlights(const QString& message);
    void renderDestination();

    FlightService* m_service;
    FlightStore* m_store;
    const AmenitiesProvider* m_amenities;
    QList<Flight> m_currentFlights;

    QLineEdit* m_flightInput;
    QDateEdit* m_dateInput;
    QPushButton* m_fetchButton;
    QTabWidget* m_tabs;
    QTextBrowser* m_summary;
    QPlainTextEdit* m_rawJson;
    FlightMapWidget* m_map;
    QTextBrowser* m_onboard;
    QTextBrowser* m_destination;
    QPushButton* m_saveButton;

    QListWidget* m_savedList;
    QPushButton* m_removeButton;
    QPushButton* m_refreshButton;
    QLabel* m_statsLabel;
    std::optional<Flight> m_shownFlight;

    WeatherService* m_weather;
    std::optional<WeatherReport> m_weatherReport;
    WeatherService::Source m_weatherSource = WeatherService::Source::Network;
    QString m_weatherStatus;
};
#pragma once

#include "model/Flight.h"
#include "service/FlightService.h"

#include <QByteArray>
#include <QList>
#include <QMainWindow>

class AmenitiesProvider;
class FlightStore;
class FlightMapWidget;
class QDateEdit;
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
    QWidget* parent = nullptr);

private:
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
    QPushButton* m_saveButton;

    QListWidget* m_savedList;
    QPushButton* m_removeButton;
};
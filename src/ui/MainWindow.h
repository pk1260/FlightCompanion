#pragma once

#include "model/Flight.h"

#include <QByteArray>
#include <QList>
#include <QMainWindow>

class FlightStatusClient;
class FlightStore;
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
    MainWindow(FlightStatusClient* client, FlightStore* store, QWidget* parent = nullptr);

private:
    QWidget* createSidebar();
    QWidget* createMainArea();

    // Searching
    void onSearchRequested();
    void onFlightsReceived(const QList<Flight>& flights, const QByteArray& rawJson);
    void onRequestFailed(const QString& message);

    // Saved flights
    void onSaveClicked();
    void onRemoveClicked();
    void onSavedFlightClicked(QListWidgetItem* item);
    void refreshSavedList(const QString& selectId = {});

    FlightStatusClient* m_client;
    FlightStore* m_store;
    QList<Flight> m_currentFlights; 

    QLineEdit* m_flightInput;
    QDateEdit* m_dateInput;
    QPushButton* m_fetchButton;
    QTabWidget* m_tabs;
    QTextBrowser* m_summary;
    QPlainTextEdit* m_rawJson;
    QPushButton* m_saveButton;

    QListWidget* m_savedList;
    QPushButton* m_removeButton;
};
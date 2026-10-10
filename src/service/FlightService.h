#pragma once

#include "api/FlightStatusClient.h"
#include "model/Flight.h"

#include <QByteArray>
#include <QDate>
#include <QList>
#include <QObject>
#include <QString>

class FlightStore;

class FlightService : public QObject {
    Q_OBJECT
public:
    enum class Source {
        Network,
        Cache,
    };

    FlightService(FlightStatusClient* client, FlightStore* store, QObject* parent = nullptr);

    void search(const QString& carrier, int number, QDate date);

signals:
    void flightsReady(const QList<Flight>& flights, const QByteArray& rawJson,
                      FlightService::Source source);
    void searchFailed(const QString& message);

private:
    void onFlightsReceived(const QList<Flight>& flights, const QByteArray& rawJson);
    void onRequestFailed(FlightStatusClient::Error error, const QString& message);

    QList<Flight> findStored(const QString& carrier, int number, QDate date) const;
    bool isOffline() const;
    void useStoredOrFail(const QString& message);

    FlightStatusClient* m_client;
    FlightStore* m_store;

    QString m_carrier;
    int m_number = 0;
    QDate m_date;
};
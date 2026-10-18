#pragma once

#include "api/FlightStatusClient.h"
#include "model/Flight.h"

#include <QByteArray>
#include <QDate>
#include <QList>
#include <QNetworkInformation>
#include <QObject>
#include <QString>

class FlightStore;
class SyncStrategy;

struct SyncStats {
    int requestsToday = 0;
    int dailyLimit = 100;
    int cacheHits = 0;
    qint64 bytesReceived = 0;
};

class FlightService : public QObject {
    Q_OBJECT
public:
    enum class Source {
        Network,
        Fresh,
        Cache,
    };

    FlightService(FlightStatusClient* client, FlightStore* store, const SyncStrategy* strategy,
                  QObject* parent = nullptr);

    void search(const QString& carrier, int number, QDate date);
    void refresh(const Flight& flight);
    void syncSavedFlights();

    const SyncStats& stats() const { return m_stats; }

signals:
    void flightsReady(const QList<Flight>& flights, const QByteArray& rawJson,
                      FlightService::Source source);
    void searchFailed(const QString& message);
    void savedFlightsChanged();
    void statsChanged(const SyncStats& stats);

private:
    enum class Pending { None, Search, Sync };

    void fetchCurrent();
    void request(const QString& carrier, int number, QDate date);
    void onFlightsReceived(const QList<Flight>& flights, const QByteArray& rawJson);
    void onRequestFailed(FlightStatusClient::Error error, const QString& message);
    void onReachabilityChanged(QNetworkInformation::Reachability reachability);

    void syncNext();
    void afterSyncResponse();

    QList<Flight> findStored(const QString& carrier, int number, QDate date) const;
    bool isOffline() const;
    bool budgetLeft(int reserve = 0) const;
    void useStoredOrFail(const QString& message);

    void countRequest();
    void loadRequestCounter();
    void saveRequestCounter() const;

    FlightStatusClient* m_client;
    FlightStore* m_store;
    const SyncStrategy* m_strategy;

    QString m_carrier;
    int m_number = 0;
    QDate m_date;

    Pending m_pending = Pending::None;
    bool m_searchWaiting = false;
    QList<Flight> m_syncQueue;
    bool m_wasOffline = false;

    SyncStats m_stats;
    QDate m_counterDate;
};
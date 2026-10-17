#include "service/FlightService.h"
#include "storage/FlightStore.h"
#include <QNetworkInformation>

FlightService::FlightService(FlightStatusClient* client, FlightStore* store, QObject* parent)
    : QObject(parent), m_client(client), m_store(store)
{
    connect(m_client, &FlightStatusClient::flightsReceived, this, &FlightService::onFlightsReceived);
    connect(m_client, &FlightStatusClient::requestFailed, this, &FlightService::onRequestFailed);

    QNetworkInformation::loadDefaultBackend();
}

void FlightService::search(const QString& carrier, int number, QDate date)
{
    m_carrier = carrier;
    m_number = number;
    m_date = date;

    if (isOffline()) {
        qDebug() << "Service: offline, using saved data";
        useStoredOrFail(tr("You are offline."));
        return;
    }

    m_client->searchFlight(carrier, number, date);
}

void FlightService::onRequestFailed(FlightStatusClient::Error error, const QString& message)
{
    qDebug() << "Service: request failed:" << message;

    const bool canUseStored = (error == FlightStatusClient::Error::Network
                               || error == FlightStatusClient::Error::RateLimited);
    if (!canUseStored) {
        emit searchFailed(message);
        return;
    }

    useStoredOrFail(message);
}

bool FlightService::isOffline() const
{
    const auto* info = QNetworkInformation::instance();
    return info && info->reachability() == QNetworkInformation::Reachability::Disconnected;
}

void FlightService::useStoredOrFail(const QString& message)
{
    const QList<Flight> stored = findStored(m_carrier, m_number, m_date);
    if (stored.isEmpty()) {
        emit searchFailed(message + " " + tr("No saved version of this flight is available."));
        return;
    }

    emit flightsReady(stored, {}, Source::Cache);
}

void FlightService::onFlightsReceived(const QList<Flight>& flights, const QByteArray& rawJson)
{
    for (const auto& flight : flights)
        if (m_store->load(flight.id))
            m_store->save(flight);

    emit flightsReady(flights, rawJson, Source::Network);
}

QList<Flight> FlightService::findStored(const QString& carrier, int number, QDate date) const
{
    QList<Flight> result;
    for (const auto& flight : m_store->all())
        if (flight.carrier == carrier && flight.number == number && flight.scheduleDate == date)
            result.append(flight);
    return result;
}
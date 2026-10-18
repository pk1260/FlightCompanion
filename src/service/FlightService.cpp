#include "service/FlightService.h"
#include "storage/FlightStore.h"
#include "sync/SyncStrategy.h"

#include <QDateTime>
#include <QDebug>
#include <QSettings>
#include <QTimer>

namespace {
constexpr int kDailyLimit = 100;
constexpr int kSyncReserve = 10;
constexpr int kSyncPauseMs = 1100;
constexpr int kReconnectDelayMs = 2000;
}

FlightService::FlightService(FlightStatusClient* client, FlightStore* store,
                             const SyncStrategy* strategy, QObject* parent)
    : QObject(parent), m_client(client), m_store(store), m_strategy(strategy)
{
    connect(m_client, &FlightStatusClient::flightsReceived, this, &FlightService::onFlightsReceived);
    connect(m_client, &FlightStatusClient::requestFailed, this, &FlightService::onRequestFailed);

    m_stats.dailyLimit = kDailyLimit;
    loadRequestCounter();

    if (QNetworkInformation::loadDefaultBackend()) {
        auto* info = QNetworkInformation::instance();
        m_wasOffline = (info->reachability() == QNetworkInformation::Reachability::Disconnected);
        connect(info, &QNetworkInformation::reachabilityChanged,
                this, &FlightService::onReachabilityChanged);
    }
}

void FlightService::search(const QString& carrier, int number, QDate date)
{
    m_carrier = carrier;
    m_number = number;
    m_date = date;
    m_syncQueue.clear();

    const QList<Flight> stored = findStored(carrier, number, date);
    if (!stored.isEmpty()
        && !m_strategy->shouldRefresh(stored.first(), QDateTime::currentDateTimeUtc())) {
        ++m_stats.cacheHits;
        emit statsChanged(m_stats);
        emit flightsReady(stored, {}, Source::Fresh);
        return;
    }

    fetchCurrent();
}

void FlightService::refresh(const Flight& flight)
{
    m_carrier = flight.carrier;
    m_number = flight.number;
    m_date = flight.scheduleDate;
    m_syncQueue.clear();

    fetchCurrent();
}

void FlightService::fetchCurrent()
{
    if (isOffline()) {
        qDebug() << "Service: offline, using saved data";
        useStoredOrFail(tr("You are offline."));
        return;
    }
    if (!budgetLeft()) {
        useStoredOrFail(tr("The daily KLM API limit has been reached."));
        return;
    }
    if (m_pending == Pending::Sync) {
        m_searchWaiting = true;
        return;
    }

    m_pending = Pending::Search;
    request(m_carrier, m_number, m_date);
}

void FlightService::request(const QString& carrier, int number, QDate date)
{
    countRequest();
    m_client->searchFlight(carrier, number, date);
}

void FlightService::onFlightsReceived(const QList<Flight>& flights, const QByteArray& rawJson)
{
    m_stats.bytesReceived += rawJson.size();
    emit statsChanged(m_stats);

    bool updated = false;
    for (const auto& flight : flights) {
        if (m_store->load(flight.id)) {
            m_store->save(flight);
            updated = true;
        }
    }
    if (updated)
        emit savedFlightsChanged();

    if (m_pending == Pending::Sync) {
        afterSyncResponse();
        return;
    }

    m_pending = Pending::None;
    emit flightsReady(flights, rawJson, Source::Network);
}

void FlightService::onRequestFailed(FlightStatusClient::Error error, const QString& message)
{
    qDebug() << "Service: request failed:" << message;

    if (m_pending == Pending::Sync) {
        m_syncQueue.clear();
        afterSyncResponse();
        return;
    }

    m_pending = Pending::None;

    const bool canUseStored = (error == FlightStatusClient::Error::Network
                               || error == FlightStatusClient::Error::RateLimited);
    if (!canUseStored) {
        emit searchFailed(message);
        return;
    }
    useStoredOrFail(message);
}

void FlightService::onReachabilityChanged(QNetworkInformation::Reachability reachability)
{
    const bool offline = (reachability == QNetworkInformation::Reachability::Disconnected);

    if (m_wasOffline && !offline) {
        qDebug() << "Service: back online, syncing saved flights";
        QTimer::singleShot(kReconnectDelayMs, this, &FlightService::syncSavedFlights);
    }
    m_wasOffline = offline;
}

void FlightService::syncSavedFlights()
{
    if (m_pending != Pending::None || !m_syncQueue.isEmpty())
        return;

    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QDate yesterday = QDate::currentDate().addDays(-1);

    for (const auto& flight : m_store->all()) {
        const bool recent = (flight.scheduleDate >= yesterday);
        if (recent && m_strategy->shouldRefresh(flight, now))
            m_syncQueue.append(flight);
    }

    qDebug() << "Service: sync" << m_syncQueue.size() << "saved flight(s)";
    syncNext();
}

void FlightService::syncNext()
{
    if (m_pending != Pending::None)
        return;

    if (m_syncQueue.isEmpty() || isOffline() || !budgetLeft(kSyncReserve)) {
        m_syncQueue.clear();
        return;
    }

    const Flight flight = m_syncQueue.takeFirst();
    m_pending = Pending::Sync;
    request(flight.carrier, flight.number, flight.scheduleDate);
}

void FlightService::afterSyncResponse()
{
    m_pending = Pending::None;

    if (m_searchWaiting) {
        m_searchWaiting = false;
        m_syncQueue.clear();
        fetchCurrent();
        return;
    }

    if (!m_syncQueue.isEmpty())
        QTimer::singleShot(kSyncPauseMs, this, &FlightService::syncNext);
}

QList<Flight> FlightService::findStored(const QString& carrier, int number, QDate date) const
{
    QList<Flight> result;
    for (const auto& flight : m_store->all())
        if (flight.carrier == carrier && flight.number == number && flight.scheduleDate == date)
            result.append(flight);
    return result;
}

bool FlightService::isOffline() const
{
    const auto* info = QNetworkInformation::instance();
    return info && info->reachability() == QNetworkInformation::Reachability::Disconnected;
}

bool FlightService::budgetLeft(int reserve) const
{
    const int usedToday = (m_counterDate == QDate::currentDate()) ? m_stats.requestsToday : 0;
    return usedToday + reserve < kDailyLimit;
}

void FlightService::useStoredOrFail(const QString& message)
{
    m_pending = Pending::None;

    const QList<Flight> stored = findStored(m_carrier, m_number, m_date);
    if (stored.isEmpty()) {
        emit searchFailed(message + " " + tr("No saved version of this flight is available."));
        return;
    }
    emit flightsReady(stored, {}, Source::Cache);
}

void FlightService::countRequest()
{
    const QDate today = QDate::currentDate();
    if (m_counterDate != today) {
        m_counterDate = today;
        m_stats.requestsToday = 0;
    }

    ++m_stats.requestsToday;
    saveRequestCounter();
    emit statsChanged(m_stats);
}

void FlightService::loadRequestCounter()
{
    const QSettings settings("FlightCompanion", "FlightCompanion");
    m_counterDate = settings.value("api/requestDate").toDate();
    m_stats.requestsToday = (m_counterDate == QDate::currentDate())
                                ? settings.value("api/requestCount").toInt()
                                : 0;
}

void FlightService::saveRequestCounter() const
{
    QSettings settings("FlightCompanion", "FlightCompanion");
    settings.setValue("api/requestDate", m_counterDate);
    settings.setValue("api/requestCount", m_stats.requestsToday);
}
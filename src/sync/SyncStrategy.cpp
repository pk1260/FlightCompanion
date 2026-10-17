#include "sync/SyncStrategy.h"

#include <limits>

namespace {

qint64 ageSeconds(const Flight& flight, const QDateTime& now)
{
    if (!flight.fetchedAt.isValid())
        return std::numeric_limits<qint64>::max();
    return flight.fetchedAt.secsTo(now);
}

QDateTime departureTime(const Flight& flight)
{
    if (flight.legs.isEmpty())
        return {};
    const auto& departure = flight.legs.first().departure;
    return departure.latest.isValid() ? departure.latest : departure.scheduled;
}

}

bool TimeBasedStrategy::shouldRefresh(const Flight& stored, const QDateTime& now) const
{
    return ageSeconds(stored, now) >= m_ttlSeconds;
}

qint64 StatusBasedStrategy::ttlFor(const Flight& flight, const QDateTime& now)
{
    const QString& status = flight.status;

    if (status == "ARRIVED" || status.contains("CANCEL"))
        return 15 * 60;

    if (status == "DEPARTED" || status.contains("DELAY") || status.contains("BOARD"))
        return 2 * 60;

    const QDateTime departure = departureTime(flight);
    if (departure.isValid() && now.secsTo(departure) <= 3 * 60 * 60)
        return 2 * 60;

    return 10 * 60;
}

bool StatusBasedStrategy::shouldRefresh(const Flight& stored, const QDateTime& now) const
{
    return ageSeconds(stored, now) >= ttlFor(stored, now);
}
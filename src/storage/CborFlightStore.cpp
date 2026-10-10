#include "storage/CborFlightStore.h"

#include <QCborValue>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QSaveFile>

namespace {
constexpr int kFormatVersion = 1;
}

CborFlightStore::CborFlightStore(QString filePath)
    : m_filePath(std::move(filePath))
{
    readFromDisk();
}

bool CborFlightStore::save(const Flight& flight)
{
    if (flight.id.isEmpty())
        return false;

    m_flights.insert(flight.id, flight);
    return writeToDisk();
}

bool CborFlightStore::saveAll(const QList<Flight>& flights)
{
    for (const auto& flight : flights) {
        if (flight.id.isEmpty())
            return false;
        m_flights.insert(flight.id, flight);
    }
    return writeToDisk();
}

std::optional<Flight> CborFlightStore::load(const QString& id) const
{
    const auto it = m_flights.constFind(id);
    if (it == m_flights.cend())
        return std::nullopt;
    return *it;
}

QList<Flight> CborFlightStore::all() const
{
    return m_flights.values();
}

bool CborFlightStore::remove(const QString& id)
{
    if (m_flights.remove(id) == 0)
        return false;
    return writeToDisk();
}

void CborFlightStore::readFromDisk()
{
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly))
        return;

    // CBOR bytes -> CBOR value -> JSON object -> flights
    const QCborValue root = QCborValue::fromCbor(file.readAll());
    const QJsonObject obj = root.toJsonValue().toObject();

    for (const auto& value : obj["flights"].toArray())
        if (auto flight = Flight::fromJson(value.toObject()))
            m_flights.insert(flight->id, *flight);
}

bool CborFlightStore::writeToDisk() const
{
    QDir().mkpath(QFileInfo(m_filePath).absolutePath());

    QJsonArray flightsJson;
    for (const auto& flight : m_flights)
        flightsJson.append(flight.toJson());

    const QJsonObject root{
        {"version", kFormatVersion},
        {"flights", flightsJson},
    };

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly))
        return false;

    // flights -> JSON object -> CBOR value -> CBOR bytes
    file.write(QCborValue::fromJsonValue(root).toCbor());
    return file.commit();
}
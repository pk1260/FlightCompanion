#include "storage/JsonFlightStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace {
constexpr int kFormatVersion = 1;
}

JsonFlightStore::JsonFlightStore(QString filePath)
    : m_filePath(std::move(filePath))
{
    readFromDisk();
}

bool JsonFlightStore::save(const Flight& flight)
{
    if (flight.id.isEmpty())
        return false;

    m_flights.insert(flight.id, flight);   // replaces an existing flight with the same id
    return writeToDisk();
}

bool JsonFlightStore::saveAll(const QList<Flight>& flights)
{
    for (const auto& flight : flights) {
        if (flight.id.isEmpty())
            return false;
        m_flights.insert(flight.id, flight);
    }
    return writeToDisk();
}

std::optional<Flight> JsonFlightStore::load(const QString& id) const
{
    const auto it = m_flights.constFind(id);
    if (it == m_flights.cend())
        return std::nullopt;
    return *it;
}

QList<Flight> JsonFlightStore::all() const
{
    return m_flights.values();
}

bool JsonFlightStore::remove(const QString& id)
{
    if (m_flights.remove(id) == 0)
        return false;   // nothing to remove
    return writeToDisk();
}

void JsonFlightStore::readFromDisk()
{
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly))
        return;   // no file yet: start with an empty store

    const auto doc = QJsonDocument::fromJson(file.readAll());
    for (const auto& value : doc.object()["flights"].toArray())
        if (auto flight = Flight::fromJson(value.toObject()))
            m_flights.insert(flight->id, *flight);
}

bool JsonFlightStore::writeToDisk() const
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

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return file.commit();
}
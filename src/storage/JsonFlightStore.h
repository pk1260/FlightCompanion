#pragma once

#include "storage/FlightStore.h"

#include <QMap>
#include <QString>

// Stores all flights in a single JSON file.
class JsonFlightStore : public FlightStore {
public:
    explicit JsonFlightStore(QString filePath);

    bool save(const Flight& flight) override;
    bool saveAll(const QList<Flight>& flights) override;
    std::optional<Flight> load(const QString& id) const override;
    QList<Flight> all() const override;
    bool remove(const QString& id) override;

private:
    void readFromDisk();
    bool writeToDisk() const;

    QString m_filePath;
    QMap<QString, Flight> m_flights;   // id -> flight
};
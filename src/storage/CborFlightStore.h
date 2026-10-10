#pragma once

#include "storage/FlightStore.h"

#include <QMap>
#include <QString>

class CborFlightStore : public FlightStore {
public:
    explicit CborFlightStore(QString filePath);

    bool save(const Flight& flight) override;
    bool saveAll(const QList<Flight>& flights) override;
    std::optional<Flight> load(const QString& id) const override;
    QList<Flight> all() const override;
    bool remove(const QString& id) override;

private:
    void readFromDisk();
    bool writeToDisk() const;

    QString m_filePath;
    QMap<QString, Flight> m_flights;
};
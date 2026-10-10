#pragma once

#include "storage/FlightStore.h"

#include <QString>

class SqliteFlightStore : public FlightStore {
public:
    explicit SqliteFlightStore(const QString& filePath);
    ~SqliteFlightStore() override;

    SqliteFlightStore(const SqliteFlightStore&) = delete;
    SqliteFlightStore& operator=(const SqliteFlightStore&) = delete;

    bool save(const Flight& flight) override;
    std::optional<Flight> load(const QString& id) const override;
    QList<Flight> all() const override;
    bool remove(const QString& id) override;

    bool isOpen() const;

private:
    bool createTable();

    QString m_connectionName;
};
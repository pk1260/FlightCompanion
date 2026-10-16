#pragma once

#include "amenities/AmenitiesProvider.h"

#include <QString>

class SqliteAmenitiesProvider : public AmenitiesProvider {
public:
    explicit SqliteAmenitiesProvider(const QString& filePath);
    ~SqliteAmenitiesProvider() override;

    SqliteAmenitiesProvider(const SqliteAmenitiesProvider&) = delete;
    SqliteAmenitiesProvider& operator=(const SqliteAmenitiesProvider&) = delete;

    QList<Amenity> amenitiesFor(const QString& aircraftTypeCode,
                                const QString& haul,
                                const QString& cabinClass) const override;
    QList<EntertainmentItem> entertainmentFor(const QString& haul) const override;

    bool isOpen() const;

private:
    bool createTables();
    bool seedIfEmpty();

    QString m_connectionName;
};
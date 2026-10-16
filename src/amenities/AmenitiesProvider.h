#pragma once

#include "model/Amenity.h"

#include <QList>
#include <QString>

class AmenitiesProvider {
public:
    virtual ~AmenitiesProvider() = default;

    virtual QList<Amenity> amenitiesFor(const QString& aircraftTypeCode,
                                        const QString& haul,
                                        const QString& cabinClass) const = 0;

    virtual QList<EntertainmentItem> entertainmentFor(const QString& haul) const = 0;
};

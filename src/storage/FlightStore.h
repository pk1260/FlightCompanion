#pragma once

#include "model/Flight.h"

#include <QList>
#include <QString>
#include <optional>

// What every kind of flight storage must be able to do.
class FlightStore {
public:
    virtual ~FlightStore() = default;

    // Insert a new flight, or replace the existing one with the same id.
    virtual bool save(const Flight& flight) = 0;

    virtual bool saveAll(const QList<Flight>& flights)
    {
        for (const auto& flight : flights)
            if (!save(flight))
                return false;
        return true;
    }

    virtual std::optional<Flight> load(const QString& id) const = 0;
    virtual QList<Flight> all() const = 0;
    virtual bool remove(const QString& id) = 0;
};
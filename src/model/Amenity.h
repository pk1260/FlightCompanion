#pragma once

#include <QString>

struct Amenity {
    QString code;
    QString label;
    QString description;
    QString category;

    bool operator==(const Amenity&) const = default;
};

struct EntertainmentItem {
    QString category;
    QString title;

    bool operator==(const EntertainmentItem&) const = default;
};
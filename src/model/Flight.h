#pragma once

#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

struct FlightStop {
    QString airportCode;
    QString airportName;
    QString city;
    QDateTime scheduled;
    QDateTime latest;
    QString gate;
    QString terminal;
    double latitude = 0.0;
    double longitude = 0.0;
    bool hasLocation = false;

    bool operator==(const FlightStop&) const = default;
};

// One hop from A to B
struct FlightLeg {
    FlightStop departure;
    FlightStop arrival;
    QString status;
    QString aircraftType;
    QString aircraftTypeCode;
    bool wifiEnabled = false;
    QString scheduledDuration;
    QStringList delayReasons;

    bool operator==(const FlightLeg&) const = default;
};

struct Flight {
    QString id;
    QString carrier;
    QString airlineName;
    int number = 0;
    QDate scheduleDate;
    QString status;
    QString statusText;
    QString haul;
    QList<FlightLeg> legs;
    QDateTime fetchedAt;

    bool operator==(const Flight&) const = default;

    // KLM API response -> Flight
    static std::optional<Flight> fromKlmJson(const QJsonObject& obj);

    // Flight <-> our own storage format
    QJsonObject toJson() const;
    static std::optional<Flight> fromJson(const QJsonObject& obj);
};
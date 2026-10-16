#include "model/Flight.h"

#include <QJsonArray>

namespace {

QDateTime parseTime(const QJsonValue& value)
{
    return QDateTime::fromString(value.toString(), Qt::ISODateWithMs);
}

QString timeToString(const QDateTime& time)
{
    return time.toString(Qt::ISODateWithMs);
}

FlightStop parseKlmStop(const QJsonObject& info)
{
    const auto airport = info["airport"].toObject();
    const auto times = info["times"].toObject();
    const auto places = airport["places"].toObject();

    FlightStop stop;
    stop.airportCode = airport["code"].toString();
    stop.airportName = airport["nameLangTranl"].toString();
    stop.city        = airport["city"].toObject()["nameLangTranl"].toString();
    stop.scheduled   = parseTime(times["scheduled"]);
    stop.latest      = parseTime(times["latestPublished"]);
    stop.terminal    = places["terminalCode"].toString();

    const auto gates = places["gateNumber"].toArray();
    if (!gates.isEmpty())
        stop.gate = gates.first().toString();

    const auto location = airport["location"].toObject();
    if (location.contains("latitude") && location.contains("longitude")) {
        stop.latitude = location["latitude"].toDouble();
        stop.longitude = location["longitude"].toDouble();
        stop.hasLocation = true;
    }

    return stop;
}

FlightLeg parseKlmLeg(const QJsonObject& leg)
{
    const auto aircraft = leg["aircraft"].toObject();

    FlightLeg result;
    result.departure         = parseKlmStop(leg["departureInformation"].toObject());
    result.arrival           = parseKlmStop(leg["arrivalInformation"].toObject());
    result.status            = leg["legStatusPublic"].toString();
    result.aircraftType      = aircraft["typeName"].toString();
    result.aircraftTypeCode  = aircraft["typeCode"].toString();
    result.wifiEnabled       = aircraft["wifiEnabled"].toString() == "Y";
    result.scheduledDuration = leg["scheduledFlightDuration"].toString();

    const auto delays = leg["irregularity"].toObject()["delayReasonPublicLangTransl"].toArray();
    for (const auto& reason : delays)
        result.delayReasons << reason.toString();

    return result;
}

QJsonObject stopToJson(const FlightStop& stop)
{
    QJsonObject obj{
        {"airportCode", stop.airportCode},
        {"airportName", stop.airportName},
        {"city",        stop.city},
        {"scheduled",   timeToString(stop.scheduled)},
        {"latest",      timeToString(stop.latest)},
        {"gate",        stop.gate},
        {"terminal",    stop.terminal},
    };

    if (stop.hasLocation) {
        obj["latitude"] = stop.latitude;
        obj["longitude"] = stop.longitude;
    }
    return obj;
}

FlightStop stopFromJson(const QJsonObject& obj)
{
    FlightStop stop;
    stop.airportCode = obj["airportCode"].toString();
    stop.airportName = obj["airportName"].toString();
    stop.city        = obj["city"].toString();
    stop.scheduled   = parseTime(obj["scheduled"]);
    stop.latest      = parseTime(obj["latest"]);
    stop.gate        = obj["gate"].toString();
    stop.terminal    = obj["terminal"].toString();

    if (obj.contains("latitude") && obj.contains("longitude")) {
        stop.latitude = obj["latitude"].toDouble();
        stop.longitude = obj["longitude"].toDouble();
        stop.hasLocation = true;
    }
    
    return stop;
}

QJsonObject legToJson(const FlightLeg& leg)
{
    return {
        {"departure",         stopToJson(leg.departure)},
        {"arrival",           stopToJson(leg.arrival)},
        {"status",            leg.status},
        {"aircraftType",      leg.aircraftType},
        {"aircraftTypeCode",  leg.aircraftTypeCode},
        {"wifiEnabled",       leg.wifiEnabled},
        {"scheduledDuration", leg.scheduledDuration},
        {"delayReasons",      QJsonArray::fromStringList(leg.delayReasons)},
    };
}

FlightLeg legFromJson(const QJsonObject& obj)
{
    FlightLeg leg;
    leg.departure         = stopFromJson(obj["departure"].toObject());
    leg.arrival           = stopFromJson(obj["arrival"].toObject());
    leg.status            = obj["status"].toString();
    leg.aircraftType      = obj["aircraftType"].toString();
    leg.aircraftTypeCode  = obj["aircraftTypeCode"].toString();
    leg.wifiEnabled       = obj["wifiEnabled"].toBool();
    leg.scheduledDuration = obj["scheduledDuration"].toString();

    for (const auto& reason : obj["delayReasons"].toArray())
        leg.delayReasons << reason.toString();

    return leg;
}

}

std::optional<Flight> Flight::fromKlmJson(const QJsonObject& obj)
{
    if (!obj.contains("id"))
        return std::nullopt;

    const auto airline = obj["airline"].toObject();

    Flight flight;
    flight.id           = obj["id"].toString();
    flight.carrier      = airline["code"].toString();
    flight.airlineName  = airline["name"].toString();
    flight.number       = obj["flightNumber"].toInt();
    flight.scheduleDate = QDate::fromString(obj["flightScheduleDate"].toString(), Qt::ISODate);
    flight.status       = obj["flightStatusPublic"].toString();
    flight.statusText   = obj["flightStatusPublicLangTransl"].toString();
    flight.haul         = obj["haul"].toString();
    flight.fetchedAt    = QDateTime::currentDateTimeUtc();

    for (const auto& legValue : obj["flightLegs"].toArray())
        flight.legs.append(parseKlmLeg(legValue.toObject()));

    return flight;
}

QJsonObject Flight::toJson() const
{
    QJsonArray legsJson;
    for (const auto& leg : legs)
        legsJson.append(legToJson(leg));

    return {
        {"id",           id},
        {"carrier",      carrier},
        {"airlineName",  airlineName},
        {"number",       number},
        {"scheduleDate", scheduleDate.toString(Qt::ISODate)},
        {"status",       status},
        {"statusText",   statusText},
        {"haul",         haul},
        {"fetchedAt",    timeToString(fetchedAt)},
        {"legs",         legsJson},
    };
}

std::optional<Flight> Flight::fromJson(const QJsonObject& obj)
{
    if (!obj.contains("id"))
        return std::nullopt;

    Flight flight;
    flight.id           = obj["id"].toString();
    flight.carrier      = obj["carrier"].toString();
    flight.airlineName  = obj["airlineName"].toString();
    flight.number       = obj["number"].toInt();
    flight.scheduleDate = QDate::fromString(obj["scheduleDate"].toString(), Qt::ISODate);
    flight.status       = obj["status"].toString();
    flight.statusText   = obj["statusText"].toString();
    flight.haul         = obj["haul"].toString();
    flight.fetchedAt    = parseTime(obj["fetchedAt"]);

    for (const auto& legValue : obj["legs"].toArray())
        flight.legs.append(legFromJson(legValue.toObject()));

    return flight;
}
#include "model/Weather.h"

#include <QJsonArray>
#include <QTimeZone>

#include <cstdlib>
#include <limits>

std::optional<WeatherReport> WeatherReport::fromOpenMeteoJson(const QJsonObject& json,
                                                              const QString& locationKey)
{
    const auto current = json["current"].toObject();
    if (current.isEmpty())
        return std::nullopt;

    const QTimeZone zone(json["utc_offset_seconds"].toInt());
    const auto localTime = [&zone](const QJsonValue& value) {
        const QDateTime parsed = QDateTime::fromString(value.toString(), Qt::ISODate);
        return QDateTime(parsed.date(), parsed.time(), zone);
    };

    WeatherReport report;
    report.locationKey = locationKey;
    report.temperature = current["temperature_2m"].toDouble();
    report.windSpeed = current["wind_speed_10m"].toDouble();
    report.weatherCode = current["weather_code"].toInt(-1);

    const auto hourly = json["hourly"].toObject();
    const auto hourTimes = hourly["time"].toArray();
    const auto hourTemps = hourly["temperature_2m"].toArray();
    const auto hourCodes = hourly["weather_code"].toArray();
    const auto hourRain = hourly["precipitation_probability"].toArray();

    for (qsizetype i = 0; i < hourTimes.size(); ++i) {
        report.hourly.append({
            .time = localTime(hourTimes[i]),
            .temperature = hourTemps[i].toDouble(),
            .weatherCode = hourCodes[i].toInt(-1),
            .precipitationProbability = hourRain[i].toInt(),
        });
    }

    const auto daily = json["daily"].toObject();
    const auto dayDates = daily["time"].toArray();
    const auto dayCodes = daily["weather_code"].toArray();
    const auto dayMax = daily["temperature_2m_max"].toArray();
    const auto dayMin = daily["temperature_2m_min"].toArray();
    const auto daySunrise = daily["sunrise"].toArray();
    const auto daySunset = daily["sunset"].toArray();

    for (qsizetype i = 0; i < dayDates.size(); ++i) {
        report.daily.append({
            .date = QDate::fromString(dayDates[i].toString(), Qt::ISODate),
            .minTemperature = dayMin[i].toDouble(),
            .maxTemperature = dayMax[i].toDouble(),
            .weatherCode = dayCodes[i].toInt(-1),
            .sunrise = localTime(daySunrise[i]),
            .sunset = localTime(daySunset[i]),
        });
    }

    return report;
}

std::optional<HourlyWeather> WeatherReport::hourAt(const QDateTime& moment) const
{
    std::optional<HourlyWeather> best;
    qint64 bestDistance = std::numeric_limits<qint64>::max();

    for (const auto& hour : hourly) {
        const qint64 distance = std::llabs(hour.time.secsTo(moment));
        if (distance < bestDistance) {
            best = hour;
            bestDistance = distance;
        }
    }

    if (!best || bestDistance > 60 * 60)
        return std::nullopt;
    return best;
}

std::optional<DailyWeather> WeatherReport::dayOf(const QDate& date) const
{
    for (const auto& day : daily)
        if (day.date == date)
            return day;
    return std::nullopt;
}

WeatherDescription describeWeather(int code)
{
    if (code == 0)                return {"☀️", "Clear sky"};
    if (code == 1)                return {"🌤", "Mainly clear"};
    if (code == 2)                return {"⛅", "Partly cloudy"};
    if (code == 3)                return {"☁️", "Overcast"};
    if (code == 45 || code == 48) return {"🌫", "Fog"};
    if (code >= 51 && code <= 57) return {"🌦", "Drizzle"};
    if (code >= 61 && code <= 67) return {"🌧", "Rain"};
    if (code >= 71 && code <= 77) return {"❄️", "Snow"};
    if (code >= 80 && code <= 82) return {"🌦", "Rain showers"};
    if (code == 85 || code == 86) return {"🌨", "Snow showers"};
    if (code >= 95 && code <= 99) return {"⛈", "Thunderstorm"};
    return {"", "Unknown"};
}
#pragma once

#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <optional>

struct HourlyWeather {
    QDateTime time;
    double temperature = 0.0;
    int weatherCode = -1;
    int precipitationProbability = 0;

    bool operator==(const HourlyWeather&) const = default;
};

struct DailyWeather {
    QDate date;
    double minTemperature = 0.0;
    double maxTemperature = 0.0;
    int weatherCode = -1;
    QDateTime sunrise;
    QDateTime sunset;

    bool operator==(const DailyWeather&) const = default;
};

struct WeatherReport {
    QString locationKey;
    double temperature = 0.0;
    double windSpeed = 0.0;
    int weatherCode = -1;
    QList<HourlyWeather> hourly;
    QList<DailyWeather> daily;
    QDateTime fetchedAt;

    static std::optional<WeatherReport> fromOpenMeteoJson(const QJsonObject& json,
                                                          const QString& locationKey);

    std::optional<HourlyWeather> hourAt(const QDateTime& moment) const;

    std::optional<DailyWeather> dayOf(const QDate& date) const;
};

struct WeatherDescription {
    QString icon;
    QString text;
};

WeatherDescription describeWeather(int weatherCode);
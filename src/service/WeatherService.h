#pragma once

#include "model/Flight.h"
#include "model/Weather.h"

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <optional>

class WeatherClient;

class WeatherService : public QObject {
    Q_OBJECT
public:
    enum class Source {
        Network,
        Fresh,
        Cache,
    };

    WeatherService(WeatherClient* client, QString cachePath, QObject* parent = nullptr);

    void weatherFor(const FlightStop& destination);

signals:
    void weatherReady(const WeatherReport& report, WeatherService::Source source);
    void weatherFailed(const QString& locationKey, const QString& message);

private:
    void onWeatherReceived(const QString& locationKey, const QJsonObject& json);
    void onWeatherFailed(const QString& locationKey, const QString& message);

    std::optional<WeatherReport> cached(const QString& locationKey) const;
    void readCache();
    bool writeCache() const;

    WeatherClient* m_client;
    QString m_cachePath;
    QJsonObject m_cache;
    QString m_requestedKey;
};
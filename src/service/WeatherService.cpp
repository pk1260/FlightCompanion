#include "service/WeatherService.h"
#include "api/WeatherClient.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QNetworkInformation>
#include <QSaveFile>

namespace {

constexpr qint64 kWeatherTtlSeconds = 30 * 60;

bool isOffline()
{
    const auto* info = QNetworkInformation::instance();
    return info && info->reachability() == QNetworkInformation::Reachability::Disconnected;
}

}

WeatherService::WeatherService(WeatherClient* client, QString cachePath, QObject* parent)
    : QObject(parent), m_client(client), m_cachePath(std::move(cachePath))
{
    connect(m_client, &WeatherClient::weatherReceived, this, &WeatherService::onWeatherReceived);
    connect(m_client, &WeatherClient::weatherFailed, this, &WeatherService::onWeatherFailed);

    QNetworkInformation::loadDefaultBackend();
    readCache();
}

void WeatherService::weatherFor(const FlightStop& destination)
{
    const QString key = destination.airportCode;
    m_requestedKey = key;

    if (!destination.hasLocation) {
        emit weatherFailed(key, tr("The location of this airport is not known."));
        return;
    }

    const auto stored = cached(key);
    const bool fresh = stored && stored->fetchedAt.isValid()
                       && stored->fetchedAt.secsTo(QDateTime::currentDateTimeUtc()) < kWeatherTtlSeconds;
    if (fresh) {
        emit weatherReady(*stored, Source::Fresh);
        return;
    }

    if (isOffline()) {
        if (stored)
            emit weatherReady(*stored, Source::Cache);
        else
            emit weatherFailed(key, tr("You are offline, and no saved weather is available."));
        return;
    }

    m_client->fetch(key, destination.latitude, destination.longitude);
}

void WeatherService::onWeatherReceived(const QString& locationKey, const QJsonObject& json)
{
    m_cache[locationKey] = QJsonObject{
        {"fetchedAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {"response", json},
    };
    writeCache();

    if (locationKey != m_requestedKey)
        return;

    if (const auto report = cached(locationKey))
        emit weatherReady(*report, Source::Network);
    else
        emit weatherFailed(locationKey, tr("The weather service sent an invalid response."));
}

void WeatherService::onWeatherFailed(const QString& locationKey, const QString& message)
{
    if (locationKey != m_requestedKey)
        return;

    if (const auto stored = cached(locationKey)) {
        emit weatherReady(*stored, Source::Cache);
        return;
    }
    emit weatherFailed(locationKey, message);
}

std::optional<WeatherReport> WeatherService::cached(const QString& locationKey) const
{
    const QJsonObject entry = m_cache.value(locationKey).toObject();
    if (entry.isEmpty())
        return std::nullopt;

    auto report = WeatherReport::fromOpenMeteoJson(entry["response"].toObject(), locationKey);
    if (report)
        report->fetchedAt = QDateTime::fromString(entry["fetchedAt"].toString(), Qt::ISODateWithMs);
    return report;
}

void WeatherService::readCache()
{
    QFile file(m_cachePath);
    if (!file.open(QIODevice::ReadOnly))
        return;
    m_cache = QJsonDocument::fromJson(file.readAll()).object();
}

bool WeatherService::writeCache() const
{
    QDir().mkpath(QFileInfo(m_cachePath).absolutePath());

    QSaveFile file(m_cachePath);
    if (!file.open(QIODevice::WriteOnly))
        return false;

    file.write(QJsonDocument(m_cache).toJson(QJsonDocument::Compact));
    return file.commit();
}
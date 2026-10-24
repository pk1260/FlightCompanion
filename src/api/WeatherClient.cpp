#include "api/WeatherClient.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

namespace {
const QString kBaseUrl = QStringLiteral("https://api.open-meteo.com/v1/forecast");
constexpr int kTimeoutMs = 15000;
}

WeatherClient::WeatherClient(QObject* parent)
    : QObject(parent)
{
}

void WeatherClient::fetch(const QString& locationKey, double latitude, double longitude)
{
    QUrlQuery query;
    query.addQueryItem("latitude", QString::number(latitude, 'f', 4));
    query.addQueryItem("longitude", QString::number(longitude, 'f', 4));
    query.addQueryItem("current", "temperature_2m,weather_code,wind_speed_10m");
    query.addQueryItem("hourly", "temperature_2m,weather_code,precipitation_probability");
    query.addQueryItem("daily", "weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset");
    query.addQueryItem("timezone", "auto");
    query.addQueryItem("forecast_days", "4");

    QUrl url(kBaseUrl);
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setTransferTimeout(kTimeoutMs);

    QNetworkReply* reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, locationKey] {
        handleReply(reply, locationKey);
    });
}

void WeatherClient::handleReply(QNetworkReply* reply, const QString& locationKey)
{
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit weatherFailed(locationKey, tr("The weather could not be loaded."));
        return;
    }

    const auto doc = QJsonDocument::fromJson(reply->readAll());
    if (!doc.isObject()) {
        emit weatherFailed(locationKey, tr("The weather service sent an invalid response."));
        return;
    }

    emit weatherReceived(locationKey, doc.object());
}
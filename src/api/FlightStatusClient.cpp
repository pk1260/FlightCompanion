#include "api/FlightStatusClient.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

namespace {
const QString kBaseUrl = QStringLiteral("https://api.airfranceklm.com/opendata/flightstatus");
constexpr int kTimeoutMs = 15000;
}

FlightStatusClient::FlightStatusClient(QString apiKey, QObject* parent)
    : QObject(parent), m_apiKey(std::move(apiKey))
{
}

void FlightStatusClient::searchFlight(const QString& carrier, int flightNumber, QDate date)
{
    const QString day = date.toString(Qt::ISODate);

    QUrlQuery query;
    query.addQueryItem("startRange", day + "T00:00:00.000Z");
    query.addQueryItem("endRange", day + "T23:59:59.000Z");
    query.addQueryItem("carrierCode", carrier);
    query.addQueryItem("flightNumber", QString::number(flightNumber));

    QUrl url(kBaseUrl);
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setRawHeader("API-Key", m_apiKey.toUtf8());
    request.setRawHeader("Accept", "application/hal+json");
    request.setTransferTimeout(kTimeoutMs);

    QElapsedTimer timer;
    timer.start();

    QNetworkReply* reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, timer] {
        qDebug() << "Request took" << timer.elapsed() << "ms";
        handleReply(reply);
    });
}

void FlightStatusClient::handleReply(QNetworkReply* reply)
{
    reply->deleteLater();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    qDebug() << "HTTP" << status << reply->url().toString();

    if (status == 0) {
        emit requestFailed(Error::Network,
            tr("Cannot reach the KLM API. Check your internet connection."));
        return;
    }
    if (status == 401 || status == 403) {
        const QByteArray body = reply->readAll();

        if (body.contains("Over Rate")) {
            emit requestFailed(Error::RateLimited,
                               tr("The KLM API has reached its daily limit. Try again tomorrow."));
            return;
        }
        if (body.contains("Over Qps")) {
            emit requestFailed(Error::RateLimited,
                               tr("Too many requests per second. Please wait a moment."));
            return;
        }

        emit requestFailed(Error::Unauthorized,
                           tr("The KLM API refused the request. Check your API key."));
        return;
    }
    if (status == 404) {
        emit flightsReceived({}, reply->readAll());
        return;
    }
    if (status == 429) {
        emit requestFailed(Error::RateLimited,
            tr("Too many requests to the KLM API. Please wait a moment and try again."));
        return;
    }
    if (status != 200) {
        emit requestFailed(Error::Server,
            tr("The KLM API returned an unexpected error (HTTP %1).").arg(status));
        return;
    }

    const QByteArray body = reply->readAll();
    QJsonParseError parseError;
    const auto doc = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        emit requestFailed(Error::InvalidResponse, tr("The KLM API sent an invalid response."));
        return;
    }

    QList<Flight> flights;
    for (const auto& value : doc.object()["operationalFlights"].toArray())
        if (auto flight = Flight::fromKlmJson(value.toObject()))
            flights.append(*flight);

    emit flightsReceived(flights, body);
}
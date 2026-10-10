#pragma once

#include "model/Flight.h"

#include <QByteArray>
#include <QDate>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

class QNetworkReply;

class FlightStatusClient : public QObject {
    Q_OBJECT
public:
    enum class Error {
        Network,
        Unauthorized,
        RateLimited,
        Server,
        InvalidResponse,
    };

    explicit FlightStatusClient(QString apiKey, QObject* parent = nullptr);

    void searchFlight(const QString& carrier, int flightNumber, QDate date);

signals:
    void flightsReceived(const QList<Flight>& flights, const QByteArray& rawJson);
    void requestFailed(FlightStatusClient::Error error, const QString& message);

private:
    void handleReply(QNetworkReply* reply);

    QNetworkAccessManager m_network;
    QString m_apiKey;
};
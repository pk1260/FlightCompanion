#pragma once

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

class QNetworkReply;

class WeatherClient : public QObject {
    Q_OBJECT
public:
    explicit WeatherClient(QObject* parent = nullptr);

    void fetch(const QString& locationKey, double latitude, double longitude);

signals:
    void weatherReceived(const QString& locationKey, const QJsonObject& json);
    void weatherFailed(const QString& locationKey, const QString& message);

private:
    void handleReply(QNetworkReply* reply, const QString& locationKey);

    QNetworkAccessManager m_network;
};
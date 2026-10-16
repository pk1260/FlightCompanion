#pragma once

#include "model/Flight.h"

#include <QList>
#include <QPointF>
#include <QString>
#include <QWidget>

class FlightMapWidget : public QWidget {
    Q_OBJECT
public:
    explicit FlightMapWidget(QWidget* parent = nullptr);

    void setFlight(const Flight& flight);
    void clear();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    struct Airport {
        QString code;
        QPointF lonLat;
    };

    QList<Airport> m_airports;
    QList<QList<QPointF>> m_routes;
    double m_distanceKm = 0.0;
};
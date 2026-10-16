#include "ui/FlightMapWidget.h"

#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPolygonF>
#include <QRectF>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kEarthRadiusKm = 6371.0;
constexpr int kSegments = 64;

struct Vec3 {
    double x, y, z;
};

Vec3 toVector(const QPointF& lonLat)
{
    const double lat = qDegreesToRadians(lonLat.y());
    const double lon = qDegreesToRadians(lonLat.x());
    return {std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)};
}

QPointF toLonLat(const Vec3& v)
{
    const double lat = std::atan2(v.z, std::sqrt(v.x * v.x + v.y * v.y));
    const double lon = std::atan2(v.y, v.x);
    return {qRadiansToDegrees(lon), qRadiansToDegrees(lat)};
}

double angleBetween(const Vec3& a, const Vec3& b)
{
    const double dot = std::clamp(a.x * b.x + a.y * b.y + a.z * b.z, -1.0, 1.0);
    return std::acos(dot);
}

QList<QPointF> greatCircle(const QPointF& from, const QPointF& to)
{
    const Vec3 a = toVector(from);
    const Vec3 b = toVector(to);
    const double d = angleBetween(a, b);

    QList<QPointF> points;
    if (d < 1e-9) {
        points << from << to;
        return points;
    }

    double previousLon = from.x();
    for (int i = 0; i <= kSegments; ++i) {
        const double f = double(i) / kSegments;
        const double wa = std::sin((1 - f) * d) / std::sin(d);
        const double wb = std::sin(f * d) / std::sin(d);
        QPointF p = toLonLat({wa * a.x + wb * b.x, wa * a.y + wb * b.y, wa * a.z + wb * b.z});

        while (p.x() - previousLon > 180)
            p.rx() -= 360;
        while (p.x() - previousLon < -180)
            p.rx() += 360;
        previousLon = p.x();

        points << p;
    }
    return points;
}

const QList<QPolygonF>& worldLand()
{
    static const QList<QPolygonF> land = [] {
        QList<QPolygonF> polygons;

        QFile file(":/maps/ne_110m_land.geojson");
        if (!file.open(QIODevice::ReadOnly))
            return polygons;

        const auto features = QJsonDocument::fromJson(file.readAll())
                                  .object()["features"].toArray();

        const auto addRing = [&](const QJsonArray& ring) {
            QPolygonF polygon;
            polygon.reserve(ring.size());
            for (const auto& point : ring) {
                const auto pair = point.toArray();
                polygon << QPointF(pair[0].toDouble(), pair[1].toDouble());
            }
            polygons << polygon;
        };

        for (const auto& featureValue : features) {
            const auto geometry = featureValue.toObject()["geometry"].toObject();
            const QString type = geometry["type"].toString();
            const auto coordinates = geometry["coordinates"].toArray();

            if (type == "Polygon") {
                addRing(coordinates.first().toArray());
            } else if (type == "MultiPolygon") {
                for (const auto& polygonValue : coordinates)
                    addRing(polygonValue.toArray().first().toArray());
            }
        }
        return polygons;
    }();

    return land;
}

}

FlightMapWidget::FlightMapWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(240);
}

void FlightMapWidget::setFlight(const Flight& flight)
{
    clear();

    for (const auto& leg : flight.legs) {
        if (!leg.departure.hasLocation || !leg.arrival.hasLocation)
            continue;

        const QPointF from(leg.departure.longitude, leg.departure.latitude);
        const QPointF to(leg.arrival.longitude, leg.arrival.latitude);

        m_routes << greatCircle(from, to);
        m_distanceKm += angleBetween(toVector(from), toVector(to)) * kEarthRadiusKm;

        if (m_airports.isEmpty())
            m_airports << Airport{leg.departure.airportCode, from};
        m_airports << Airport{leg.arrival.airportCode, m_routes.last().last()};
    }

    update();
}

void FlightMapWidget::clear()
{
    m_airports.clear();
    m_routes.clear();
    m_distanceKm = 0.0;
    update();
}

void FlightMapWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor("#dfe8f3"));

    double minLon = -180, maxLon = 180, minLat = -60, maxLat = 85;
    if (!m_routes.isEmpty()) {
        minLon = 1e9; maxLon = -1e9; minLat = 1e9; maxLat = -1e9;
        for (const auto& route : m_routes) {
            for (const auto& p : route) {
                minLon = std::min(minLon, p.x());
                maxLon = std::max(maxLon, p.x());
                minLat = std::min(minLat, p.y());
                maxLat = std::max(maxLat, p.y());
            }
        }
        const double padLon = std::max(8.0, (maxLon - minLon) * 0.25);
        const double padLat = std::max(6.0, (maxLat - minLat) * 0.25);
        minLon -= padLon;
        maxLon += padLon;
        minLat -= padLat;
        maxLat += padLat;
    }

    const double scale = std::min(width() / (maxLon - minLon), height() / (maxLat - minLat));
    const double offsetX = (width() - (maxLon - minLon) * scale) / 2;
    const double offsetY = (height() - (maxLat - minLat) * scale) / 2;

    const auto project = [&](const QPointF& lonLat) {
        return QPointF(offsetX + (lonLat.x() - minLon) * scale,
                       offsetY + (maxLat - lonLat.y()) * scale);
    };

    const QRectF view(minLon, minLat, maxLon - minLon, maxLat - minLat);
    painter.setPen(QPen(QColor("#c7d2df"), 1));
    painter.setBrush(QColor("#fbfcfd"));
    for (double shift : {-360.0, 0.0, 360.0}) {
        for (const auto& land : worldLand()) {
            if (!land.boundingRect().translated(shift, 0).intersects(view))
                continue;

            QPolygonF onScreen;
            onScreen.reserve(land.size());
            for (const auto& p : land)
                onScreen << project({p.x() + shift, p.y()});
            painter.drawPolygon(onScreen);
        }
    }

    if (m_routes.isEmpty()) {
        painter.setPen(QColor("#5b6b7f"));
        painter.drawText(rect().adjusted(12, 8, -12, -8), Qt::AlignBottom | Qt::AlignHCenter,
                         tr("No route to show. Search a flight, or save it again to store "
                            "airport locations."));
        return;
    }

    QPen routePen(QColor("#1f6feb"), 3);
    routePen.setCapStyle(Qt::RoundCap);
    painter.setPen(routePen);
    painter.setBrush(Qt::NoBrush);
    for (const auto& route : m_routes) {
        QPainterPath path(project(route.first()));
        for (qsizetype i = 1; i < route.size(); ++i)
            path.lineTo(project(route[i]));
        painter.drawPath(path);
    }

    QFont labelFont = font();
    labelFont.setBold(true);
    labelFont.setPointSize(labelFont.pointSize() + 2);
    painter.setFont(labelFont);
    for (const auto& airport : m_airports) {
        const QPointF p = project(airport.lonLat);
        painter.setPen(QPen(Qt::white, 2));
        painter.setBrush(QColor("#0b2545"));
        painter.drawEllipse(p, 6, 6);
        painter.setPen(QColor("#0b2545"));
        painter.drawText(p + QPointF(10, -8), airport.code);
    }

    painter.setFont(font());
    painter.setPen(QColor("#5b6b7f"));
    painter.drawText(rect().adjusted(12, 8, -12, -8), Qt::AlignBottom | Qt::AlignLeft,
                     tr("Great-circle distance: %1 km").arg(qRound(m_distanceKm)));
}
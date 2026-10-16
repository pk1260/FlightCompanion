#include "model/Flight.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtTest>

class TestFlight : public QObject {
    Q_OBJECT

private slots:
    void parsesKlmResponse();
    void roundTripsThroughOwnJson();

private:
    static Flight loadKl1001();
};

Flight TestFlight::loadKl1001()
{
    QFile file(QStringLiteral(TESTDATA_DIR "/kl1001_2026-06-06.json"));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("Cannot open test data file");

    const auto doc = QJsonDocument::fromJson(file.readAll());
    const auto first = doc.object()["operationalFlights"].toArray().first().toObject();

    const auto flight = Flight::fromKlmJson(first);
    if (!flight)
        qFatal("Test data could not be parsed");

    return *flight;
}

void TestFlight::parsesKlmResponse()
{
    const Flight flight = loadKl1001();

    QCOMPARE(flight.id, QString("20260606+KL+1001"));
    QCOMPARE(flight.carrier, QString("KL"));
    QCOMPARE(flight.number, 1001);
    QCOMPARE(flight.haul, QString("MEDIUM"));
    QCOMPARE(flight.legs.size(), 1);

    const auto& leg = flight.legs.first();
    QCOMPARE(leg.departure.airportCode, QString("AMS"));
    QCOMPARE(leg.departure.gate, QString("D25"));
    QCOMPARE(leg.arrival.airportCode, QString("LHR"));
    QVERIFY(leg.arrival.gate.isEmpty());
    QVERIFY(leg.departure.latest.isValid());
    QCOMPARE(leg.aircraftTypeCode, QString("32Q"));
    QVERIFY(leg.wifiEnabled);
    QCOMPARE(leg.delayReasons.size(), 1);

    QVERIFY(leg.departure.hasLocation);
    QCOMPARE(leg.departure.latitude, 52.3083);
    QCOMPARE(leg.departure.longitude, 4.7681);
    QVERIFY(leg.arrival.hasLocation);
    QCOMPARE(leg.arrival.latitude, 51.4714);
    QCOMPARE(leg.arrival.longitude, -0.4528);
}

void TestFlight::roundTripsThroughOwnJson()
{
    const Flight original = loadKl1001();

    const auto restored = Flight::fromJson(original.toJson());

    QVERIFY(restored.has_value());
    QVERIFY(*restored == original);
}

QTEST_APPLESS_MAIN(TestFlight)
#include "test_flight.moc"
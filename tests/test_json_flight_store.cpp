#include "storage/JsonFlightStore.h"

#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>
#include <memory>

namespace {

Flight makeFlight(const QString& id, const QString& status = "ON_TIME")
{
    Flight flight;
    flight.id = id;
    flight.carrier = "KL";
    flight.number = 1001;
    flight.scheduleDate = QDate(2026, 6, 6);
    flight.status = status;
    flight.fetchedAt = QDateTime(QDate(2026, 6, 6), QTime(8, 0), QTimeZone::UTC);

    FlightLeg leg;
    leg.departure.airportCode = "AMS";
    leg.arrival.airportCode = "LHR";
    flight.legs.append(leg);

    return flight;
}

} // namespace

class TestJsonFlightStore : public QObject {
    Q_OBJECT

private slots:
    void init();

    void startsEmptyWhenFileIsMissing();
    void savesAndLoadsFlight();
    void saveUpdatesExistingFlight();
    void persistsAcrossInstances();
    void removesFlight();
    void loadReturnsNothingForUnknownId();

private:
    QString storePath() const { return m_tempDir->filePath("flights.json"); }

    std::unique_ptr<QTemporaryDir> m_tempDir;
};

void TestJsonFlightStore::init()
{
    // Runs before every test: a fresh, empty folder each time
    m_tempDir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_tempDir->isValid());
}

void TestJsonFlightStore::startsEmptyWhenFileIsMissing()
{
    JsonFlightStore store(storePath());
    QVERIFY(store.all().isEmpty());
}

void TestJsonFlightStore::savesAndLoadsFlight()
{
    JsonFlightStore store(storePath());
    const Flight original = makeFlight("20260606+KL+1001");

    QVERIFY(store.save(original));

    const auto loaded = store.load(original.id);
    QVERIFY(loaded.has_value());
    QVERIFY(*loaded == original);
}

void TestJsonFlightStore::saveUpdatesExistingFlight()
{
    JsonFlightStore store(storePath());
    store.save(makeFlight("20260606+KL+1001", "ON_TIME"));
    store.save(makeFlight("20260606+KL+1001", "DELAYED"));

    QCOMPARE(store.all().size(), 1);
    QCOMPARE(store.load("20260606+KL+1001")->status, QString("DELAYED"));
}

void TestJsonFlightStore::persistsAcrossInstances()
{
    const Flight original = makeFlight("20260606+KL+1001");
    {
        JsonFlightStore store(storePath());
        store.save(original);
    }   // store is destroyed here, like closing the app

    JsonFlightStore reopened(storePath());
    const auto loaded = reopened.load(original.id);
    QVERIFY(loaded.has_value());
    QVERIFY(*loaded == original);
}

void TestJsonFlightStore::removesFlight()
{
    JsonFlightStore store(storePath());
    store.save(makeFlight("20260606+KL+1001"));
    store.save(makeFlight("20260606+KL+1002"));

    QVERIFY(store.remove("20260606+KL+1001"));
    QCOMPARE(store.all().size(), 1);
    QVERIFY(!store.load("20260606+KL+1001").has_value());
    QVERIFY(!store.remove("20260606+KL+1001"));   // already gone
}

void TestJsonFlightStore::loadReturnsNothingForUnknownId()
{
    JsonFlightStore store(storePath());
    QVERIFY(!store.load("does-not-exist").has_value());
}

QTEST_APPLESS_MAIN(TestJsonFlightStore)
#include "test_json_flight_store.moc"
#include "storage/SqliteFlightStore.h"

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

}

class TestSqliteFlightStore : public QObject {
    Q_OBJECT

private slots:
    void init();

    void opensDatabase();
    void startsEmptyWhenFileIsMissing();
    void savesAndLoadsFlight();
    void saveUpdatesExistingFlight();
    void persistsAcrossInstances();
    void removesFlight();
    void loadReturnsNothingForUnknownId();

private:
    QString storePath() const { return m_tempDir->filePath("flights.db"); }

    std::unique_ptr<QTemporaryDir> m_tempDir;
};

void TestSqliteFlightStore::init()
{
    m_tempDir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_tempDir->isValid());
}

void TestSqliteFlightStore::opensDatabase()
{
    SqliteFlightStore store(storePath());
    QVERIFY(store.isOpen());
}

void TestSqliteFlightStore::startsEmptyWhenFileIsMissing()
{
    SqliteFlightStore store(storePath());
    QVERIFY(store.all().isEmpty());
}

void TestSqliteFlightStore::savesAndLoadsFlight()
{
    SqliteFlightStore store(storePath());
    const Flight original = makeFlight("20260606+KL+1001");

    QVERIFY(store.save(original));

    const auto loaded = store.load(original.id);
    QVERIFY(loaded.has_value());
    QVERIFY(*loaded == original);
}

void TestSqliteFlightStore::saveUpdatesExistingFlight()
{
    SqliteFlightStore store(storePath());
    store.save(makeFlight("20260606+KL+1001", "ON_TIME"));
    store.save(makeFlight("20260606+KL+1001", "DELAYED"));

    QCOMPARE(store.all().size(), 1);
    QCOMPARE(store.load("20260606+KL+1001")->status, QString("DELAYED"));
}

void TestSqliteFlightStore::persistsAcrossInstances()
{
    const Flight original = makeFlight("20260606+KL+1001");
    {
        SqliteFlightStore store(storePath());
        store.save(original);
    }

    SqliteFlightStore reopened(storePath());
    const auto loaded = reopened.load(original.id);
    QVERIFY(loaded.has_value());
    QVERIFY(*loaded == original);
}

void TestSqliteFlightStore::removesFlight()
{
    SqliteFlightStore store(storePath());
    store.save(makeFlight("20260606+KL+1001"));
    store.save(makeFlight("20260606+KL+1002"));

    QVERIFY(store.remove("20260606+KL+1001"));
    QCOMPARE(store.all().size(), 1);
    QVERIFY(!store.load("20260606+KL+1001").has_value());
    QVERIFY(!store.remove("20260606+KL+1001"));
}

void TestSqliteFlightStore::loadReturnsNothingForUnknownId()
{
    SqliteFlightStore store(storePath());
    QVERIFY(!store.load("does-not-exist").has_value());
}

QTEST_GUILESS_MAIN(TestSqliteFlightStore)
#include "test_sqlite_flight_store.moc"